/*
 * OFF for AuroraOS: one-time, in-app indexed-PNG preparation.
 * The original game assets are never modified. XYZ files are lossless
 * sidecar caches understood natively by EasyRPG Player.
 */
#include <png.h>
#include <zlib.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>

namespace {
static bool prepare_one(const char *png_path) {
    char xyz_path[1024];
    char tmp_path[1032];
    struct stat png_stat;
    struct stat xyz_stat;
    if (snprintf(xyz_path, sizeof(xyz_path), "%s", png_path) >= (int)sizeof(xyz_path))
        return false;
    char *dot = strrchr(xyz_path, '.');
    if (!dot) return false;
    strcpy(dot, ".xyz");
    if (stat(png_path, &png_stat) != 0) return false;

    /* A cache is reusable only when it is newer than its source and has a
       structurally valid XYZ header. The temporary-file + rename write below
       ensures an interrupted conversion cannot leave a half-written cache
       that passes this check. */
    if (stat(xyz_path, &xyz_stat) == 0 &&
        xyz_stat.st_mtime >= png_stat.st_mtime && xyz_stat.st_size > 8) {
        FILE *cached = fopen(xyz_path, "rb");
        if (cached) {
            uint8_t header[8] = {};
            const bool readable = fread(header, 1, sizeof(header), cached) == sizeof(header);
            fclose(cached);
            const unsigned cached_width = header[4] | (unsigned(header[5]) << 8);
            const unsigned cached_height = header[6] | (unsigned(header[7]) << 8);
            if (readable && !memcmp(header, "XYZ1", 4) &&
                cached_width > 0 && cached_height > 0 &&
                cached_width <= 65535 && cached_height <= 65535)
                return true;
        }
    }
    if (snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", xyz_path) >= (int)sizeof(tmp_path))
        return false;

    FILE *input = fopen(png_path, "rb");
    if (!input) return false;
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png) { fclose(input); return false; }
    png_infop info = png_create_info_struct(png);
    if (!info) { png_destroy_read_struct(&png, nullptr, nullptr); fclose(input); return false; }

    uint8_t *pixels = nullptr;
    png_bytep *rows = nullptr;
    uint8_t *payload = nullptr;
    uint8_t *compressed = nullptr;
    bool success = false;
    png_uint_32 width = 0, height = 0;
    int depth = 0, color = 0;
    png_colorp palette = nullptr;
    int palette_count = 0;
    size_t pixel_bytes = 0, payload_bytes = 0;
    uLongf compressed_size = 0;

    if (setjmp(png_jmpbuf(png))) goto cleanup;
    png_init_io(png, input);
    png_read_info(png, info);

    width = png_get_image_width(png, info);
    height = png_get_image_height(png, info);
    depth = png_get_bit_depth(png, info);
    color = png_get_color_type(png, info);
    if (!width || !height || width > 65535 || height > 65535 ||
        (depth != 1 && depth != 2 && depth != 4 && depth != 8) ||
        color != PNG_COLOR_TYPE_PALETTE ||
        (uint64_t)width * height > 16u * 1024u * 1024u)
        goto cleanup;

    if (!png_get_PLTE(png, info, &palette, &palette_count) ||
        !palette || palette_count <= 0 || palette_count > 256)
        goto cleanup;

    /* Expand packed 1/2/4-bit palette indices to one byte per pixel. XYZ
       stores byte indices, so this is lossless and avoids needlessly skipping
       otherwise-compatible indexed artwork. */
    png_set_packing(png);
    png_set_interlace_handling(png);
    png_read_update_info(png, info);
    if (png_get_rowbytes(png, info) != width) goto cleanup;

    pixel_bytes = (size_t)width * (size_t)height;
    payload_bytes = 768u + pixel_bytes;
    pixels = (uint8_t *)malloc(pixel_bytes);
    rows = (png_bytep *)malloc((size_t)height * sizeof(png_bytep));
    payload = (uint8_t *)calloc(payload_bytes, 1);
    if (!pixels || !rows || !payload) goto cleanup;

    for (png_uint_32 y = 0; y < height; ++y)
        rows[y] = pixels + (size_t)y * width;
    png_read_image(png, rows);
    png_read_end(png, info);

    for (int i = 0; i < palette_count; ++i) {
        payload[i * 3] = palette[i].red;
        payload[i * 3 + 1] = palette[i].green;
        payload[i * 3 + 2] = palette[i].blue;
    }
    memcpy(payload + 768, pixels, pixel_bytes);

    compressed_size = compressBound((uLong)payload_bytes);
    compressed = (uint8_t *)malloc((size_t)compressed_size);
    if (!compressed) goto cleanup;
    if (compress2(compressed, &compressed_size, payload,
                  (uLong)payload_bytes, Z_BEST_SPEED) != Z_OK)
        goto cleanup;

    {
        FILE *output = fopen(tmp_path, "wb");
        if (!output) goto cleanup;
        const uint8_t header[8] = {
            'X', 'Y', 'Z', '1',
            (uint8_t)(width & 255), (uint8_t)((width >> 8) & 255),
            (uint8_t)(height & 255), (uint8_t)((height >> 8) & 255)
        };
        const bool wrote =
            fwrite(header, 1, sizeof(header), output) == sizeof(header) &&
            fwrite(compressed, 1, (size_t)compressed_size, output) == (size_t)compressed_size;
        const bool closed = fclose(output) == 0;
        if (!wrote || !closed || rename(tmp_path, xyz_path) != 0) {
            remove(tmp_path);
            goto cleanup;
        }
    }
    success = true;

cleanup:
    free(compressed);
    free(payload);
    free(rows);
    free(pixels);
    png_destroy_read_struct(&png, &info, nullptr);
    fclose(input);
    return success;
}

using OffPreprocessProgress = int (*)(unsigned, unsigned);

static unsigned count_pngs(const char *root, unsigned depth) {
    if (depth > 12) return 0;
    DIR *dir = opendir(root);
    if (!dir) return 0;
    unsigned count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..") ||
            !strcmp(entry->d_name, "ui"))
            continue;
        char path[1024];
        if (snprintf(path, sizeof(path), "%s/%s", root, entry->d_name) >= (int)sizeof(path))
            continue;
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode))
            count += count_pngs(path, depth + 1);
        else if (S_ISREG(st.st_mode)) {
            const char *ext = strrchr(entry->d_name, '.');
            if (ext && !strcasecmp(ext, ".png")) ++count;
        }
    }
    closedir(dir);
    return count;
}

static bool scan_directory(const char *root, unsigned depth,
                           OffPreprocessProgress progress,
                           unsigned total, unsigned &processed) {
    if (depth > 12) return true;
    DIR *dir = opendir(root);
    if (!dir) return true;
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..") ||
            !strcmp(entry->d_name, "ui"))
            continue;
        char path[1024];
        if (snprintf(path, sizeof(path), "%s/%s", root, entry->d_name) >= (int)sizeof(path))
            continue;
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (!scan_directory(path, depth + 1, progress, total, processed)) {
                closedir(dir);
                return false;
            }
        } else if (S_ISREG(st.st_mode)) {
            const char *ext = strrchr(entry->d_name, '.');
            if (ext && !strcasecmp(ext, ".png")) {
                if (!prepare_one(path)) {
                    closedir(dir);
                    return false;
                }
                ++processed;
                if (progress && !progress(processed, total)) {
                    closedir(dir);
                    return false;
                }
            }
        }
    }
    closedir(dir);
    return true;
}


static bool delete_cached_xyz(const char *root, unsigned depth, unsigned &deleted) {
    if (depth > 12) return true;
    DIR *dir = opendir(root);
    if (!dir) return false;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..") ||
            !strcmp(entry->d_name, "ui"))
            continue;
        char path[1024];
        if (snprintf(path, sizeof(path), "%s/%s", root, entry->d_name) >= (int)sizeof(path)) {
            ok = false;
            continue;
        }
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (!delete_cached_xyz(path, depth + 1, deleted)) ok = false;
        } else if (S_ISREG(st.st_mode)) {
            const char *ext = strrchr(entry->d_name, '.');
            if (!ext || strcasecmp(ext, ".xyz")) continue;
            FILE *file = fopen(path, "rb");
            if (!file) { ok = false; continue; }
            uint8_t header[8] = {};
            const bool valid = fread(header, 1, sizeof(header), file) == sizeof(header) &&
                               !memcmp(header, "XYZ1", 4);
            fclose(file);
            /* Only remove our own generated cache format. Never delete an
               unrelated .xyz file that happens to share the extension. */
            if (valid) {
                if (remove(path) == 0) ++deleted;
                else ok = false;
            }
        }
    }
    closedir(dir);
    return ok;
}

} // namespace

extern "C" int off_delete_image_cache(const char *game_dir, unsigned *deleted) {
    if (deleted) *deleted = 0;
    if (!game_dir || !*game_dir) return 0;
    unsigned count = 0;
    const bool ok = delete_cached_xyz(game_dir, 0, count);
    if (deleted) *deleted = count;
    return ok ? 1 : 0;
}

extern "C" int off_prepare_image_cache(const char *game_dir,
                                        OffPreprocessProgress progress) {
    if (!game_dir || !*game_dir) return 0;
    const unsigned total = count_pngs(game_dir, 0);
    unsigned processed = 0;
    if (progress && !progress(0, total)) return 0;
    if (!scan_directory(game_dir, 0, progress, total, processed)) return 0;
    if (processed != total) return 0;
    if (progress && !progress(total, total)) return 0;
    return 1;
}

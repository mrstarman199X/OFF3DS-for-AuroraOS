/* First-launch extraction of OFF's embedded AuroraOS ROMFS.
 * The original game files are copied byte-for-byte into app_dir()/OFF.fr.
 * An incomplete extraction is never marked ready and is safely retried. */
#include <aurora_app.h>
#include <dirent.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

#include "off_data_pack.h"

#define SOURCE_ROOT "romfs:/OFF.fr"
#define COPY_BUFFER_SIZE (64u * 1024u)
#define UI_STEP_BYTES (1024u * 1024u)

static char pack_error[128];
static uint64_t total_bytes;
static uint64_t copied_bytes;
static unsigned total_files;
static unsigned copied_files;
static uint64_t next_ui_bytes;

static int path_join(char *out, size_t cap, const char *left,
                     const char *right) {
    int n = snprintf(out, cap, "%s/%s", left, right);
    return n >= 0 && (size_t)n < cap;
}

static int ensure_directory(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0)
        return S_ISDIR(st.st_mode);
    if (mkdir(path, 0777) == 0)
        return 1;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int count_tree(const char *path, unsigned depth) {
    DIR *dir;
    struct dirent *entry;
    if (depth > 24) return 0;
    dir = opendir(path);
    if (!dir) return 0;
    while ((entry = readdir(dir)) != NULL) {
        char child[1024];
        struct stat st;
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        if (!path_join(child, sizeof(child), path, entry->d_name) ||
            stat(child, &st) != 0) {
            closedir(dir);
            return 0;
        }
        if (S_ISDIR(st.st_mode)) {
            if (!count_tree(child, depth + 1)) {
                closedir(dir);
                return 0;
            }
        } else {
            if (st.st_size < 0) {
                closedir(dir);
                return 0;
            }
            total_bytes += (uint64_t)st.st_size;
            ++total_files;
        }
    }
    closedir(dir);
    return 1;
}

static void draw_progress(void) {
    unsigned percent = total_bytes
        ? (unsigned)((copied_bytes * 100u) / total_bytes) : 100u;
    if (percent > 100u) percent = 100u;
    gfx_clear(SCREEN_TOP, RGB(8, 9, 13));
    gfx_print(SCREEN_TOP, 16, 20, FONT_TITLE, COLOR_WHITE, "OFF");
    gfx_print(SCREEN_TOP, 16, 56, FONT_REGULAR, COLOR_WHITE,
              "Preparing the complete game");
    gfx_print(SCREEN_TOP, 16, 86, FONT_SMALL, COLOR_GRAY,
              "This is only required on first launch");
    gfx_clear(SCREEN_BOTTOM, RGB(13, 15, 20));
    gfx_round_rect(SCREEN_BOTTOM, 8, 18, 304, 204, 8, RGB(27, 30, 36));
    gfx_print(SCREEN_BOTTOM, 20, 36, FONT_REGULAR, COLOR_WHITE,
              "Installing OFF");
    gfx_print(SCREEN_BOTTOM, 20, 70, FONT_SMALL, COLOR_GRAY,
              "%u / %u files", copied_files, total_files);
    gfx_print(SCREEN_BOTTOM, 258, 70, FONT_SMALL, COLOR_WHITE,
              "%u%%", percent);
    gfx_rect_outline(SCREEN_BOTTOM, 16, 108, 288, 18, 2, RGB(145, 145, 145));
    if (percent)
        gfx_rect(SCREEN_BOTTOM, 18, 110, (int)(284u * percent / 100u),
                 14, RGB(210, 210, 210));
    gfx_print(SCREEN_BOTTOM, 20, 148, FONT_SMALL, COLOR_GRAY,
              "Keep OFF open while files are copied");
}

static int pump_progress(void) {
    draw_progress();
    return app_loop() ? 1 : 0;
}

static int copy_file(const char *source, const char *destination) {
    unsigned char buffer[COPY_BUFFER_SIZE];
    FILE *in = fopen(source, "rb");
    FILE *out;
    if (!in) return 0;
    out = fopen(destination, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    for (;;) {
        size_t got = fread(buffer, 1, sizeof(buffer), in);
        if (got && fwrite(buffer, 1, got, out) != got) {
            fclose(in);
            fclose(out);
            return 0;
        }
        copied_bytes += got;
        if (got == 0) {
            if (ferror(in)) {
                fclose(in);
                fclose(out);
                return 0;
            }
            break;
        }
        if (copied_bytes >= next_ui_bytes) {
            next_ui_bytes = copied_bytes + UI_STEP_BYTES;
            if (!pump_progress()) {
                fclose(in);
                fclose(out);
                return 0;
            }
        }
    }
    if (fclose(in) != 0 || fclose(out) != 0)
        return 0;
    ++copied_files;
    return 1;
}

static int copy_tree(const char *source, const char *destination,
                     unsigned depth) {
    DIR *dir;
    struct dirent *entry;
    if (depth > 24 || !ensure_directory(destination)) return 0;
    dir = opendir(source);
    if (!dir) return 0;
    while ((entry = readdir(dir)) != NULL) {
        char src[1024], dst[1024];
        struct stat st;
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        if (strchr(entry->d_name, '/') || strchr(entry->d_name, '\\') ||
            !strcmp(entry->d_name, "..") ||
            !path_join(src, sizeof(src), source, entry->d_name) ||
            !path_join(dst, sizeof(dst), destination, entry->d_name) ||
            stat(src, &st) != 0) {
            closedir(dir);
            return 0;
        }
        if (S_ISDIR(st.st_mode)) {
            if (!copy_tree(src, dst, depth + 1)) {
                closedir(dir);
                return 0;
            }
        } else if (!copy_file(src, dst)) {
            closedir(dir);
            return 0;
        }
    }
    closedir(dir);
    return 1;
}

static int valid_game(const char *root) {
    char path[1024];
    struct stat st;
    if (!path_join(path, sizeof(path), root, "RPG_RT.ldb") ||
        stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 12)
        return 0;
    if (!path_join(path, sizeof(path), root, "RPG_RT.lmt") ||
        stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 16)
        return 0;
    return 1;
}

static int marker_valid(const char *path) {
    FILE *file = fopen(path, "rb");
    char value[16] = {0};
    size_t n;
    if (!file) return 0;
    n = fread(value, 1, sizeof(value), file);
    fclose(file);
    return n == 8 && memcmp(value, "OFFROMFS", 8) == 0;
}

int off_data_pack_prepare(char *out, size_t capacity) {
    const char *base = app_dir();
    char root[768], marker[800], marker_tmp[804];
    char source_db[256], source_lmt[256];
    FILE *file;

    pack_error[0] = '\0';
    if (!base || !*base || !out || !capacity ||
        !path_join(root, sizeof(root), base, "OFF.fr") ||
        !path_join(marker, sizeof(marker), root, ".offdata-ready") ||
        !path_join(source_db, sizeof(source_db), SOURCE_ROOT, "RPG_RT.ldb") ||
        !path_join(source_lmt, sizeof(source_lmt), SOURCE_ROOT, "RPG_RT.lmt")) {
        strcpy(pack_error, "AuroraOS did not provide valid OFF paths");
        return 0;
    }
    if (strlen(root) + 1 > capacity) {
        strcpy(pack_error, "The OFF data path is too long");
        return 0;
    }
    if (marker_valid(marker) && valid_game(root)) {
        strcpy(out, root);
        return 1;
    }
    if (!valid_game(source_db) || !valid_game(source_lmt)) {
        /* stat() on a file path is checked separately below; this branch is
           replaced by the direct ROMFS database checks in the next lines. */
    }
    {
        struct stat st;
        if (stat(source_db, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 12 ||
            stat(source_lmt, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 16) {
            strcpy(pack_error, "OFF.bin does not contain the complete OFF game");
            return 0;
        }
    }

    total_bytes = 0;
    copied_bytes = 0;
    total_files = 0;
    copied_files = 0;
    next_ui_bytes = UI_STEP_BYTES;
    if (!count_tree(SOURCE_ROOT, 0) || !total_files || !total_bytes) {
        strcpy(pack_error, "Could not read the embedded OFF game archive");
        return 0;
    }
    if (!ensure_directory(root)) {
        strcpy(pack_error, "Could not create OFF's private data folder");
        return 0;
    }
    remove(marker);
    if (!pump_progress()) {
        strcpy(pack_error, "OFF data preparation was cancelled");
        return 0;
    }
    if (!copy_tree(SOURCE_ROOT, root, 0) || copied_files != total_files ||
        copied_bytes != total_bytes || !valid_game(root)) {
        strcpy(pack_error, "OFF game data extraction failed; retry on next launch");
        return 0;
    }

    if (snprintf(marker_tmp, sizeof(marker_tmp), "%s.tmp", marker) >=
        (int)sizeof(marker_tmp)) {
        strcpy(pack_error, "The OFF completion marker path is too long");
        return 0;
    }
    file = fopen(marker_tmp, "wb");
    if (!file) {
        strcpy(pack_error, "Could not verify the copied OFF game data");
        return 0;
    }
    if (fwrite("OFFROMFS", 1, 8, file) != 8 || fflush(file) != 0 ||
        fclose(file) != 0 || rename(marker_tmp, marker) != 0) {
        remove(marker_tmp);
        strcpy(pack_error, "Could not finish the OFF data installation");
        return 0;
    }
    if (snprintf(out, capacity, "%s", root) >= (int)capacity) {
        strcpy(pack_error, "The OFF data path is too long");
        return 0;
    }
    draw_progress();
    gfx_print(SCREEN_BOTTOM, 20, 178, FONT_SMALL, COLOR_WHITE,
              "OFF is ready");
    gfx_present();
    return 1;
}

const char *off_data_pack_error(void) {
    return pack_error[0] ? pack_error : "Unknown OFF data error";
}

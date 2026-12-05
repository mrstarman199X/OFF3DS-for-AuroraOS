/* OFF game-data container for AuroraOS.
 * The complete French game archive is appended to OFF.bin. The OS loader
 * reads only the AURC payload; this code streams the ZIP from the app file
 * and expands it once into the app's private data directory.
 */
#include <aurora_app.h>
#include "vendor/miniz/miniz.h"
#include "off_data_pack.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define OFF_PACK_FOOTER_SIZE 16u
#define OFF_PACK_PREFIX "OFF.fr/"
#define OFF_PACK_PREFIX_LEN 7u

static char pack_error[128];

static uint32_t read_le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int game_files_ready(const char *root) {
    char path[768];
    if (snprintf(path, sizeof(path), "%s/RPG_RT.ldb", root) >= (int)sizeof(path) ||
        !fs_exists(path)) return 0;
    if (snprintf(path, sizeof(path), "%s/RPG_RT.lmt", root) >= (int)sizeof(path) ||
        !fs_exists(path)) return 0;
    if (snprintf(path, sizeof(path), "%s/.offdata-ready", root) >= (int)sizeof(path) ||
        !fs_exists(path)) return 0;
    return 1;
}

static int safe_archive_name(const char *name) {
    const char *p;
    if (!name || strncmp(name, OFF_PACK_PREFIX, OFF_PACK_PREFIX_LEN) != 0)
        return 0;
    if (strchr(name, '\\') || strchr(name, ':') || name[0] == '/')
        return 0;
    p = name;
    while (*p) {
        const char *start;
        size_t n;
        while (*p == '/') p++;
        start = p;
        while (*p && *p != '/') p++;
        n = (size_t)(p - start);
        if (n == 2 && start[0] == '.' && start[1] == '.') return 0;
        if (n == 1 && start[0] == '.') return 0;
    }
    return 1;
}

static int make_parent(const char *path) {
    char parent[768];
    char *slash;
    size_t n = strlen(path);
    if (!n || n >= sizeof(parent)) return 0;
    memcpy(parent, path, n + 1);
    slash = strrchr(parent, '/');
    if (!slash) return 0;
    *slash = 0;
    return fs_mkdir(parent) ? 1 : fs_is_dir(parent);
}

static void show_extract_progress(unsigned done, unsigned total,
                                  const char *name) {
    unsigned width = total ? (done * 288u) / total : 0;
    if (width > 288u) width = 288u;
    gfx_clear(SCREEN_TOP, RGB(8, 10, 14));
    gfx_print(SCREEN_TOP, 18, 18, FONT_TITLE, COLOR_WHITE, "OFF");
    gfx_print(SCREEN_TOP, 18, 54, FONT_REGULAR, COLOR_WHITE,
              "Preparing the French game data");
    gfx_print(SCREEN_TOP, 18, 88, FONT_SMALL, COLOR_GRAY,
              "This happens once on first launch");
    gfx_clear(SCREEN_BOTTOM, RGB(14, 16, 20));
    gfx_round_rect(SCREEN_BOTTOM, 8, 18, 304, 204, 8, RGB(28, 31, 37));
    gfx_print(SCREEN_BOTTOM, 20, 34, FONT_REGULAR, COLOR_WHITE,
              "Installing OFF");
    gfx_print(SCREEN_BOTTOM, 20, 68, FONT_SMALL, COLOR_GRAY,
              "%u / %u files", done, total);
    gfx_rect_outline(SCREEN_BOTTOM, 16, 112, 288, 18, 2, RGB(150, 150, 150));
    if (width) gfx_rect(SCREEN_BOTTOM, 18, 114, (int)width, 14, RGB(235, 235, 235));
    if (name && *name)
        gfx_print(SCREEN_BOTTOM, 20, 152, FONT_SMALL, COLOR_GRAY, "%s", name);
    gfx_present();
}

int off_data_pack_prepare(char *out, size_t capacity) {
    const char *exe = app_path();
    const char *data = app_dir();
    char root[768], marker[800], db[800], lmt[800];
    unsigned char footer[OFF_PACK_FOOTER_SIZE];
    uint32_t archive_offset, archive_size;
    long file_size;
    FILE *f;
    mz_zip_archive zip;
    mz_uint count, i, regular = 0, done = 0;
    int ok = 1;

    pack_error[0] = 0;
    if (!exe || !*exe || !data || !*data || !out || !capacity) {
        strcpy(pack_error, "AuroraOS did not provide the OFF app paths");
        return 0;
    }
    if (snprintf(root, sizeof(root), "%s/OFF.fr", data) >= (int)sizeof(root) ||
        snprintf(marker, sizeof(marker), "%s/.offdata-ready", root) >= (int)sizeof(marker) ||
        snprintf(db, sizeof(db), "%s/RPG_RT.ldb", root) >= (int)sizeof(db) ||
        snprintf(lmt, sizeof(lmt), "%s/RPG_RT.lmt", root) >= (int)sizeof(lmt) ||
        strlen(root) + 1 >= capacity) {
        strcpy(pack_error, "The OFF data path is too long");
        return 0;
    }
    if (game_files_ready(root)) {
        strcpy(out, root);
        return 1;
    }

    f = fopen(exe, "rb");
    if (!f) {
        strcpy(pack_error, "Could not open OFF.bin");
        return 0;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (file_size = ftell(f)) < (long)OFF_PACK_FOOTER_SIZE ||
        fseek(f, file_size - (long)OFF_PACK_FOOTER_SIZE, SEEK_SET) != 0 ||
        fread(footer, 1, sizeof(footer), f) != sizeof(footer)) {
        fclose(f);
        strcpy(pack_error, "OFF.bin has no embedded game archive");
        return 0;
    }
    fclose(f);
    if (memcmp(footer, "OFFPK01", 7) != 0 || footer[7] != 0) {
        strcpy(pack_error, "OFF.bin has no embedded game archive");
        return 0;
    }
    archive_offset = read_le32(footer + 8);
    archive_size = read_le32(footer + 12);
    if (!archive_size || (uint64_t)archive_offset + archive_size !=
                         (uint64_t)file_size - OFF_PACK_FOOTER_SIZE) {
        strcpy(pack_error, "The embedded OFF archive is damaged");
        return 0;
    }

    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_file_v2(&zip, exe, 0, archive_offset, archive_size)) {
        strcpy(pack_error, "Could not read the embedded OFF archive");
        return 0;
    }
    count = mz_zip_reader_get_num_files(&zip);
    for (i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        if (mz_zip_reader_file_stat(&zip, i, &st) && !st.m_is_directory &&
            safe_archive_name(st.m_filename))
            regular++;
    }
    if (!regular) {
        mz_zip_reader_end(&zip);
        strcpy(pack_error, "The embedded archive contains no OFF game files");
        return 0;
    }

    show_extract_progress(0, regular, "French OFF");
    for (i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        char destination[1024];
        const char *relative;
        size_t n;
        if (!mz_zip_reader_file_stat(&zip, i, &st)) { ok = 0; break; }
        if (!safe_archive_name(st.m_filename)) continue;
        relative = st.m_filename + OFF_PACK_PREFIX_LEN;
        if (!*relative) continue;
        if (snprintf(destination, sizeof(destination), "%s/%s", data,
                     st.m_filename) >= (int)sizeof(destination)) {
            ok = 0; break;
        }
        n = strlen(destination);
        if (st.m_is_directory) {
            if (!fs_mkdir(destination) && !fs_is_dir(destination)) { ok = 0; break; }
            continue;
        }
        if (!make_parent(destination) ||
            !mz_zip_reader_extract_to_file(&zip, i, destination, 0)) {
            ok = 0; break;
        }
        done++;
        if ((done & 3u) == 0 || done == regular) {
            if (!app_loop()) { ok = 0; break; }
            show_extract_progress(done, regular, relative);
        }
        (void)n;
    }
    mz_zip_reader_end(&zip);
    if (!ok || done != regular || !fs_exists(db) || !fs_exists(lmt)) {
        remove(marker);
        strcpy(pack_error, "OFF game data extraction failed");
        return 0;
    }
    if (!fs_write_file(marker, "OFFDATA1", 8)) {
        strcpy(pack_error, "Could not verify the extracted OFF game data");
        return 0;
    }
    strcpy(out, root);
    show_extract_progress(regular, regular, "Ready");
    return 1;
}

const char *off_data_pack_error(void) {
    return pack_error[0] ? pack_error : "Unknown OFF data error";
}

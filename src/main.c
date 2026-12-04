/* OFF for AuroraOS — native app bootstrap.
 * Checks the complete original game-data layout before engine work.
 * This is not yet the RPG Maker 2003 interpreter or a playable port.
 */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int dir_exists(const char *path) {
    DIR *d = opendir(path);
    if (!d) return 0;
    closedir(d);
    return 1;
}

static int count_maps(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *entry;
    int count = 0;
    if (!d) return 0;
    while ((entry = readdir(d)) != NULL) {
        const char *n = entry->d_name;
        size_t len = strlen(n);
        if (len == 11 && !strncmp(n, "Map", 3) &&
            !strcmp(n + 7, ".lmu")) {
            int digits = 1;
            for (int i = 3; i < 7; ++i)
                if (n[i] < '0' || n[i] > '9') digits = 0;
            if (digits) ++count;
        }
    }
    closedir(d);
    return count;
}

int main(void) {
    static const char *required_dirs[] = {
        "Backdrop", "Battle", "Battle2", "BattleCharSet", "BattleWeapon",
        "CharSet", "ChipSet", "FaceSet", "GameOver", "Monster", "Music",
        "Panorama", "Picture", "Sound", "System", "System2", "Title"
    };
    char game_dir[512];
    char path[640];
    const char *base = app_dir();
    int dirs_ok = 1;
    int missing_dirs = 0;
    int maps = 0;

    snprintf(game_dir, sizeof(game_dir), "%s/OFF.fr", base);

    while (app_loop()) {
        int has_db, has_lmt, has_map;
        snprintf(path, sizeof(path), "%s/RPG_RT.ldb", game_dir);
        has_db = file_exists(path);
        snprintf(path, sizeof(path), "%s/RPG_RT.lmt", game_dir);
        has_lmt = file_exists(path);
        snprintf(path, sizeof(path), "%s/Map0001.lmu", game_dir);
        has_map = file_exists(path);

        dirs_ok = 1;
        missing_dirs = 0;
        for (unsigned i = 0; i < sizeof(required_dirs) / sizeof(required_dirs[0]); ++i) {
            snprintf(path, sizeof(path), "%s/%s", game_dir, required_dirs[i]);
            if (!dir_exists(path)) {
                dirs_ok = 0;
                ++missing_dirs;
            }
        }
        maps = count_maps(game_dir);

        gfx_clear(SCREEN_TOP, RGB(12, 12, 16));
        gfx_clear(SCREEN_BOTTOM, RGB(12, 12, 16));
        gfx_print(SCREEN_TOP, 14, 14, FONT_TITLE, COLOR_WHITE, "OFF - AuroraOS");
        gfx_print(SCREEN_TOP, 14, 46, FONT_REGULAR, COLOR_WHITE,
                  "Original French data validation");
        gfx_print(SCREEN_TOP, 14, 82, FONT_REGULAR,
                  has_db ? RGB(100, 230, 130) : RGB(240, 100, 100),
                  has_db ? "RPG_RT.ldb: found" : "RPG_RT.ldb: MISSING");
        gfx_print(SCREEN_TOP, 14, 106, FONT_REGULAR,
                  has_lmt ? RGB(100, 230, 130) : RGB(240, 100, 100),
                  has_lmt ? "RPG_RT.lmt: found" : "RPG_RT.lmt: MISSING");
        gfx_print(SCREEN_TOP, 14, 130, FONT_REGULAR,
                  has_map ? RGB(100, 230, 130) : RGB(240, 100, 100),
                  has_map ? "Map0001.lmu: found" : "Map0001.lmu: MISSING");
        gfx_print(SCREEN_TOP, 14, 154, FONT_REGULAR,
                  dirs_ok ? RGB(100, 230, 130) : RGB(240, 180, 90),
                  dirs_ok ? "Asset folders: found" : "Some asset folders missing");
        gfx_print(SCREEN_BOTTOM, 14, 16, FONT_REGULAR, COLOR_WHITE,
                  "Map files detected: %d", maps);
        gfx_print(SCREEN_BOTTOM, 14, 42, FONT_REGULAR, COLOR_WHITE,
                  "Missing asset folders: %d", missing_dirs);
        gfx_print(SCREEN_BOTTOM, 14, 88, FONT_SMALL, COLOR_WHITE,
                  "Bootstrap only - game engine not implemented");
        gfx_print(SCREEN_BOTTOM, 14, 116, FONT_SMALL, COLOR_WHITE,
                  "START: return to Aurora Home Menu");
        if (hid_keys_down() & KEY_START) break;
    }
    return 0;
}

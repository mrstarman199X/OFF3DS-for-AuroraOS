/* OFF for AuroraOS — bootstrap / data discovery.
 * Searches every immediate subfolder under the OFF app directory for
 * an RPG Maker 2003 OFF data set. Folder names may be OFF.fr, OFF.en,
 * English, or any other name. This is not yet the game interpreter.
 */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>

extern int off_cpp_runtime_probe(void);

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

/* Find a game-data directory without assuming a language/folder name. */
static int find_game_data(const char *base, char *game_dir, size_t capacity) {
    DIR *d = opendir(base);
    struct dirent *entry;
    char candidate[640], probe[700];
    if (!d) return 0;
    while ((entry = readdir(d)) != NULL) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        snprintf(candidate, sizeof(candidate), "%s/%s", base, entry->d_name);
        if (!dir_exists(candidate)) continue;
        snprintf(probe, sizeof(probe), "%s/RPG_RT.ldb", candidate);
        if (!file_exists(probe)) continue;
        snprintf(probe, sizeof(probe), "%s/RPG_RT.lmt", candidate);
        if (!file_exists(probe)) continue;
        snprintf(game_dir, capacity, "%s", candidate);
        closedir(d);
        return 1;
    }
    closedir(d);
    return 0;
}

static int count_maps(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *entry;
    int count = 0;
    if (!d) return 0;
    while ((entry = readdir(d)) != NULL) {
        const char *n = entry->d_name;
        size_t len = strlen(n);
        if (len == 11 && !strncmp(n, "Map", 3) && !strcmp(n + 7, ".lmu")) {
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
    (void)off_cpp_runtime_probe(); /* force-link and exercise the C++ runtime */
    static const char *required_dirs[] = {
        "Backdrop", "Battle", "BattleCharSet", "BattleWeapon", "CharSet",
        "ChipSet", "FaceSet", "GameOver", "Monster", "Music", "Panorama",
        "Picture", "Sound", "System", "System2", "Title"
    };
    char game_dir[512] = "";
    char path[700];
    const char *base = app_dir();
    int found = find_game_data(base, game_dir, sizeof(game_dir));
    int dirs_ok = 1, missing_dirs = 0, maps = 0;

    while (app_loop()) {
        int has_db = 0, has_lmt = 0, has_map = 0;
        if (found) {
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
                if (!dir_exists(path)) { dirs_ok = 0; ++missing_dirs; }
            }
            maps = count_maps(game_dir);
        }

        gfx_clear(SCREEN_TOP, RGB(12, 12, 16));
        gfx_clear(SCREEN_BOTTOM, RGB(12, 12, 16));
        gfx_print(SCREEN_TOP, 14, 14, FONT_TITLE, COLOR_WHITE, "OFF - AuroraOS");
        gfx_print(SCREEN_TOP, 14, 46, FONT_REGULAR, COLOR_WHITE,
                  found ? "OFF game data folder found" : "OFF game data folder not found");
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
                  dirs_ok && found ? RGB(100, 230, 130) : RGB(240, 180, 90),
                  dirs_ok && found ? "Asset folders: found" : "Some asset folders missing");
        gfx_print(SCREEN_BOTTOM, 14, 16, FONT_REGULAR, COLOR_WHITE,
                  "Map files detected: %d", maps);
        gfx_print(SCREEN_BOTTOM, 14, 42, FONT_REGULAR, COLOR_WHITE,
                  "Missing asset folders: %d", missing_dirs);
        gfx_print(SCREEN_BOTTOM, 14, 88, FONT_SMALL, COLOR_WHITE,
                  "OFF game engine is not implemented yet");
        gfx_print(SCREEN_BOTTOM, 14, 116, FONT_SMALL, COLOR_WHITE,
                  "START: return to Aurora Home Menu");
        if (hid_keys_down() & KEY_START) break;
    }
    return 0;
}

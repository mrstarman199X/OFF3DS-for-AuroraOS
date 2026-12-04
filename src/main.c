/* OFF for Aurora OS — first native application bootstrap.
 * This is deliberately not labelled a playable port: the RPG Maker 2003
 * interpreter is still the major missing component.
 */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int main(void) {
    char game_dir[512];
    char db_path[640];
    char map_path[640];
    const char *base = app_dir();
    snprintf(game_dir, sizeof(game_dir), "%s/OFF.fr", base);
    snprintf(db_path, sizeof(db_path), "%s/RPG_RT.ldb", game_dir);
    snprintf(map_path, sizeof(map_path), "%s/Map0001.lmu", game_dir);

    int has_db = file_exists(db_path);
    int has_map = file_exists(map_path);

    while (app_loop()) {
        gfx_clear(SCREEN_TOP, RGB(12, 12, 16));
        gfx_clear(SCREEN_BOTTOM, RGB(12, 12, 16));
        gfx_print(SCREEN_TOP, 14, 18, FONT_TITLE, COLOR_WHITE, "OFF — Aurora port");
        gfx_print(SCREEN_TOP, 14, 58, FONT_REGULAR, COLOR_WHITE,
                  "Original French data check");
        gfx_print(SCREEN_TOP, 14, 92, FONT_REGULAR,
                  has_db ? RGB(100, 230, 130) : RGB(240, 100, 100),
                  has_db ? "RPG_RT.ldb: found" : "RPG_RT.ldb: missing");
        gfx_print(SCREEN_TOP, 14, 116, FONT_REGULAR,
                  has_map ? RGB(100, 230, 130) : RGB(240, 100, 100),
                  has_map ? "Map0001.lmu: found" : "Map0001.lmu: missing");
        gfx_print(SCREEN_BOTTOM, 12, 16, FONT_REGULAR, COLOR_WHITE,
                  "This is a data-check bootstrap, not the game yet.");
        gfx_print(SCREEN_BOTTOM, 12, 42, FONT_SMALL, COLOR_WHITE,
                  "START: return to Aurora Home Menu");
        if (hid_keys_down() & KEY_START) break;
    }
    return 0;
}

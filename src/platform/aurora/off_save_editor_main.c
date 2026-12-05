#include <aurora_app.h>
#include <stdio.h>
#include <string.h>

static int has_off_data(const char *root) {
    char path[512];
    FILE *f;
    if (snprintf(path, sizeof(path), "%s/RPG_RT.ldb", root) >= (int)sizeof(path)) return 0;
    f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    if (snprintf(path, sizeof(path), "%s/RPG_RT.lmt", root) >= (int)sizeof(path)) return 0;
    f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

extern int off_save_editor_run(const char *game_dir);

int main(void) {
    static const char *paths[] = {
        "/Aurora/Apps/C/OFF",
        "/Aurora/Apps/C/OFF/OFF",
        "/Aurora/Apps/OFF"
    };
    char selected[512];
    unsigned i;
    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        if (has_off_data(paths[i])) {
            if (snprintf(selected, sizeof(selected), "%s", paths[i]) >= (int)sizeof(selected)) return 1;
            return off_save_editor_run(selected);
        }
    }
    while (app_loop()) {
        gfx_clear(SCREEN_TOP, RGB(8, 8, 10));
        gfx_clear(SCREEN_BOTTOM, RGB(8, 8, 10));
        gfx_print(SCREEN_TOP, 16, 24, FONT_TITLE, COLOR_WHITE, "OFF SAVE EDITOR");
        gfx_print(SCREEN_TOP, 16, 66, FONT_REGULAR, COLOR_GRAY, "OFF game folder not found");
        gfx_print(SCREEN_BOTTOM, 12, 20, FONT_REGULAR, COLOR_WHITE, "Place the original OFF game files in:");
        gfx_print(SCREEN_BOTTOM, 12, 52, FONT_SMALL, COLOR_AURORA, "/Aurora/Apps/C/OFF/");
        gfx_print(SCREEN_BOTTOM, 12, 88, FONT_SMALL, COLOR_GRAY, "The folder must contain RPG_RT.ldb");
        gfx_print(SCREEN_BOTTOM, 12, 112, FONT_SMALL, COLOR_GRAY, "and RPG_RT.lmt. Then reopen this app.");
        gfx_print(SCREEN_BOTTOM, 12, 210, FONT_SMALL, COLOR_WHITE, "B: EXIT");
        if (hid_keys_down() & KEY_B) break;
    }
    return 0;
}

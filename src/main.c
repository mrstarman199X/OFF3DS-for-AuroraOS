/* OFF for AuroraOS - native French game entry point. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include "off_data_pack.h"

extern int off_engine_run(const char *game_dir);

static int valid_game(const char *p) {
    char f[800];
    FILE *x;
    if (snprintf(f, sizeof(f), "%s/RPG_RT.ldb", p) >= (int)sizeof(f)) return 0;
    x = fopen(f, "rb"); if (!x) return 0; fclose(x);
    if (snprintf(f, sizeof(f), "%s/RPG_RT.lmt", p) >= (int)sizeof(f)) return 0;
    x = fopen(f, "rb"); if (!x) return 0; fclose(x);
    return 1;
}

static int find_game(const char *base, char *out, size_t cap) {
    DIR *d = opendir(base);
    struct dirent *e;
    char p[800];
    if (!d) return 0;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        if (snprintf(p, sizeof(p), "%s/%s", base, e->d_name) >= (int)sizeof(p))
            continue;
        if (valid_game(p)) {
            snprintf(out, cap, "%s", p);
            closedir(d);
            return 1;
        }
    }
    closedir(d);
    if (valid_game(base)) { snprintf(out, cap, "%s", base); return 1; }
    return 0;
}

static GfxImage *load_title_art(const char *game_dir) {
    char path[900];
    if (snprintf(path, sizeof(path), "%s/Title/off.png", game_dir) >= (int)sizeof(path))
        return 0;
    return gfx_image_load(path);
}

static void draw_title_art(const GfxImage *img) {
    int w, h, x, y;
    if (!img) return;
    /* Contain the original image; never stretch or crop it to fill the screen. */
    if ((long)img->w * 240L > (long)img->h * 400L) {
        w = 400;
        h = (int)((long)img->h * 400L / img->w);
    } else {
        h = 240;
        w = (int)((long)img->w * 240L / img->h);
    }
    if (w < 1 || h < 1) { return; }
    x = (400 - w) / 2;
    y = (240 - h) / 2;
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    gfx_image_scaled(SCREEN_TOP, img, x, y, w, h);
}

static void draw_menu(const GfxImage *title, int selected, int options) {
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    draw_title_art(title);
    gfx_clear(SCREEN_BOTTOM, RGB(9, 10, 13));
    gfx_round_rect(SCREEN_BOTTOM, 8, 8, 304, 224, 6, RGB(22, 24, 29));
    gfx_rect_outline(SCREEN_BOTTOM, 8, 8, 304, 224, 2, RGB(150, 150, 150));

    if (options) {
        gfx_print(SCREEN_BOTTOM, 22, 24, FONT_TITLE, COLOR_WHITE, "OPTIONS");
        gfx_print(SCREEN_BOTTOM, 22, 76, FONT_REGULAR, COLOR_WHITE, "D-PAD / CIRCLE PAD: MOVE");
        gfx_print(SCREEN_BOTTOM, 22, 108, FONT_REGULAR, COLOR_WHITE, "A: CONFIRM");
        gfx_print(SCREEN_BOTTOM, 22, 140, FONT_REGULAR, COLOR_WHITE, "B: RETURN");
        gfx_print(SCREEN_BOTTOM, 22, 204, FONT_SMALL, COLOR_GRAY, "OFF - VERSION FRANCAISE");
        return;
    }

    gfx_print(SCREEN_BOTTOM, 22, 24, FONT_TITLE, COLOR_WHITE, "OFF");
    gfx_print(SCREEN_BOTTOM, 22, 54, FONT_SMALL, COLOR_GRAY, "VERSION FRANCAISE");
    gfx_print(SCREEN_BOTTOM, 28, 100, FONT_REGULAR,
              selected == 0 ? COLOR_WHITE : COLOR_GRAY,
              "%s NOUVELLE PARTIE", selected == 0 ? ">" : " ");
    gfx_print(SCREEN_BOTTOM, 28, 136, FONT_REGULAR,
              selected == 1 ? COLOR_WHITE : COLOR_GRAY,
              "%s OPTIONS", selected == 1 ? ">" : " ");
    gfx_print(SCREEN_BOTTOM, 28, 172, FONT_REGULAR,
              selected == 2 ? COLOR_WHITE : COLOR_GRAY,
              "%s QUITTER", selected == 2 ? ">" : " ");
    gfx_print(SCREEN_BOTTOM, 22, 208, FONT_SMALL, COLOR_GRAY, "A: CHOISIR");
}

int main(void) {
    char game[800];
    int selected = 0, options = 0, have_game = 0;
    GfxImage *title = 0;
    if (!off_data_pack_prepare(game, sizeof(game)))
        have_game = find_game(app_dir(), game, sizeof(game));
    else
        have_game = 1;
    if (have_game) title = load_title_art(game);

    while (app_loop()) {
        uint32_t keys;
        if (!have_game) {
            gfx_clear(SCREEN_TOP, RGB(8, 10, 14));
            gfx_print(SCREEN_TOP, 18, 18, FONT_TITLE, COLOR_WHITE, "OFF");
            gfx_print(SCREEN_TOP, 18, 56, FONT_REGULAR, COLOR_WHITE, "DATA ERROR");
            gfx_clear(SCREEN_BOTTOM, RGB(14, 16, 20));
            gfx_print(SCREEN_BOTTOM, 14, 24, FONT_REGULAR, COLOR_WHITE,
                      "%s", off_data_pack_error());
            gfx_print(SCREEN_BOTTOM, 14, 72, FONT_SMALL, COLOR_GRAY,
                      "The embedded French game data could not be prepared.");
            gfx_print(SCREEN_BOTTOM, 14, 208, FONT_SMALL, COLOR_GRAY, "START: QUITTER");
            if (hid_keys_down() & KEY_START) break;
            continue;
        }

        draw_menu(title, selected, options);
        keys = hid_keys_down();
        if (options) {
            if (keys & (KEY_B | KEY_START)) options = 0;
        } else {
            if (keys & KEY_UP) selected = selected > 0 ? selected - 1 : 2;
            if (keys & KEY_DOWN) selected = selected < 2 ? selected + 1 : 0;
            if (hid_touch_down()) {
                int y = hid_touch_y();
                if (y >= 88 && y < 128) selected = 0;
                else if (y >= 128 && y < 164) selected = 1;
                else if (y >= 164 && y < 204) selected = 2;
                keys |= KEY_A;
            }
            if (keys & KEY_A) {
                if (selected == 0) off_engine_run(game);
                else if (selected == 1) options = 1;
                else if (selected == 2) break;
            }
            if (keys & KEY_START) break;
        }
    }
    if (title) gfx_image_free(title);
    return 0;
}

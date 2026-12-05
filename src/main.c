/* OFF for AuroraOS - temporary direct-to-game boot.
 * All OFF data lives directly in app_dir(): charset/, chipset/, music/,
 * RPG_RT.ldb, RPG_RT.lmt, Map####.lmu, and the other game files.
 * Do not search for an extra language/named subfolder. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

extern int off_engine_run(const char *game_dir);

static int valid_game_root(const char *root) {
    char f[640];
    struct stat st;

    if (snprintf(f,sizeof(f),"%s/RPG_RT.ldb",root)>=(int)sizeof(f)) return 0;
    if (stat(f,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<12) return 0;

    if (snprintf(f,sizeof(f),"%s/RPG_RT.lmt",root)>=(int)sizeof(f)) return 0;
    if (stat(f,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<16) return 0;

    return 1;
}

static void show_return_screen(void) {
    while(app_loop()) {
        gfx_clear(SCREEN_TOP,RGB(9,10,13));
        gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
        gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
        gfx_print(SCREEN_TOP,16,56,FONT_REGULAR,COLOR_WHITE,"Returned from game runtime");
        gfx_print(SCREEN_BOTTOM,16,28,FONT_REGULAR,COLOR_WHITE,"A: retry game");
        gfx_print(SCREEN_BOTTOM,16,60,FONT_SMALL,COLOR_GRAY,"B or START: exit");
        if(hid_keys_down()&KEY_A) return;
        if(hid_keys_down()&(KEY_B|KEY_START)) { app_quit(); return; }
    }
}

int main(void) {
    const char *game_root=app_dir();

    for(;;) {
        gfx_clear(SCREEN_TOP,RGB(9,10,13));
        gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
        gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
        gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"Checking OFF game files...");
        gfx_print(SCREEN_BOTTOM,16,24,FONT_SMALL,COLOR_GRAY,"Using the OFF app folder directly");
        gfx_present();

        if(valid_game_root(game_root)) {
            gfx_clear(SCREEN_TOP,RGB(9,10,13));
            gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
            gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
            gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"Starting OFF...");
            gfx_print(SCREEN_BOTTOM,16,24,FONT_SMALL,COLOR_GRAY,"Game files found in app folder");
            gfx_present();
            off_engine_run(game_root);
            show_return_screen();
            if(!app_loop()) break;
            continue;
        }

        while(app_loop()) {
            gfx_clear(SCREEN_TOP,RGB(9,10,13));
            gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
            gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
            gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"OFF game files not found");
            gfx_print(SCREEN_BOTTOM,12,22,FONT_SMALL,COLOR_WHITE,"Put ALL OFF files directly in:");
            gfx_print(SCREEN_BOTTOM,12,46,FONT_SMALL,COLOR_GRAY,"%s",game_root);
            gfx_print(SCREEN_BOTTOM,12,78,FONT_SMALL,COLOR_GRAY,"Include RPG_RT.ldb and RPG_RT.lmt");
            gfx_print(SCREEN_BOTTOM,12,150,FONT_SMALL,COLOR_WHITE,"A: check again   START: exit");
            if(hid_keys_down()&KEY_A) break;
            if(hid_keys_down()&KEY_START) return 0;
        }
    }
    return 0;
}

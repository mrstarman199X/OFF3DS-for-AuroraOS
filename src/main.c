/* OFF for AuroraOS - temporary direct-to-game boot. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

extern int off_engine_run(const char *game_dir);

static int valid_game(const char *p) {
    char f[640]; struct stat st;
    snprintf(f,sizeof(f),"%s/RPG_RT.ldb",p);
    if(stat(f,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<12) return 0;
    snprintf(f,sizeof(f),"%s/RPG_RT.lmt",p);
    if(stat(f,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<16) return 0;
    return 1;
}

/* Game data is expected either directly in the app data folder or in one
 * named child folder (English, Japanese, etc.). Avoid probing every file as
 * though it were a directory; this keeps startup discovery cheap on SD. */
static int find_game(const char *base,char *out,size_t cap) {
    DIR *d;
    struct dirent *e;
    char p[640];
    if(valid_game(base)) {
        snprintf(out,cap,"%s",base);
        return 1;
    }
    d=opendir(base);
    if(!d) return 0;
    while((e=readdir(d))!=NULL) {
        struct stat st;
        if(e->d_name[0]=='.') continue;
        if(snprintf(p,sizeof(p),"%s/%s",base,e->d_name)>=(int)sizeof(p)) continue;
        if(stat(p,&st)!=0 || !S_ISDIR(st.st_mode)) continue;
        if(valid_game(p)) {
            snprintf(out,cap,"%s",p);
            closedir(d);
            return 1;
        }
    }
    closedir(d);
    return 0;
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
    char game[640];
    int attempted=0;
    for(;;) {
        gfx_clear(SCREEN_TOP,RGB(9,10,13));
        gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
        gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
        gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"Checking game data...");
        gfx_print(SCREEN_BOTTOM,16,24,FONT_SMALL,COLOR_GRAY,"Looking in the OFF app data folder");
        gfx_present();

        if(find_game(app_dir(),game,sizeof(game))) {
            gfx_clear(SCREEN_TOP,RGB(9,10,13));
            gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
            gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
            gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"Starting game...");
            gfx_print(SCREEN_BOTTOM,16,24,FONT_SMALL,COLOR_GRAY,"Found RPG_RT.ldb and RPG_RT.lmt");
            gfx_present();
            off_engine_run(game);
            show_return_screen();
            if(!app_loop()) break;
            continue;
        }

        while(app_loop()) {
            gfx_clear(SCREEN_TOP,RGB(9,10,13));
            gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
            gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
            gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"Game data not found");
            gfx_print(SCREEN_BOTTOM,12,22,FONT_SMALL,COLOR_WHITE,"Put your game folder in:");
            gfx_print(SCREEN_BOTTOM,12,46,FONT_SMALL,COLOR_GRAY,"%s",app_dir());
            gfx_print(SCREEN_BOTTOM,12,78,FONT_SMALL,COLOR_GRAY,"The folder must contain RPG_RT.ldb");
            gfx_print(SCREEN_BOTTOM,12,98,FONT_SMALL,COLOR_GRAY,"and RPG_RT.lmt");
            gfx_print(SCREEN_BOTTOM,12,150,FONT_SMALL,COLOR_WHITE,"A: check again   START: exit");
            if(hid_keys_down()&KEY_A) break;
            if(hid_keys_down()&KEY_START) return 0;
        }
        attempted=1;
        (void)attempted;
    }
    return 0;
}

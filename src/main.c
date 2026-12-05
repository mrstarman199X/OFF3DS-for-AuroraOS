/* OFF for AuroraOS - native game runtime entry point. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>

extern int off_engine_run(const char *game_dir);

static int valid_game(const char *p) {
    char f[640]; FILE *x;
    snprintf(f,sizeof(f),"%s/RPG_RT.ldb",p); x=fopen(f,"rb"); if(!x)return 0; fclose(x);
    snprintf(f,sizeof(f),"%s/RPG_RT.lmt",p); x=fopen(f,"rb"); if(!x)return 0; fclose(x);
    return 1;
}
static int find_game(const char *base,char *out,size_t cap) {
    DIR *d=opendir(base); struct dirent *e; char p[640];
    if(!d)return 0;
    while((e=readdir(d))!=NULL) {
        if(e->d_name[0]=='.')continue;
        snprintf(p,sizeof(p),"%s/%s",base,e->d_name);
        if(valid_game(p)){snprintf(out,cap,"%s",p);closedir(d);return 1;}
    }
    closedir(d);
    if(valid_game(base)){snprintf(out,cap,"%s",base);return 1;}
    return 0;
}
int main(void) {
    char game[640];
    while(app_loop()) {
        gfx_clear(SCREEN_TOP,RGB(9,10,13)); gfx_clear(SCREEN_BOTTOM,RGB(9,10,13));
        gfx_print(SCREEN_TOP,16,18,FONT_TITLE,COLOR_WHITE,"OFF");
        gfx_print(SCREEN_TOP,16,54,FONT_REGULAR,COLOR_WHITE,"AuroraOS native runtime");
        if(find_game(app_dir(),game,sizeof(game))) {
            gfx_print(SCREEN_BOTTOM,16,24,FONT_REGULAR,COLOR_WHITE,"OFF game data detected");
            gfx_print(SCREEN_BOTTOM,16,58,FONT_SMALL,COLOR_GRAY,"A: enter map runtime");
            gfx_print(SCREEN_BOTTOM,16,90,FONT_SMALL,COLOR_GRAY,"START: exit");
            if(hid_keys_down()&KEY_A) { off_engine_run(game); }
        } else {
            gfx_print(SCREEN_BOTTOM,16,24,FONT_REGULAR,COLOR_WHITE,"Game data not found");
            gfx_print(SCREEN_BOTTOM,16,58,FONT_SMALL,COLOR_GRAY,"Place game data in OFF's app folder");
            gfx_print(SCREEN_BOTTOM,16,78,FONT_SMALL,COLOR_GRAY,"Folder must contain RPG_RT.ldb and RPG_RT.lmt");
        }
        if(hid_keys_down()&KEY_START) break;
    }
    return 0;
}

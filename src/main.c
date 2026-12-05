/* OFF for AuroraOS: launch the one supplied OFF project from the app
 * directory. All game files (database, maps, charset, chipset, audio, etc.)
 * live directly in the sibling /OFF/ folder beside OFF.bin. No translation picker or nested
 * project-folder discovery is enabled in this full-game build. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>

static int valid_off_game(const char *root) {
    char path[768];
    FILE *file;
    if (!root || !*root) return 0;

    if (snprintf(path,sizeof(path),"%s/RPG_RT.ldb",root)>=(int)sizeof(path))
        return 0;
    file=fopen(path,"rb");
    if (!file) return 0;
    fclose(file);

    if (snprintf(path,sizeof(path),"%s/RPG_RT.lmt",root)>=(int)sizeof(path))
        return 0;
    file=fopen(path,"rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

int off_choose_game_directory(char *out, size_t cap) {
    const char *app_root=app_dir();
    if (!out || cap==0 || !app_root || !*app_root) return 0;
    if (snprintf(out,cap,"%s/OFF",app_root)>=(int)cap) return 0;
    if (!valid_off_game(out)) return 0;
    return 1;
}

int off_easyrpg_application_main(void);

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return off_easyrpg_application_main();
}

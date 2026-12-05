/* OFF for AuroraOS: launch the one supplied OFF project from the
 * AuroraOS C app data directory. app_dir() already resolves to
 * SD:/Aurora/Apps/C/OFF for OFF.bin, so game files live directly there. */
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
    if (snprintf(out,cap,"%s",app_root)>=(int)cap) return 0;
    if (!valid_off_game(out)) return 0;
    return 1;
}

int off_easyrpg_application_main(void);

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return off_easyrpg_application_main();
}

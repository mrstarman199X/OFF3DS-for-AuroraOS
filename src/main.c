/* OFF for AuroraOS: read the complete game directly from the app's ROMFS.
 * Game assets stay embedded and read-only; writable saves live in app_dir(). */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>

int off_easyrpg_application_main(void);

int main(void) {
    return off_easyrpg_application_main();
}

int off_choose_game_directory(char *out, size_t capacity) {
    static const char game_dir[] = "romfs:/OFF.fr";
    if (!out || capacity <= sizeof(game_dir) - 1)
        return 0;
    memcpy(out, game_dir, sizeof(game_dir));
    return 1;
}

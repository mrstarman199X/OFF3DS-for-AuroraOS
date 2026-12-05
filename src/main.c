/* OFF for AuroraOS: locate the supplied OFF project in the C app data
 * directory. Aurora creates app_dir() as SD:/Aurora/Apps/C/OFF for OFF.bin.
 * Also accept the earlier nested OFF/ layout so existing SD cards keep working. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>

static int valid_off_game(const char *root) {
    char path[768];
    FILE *file;
    if (!root || !*root) return 0;

    if (snprintf(path, sizeof(path), "%s/RPG_RT.ldb", root) >= (int)sizeof(path))
        return 0;
    file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);

    if (snprintf(path, sizeof(path), "%s/RPG_RT.lmt", root) >= (int)sizeof(path))
        return 0;
    file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

int off_choose_game_directory(char *out, size_t cap) {
    const char *root = app_dir();
    char candidates[5][640];
    size_t count = 0;
    size_t i;

    if (!out || cap == 0) return 0;

    /* Preferred location: the folder Aurora creates for OFF.bin. */
    if (root && *root) {
        if (snprintf(candidates[count], sizeof(candidates[count]), "%s", root)
                < (int)sizeof(candidates[count]))
            ++count;
        /* Backward compatibility with the previously documented nested path. */
        if (snprintf(candidates[count], sizeof(candidates[count]), "%s/OFF", root)
                < (int)sizeof(candidates[count]))
            ++count;
    }

    /* Explicit Aurora C-app paths cover launchers that provide a shortened
       or noncanonical app_dir() string. These resolve to the same app folder. */
    const char *absolute_paths[] = {
        "/Aurora/Apps/C/OFF",
        "0:/Aurora/Apps/C/OFF",
        "sdmc:/Aurora/Apps/C/OFF"
    };
    for (i = 0; i < sizeof(absolute_paths) / sizeof(absolute_paths[0]); ++i) {
        if (count >= sizeof(candidates) / sizeof(candidates[0])) break;
        snprintf(candidates[count++], sizeof(candidates[0]), "%s", absolute_paths[i]);
    }

    for (i = 0; i < count; ++i) {
        if (valid_off_game(candidates[i])) {
            if (snprintf(out, cap, "%s", candidates[i]) >= (int)cap) return 0;
            return 1;
        }
    }
    return 0;
}

int off_easyrpg_application_main(void);

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return off_easyrpg_application_main();
}

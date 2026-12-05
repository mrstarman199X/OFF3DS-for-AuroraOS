/* OFF AuroraOS application entry and game-directory discovery. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>

#ifdef __cplusplus
extern "C" {
#endif
int off_easyrpg_application_main(void);
int off_find_game_directory(char *out, size_t cap);
#ifdef __cplusplus
}
#endif

static int valid_game(const char *path) {
    char file[640];
    FILE *fp;
    snprintf(file, sizeof(file), "%s/RPG_RT.ldb", path);
    fp = fopen(file, "rb");
    if (!fp) return 0;
    fclose(fp);
    snprintf(file, sizeof(file), "%s/RPG_RT.lmt", path);
    fp = fopen(file, "rb");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

int off_find_game_directory(char *out, size_t cap) {
    const char *base = app_dir();
    DIR *dir;
    struct dirent *entry;
    char candidate[640];

    if (!base || !out || cap == 0) return 0;
    dir = opendir(base);
    if (dir) {
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_name[0] == '.') continue;
            if (snprintf(candidate, sizeof(candidate), "%s/%s",
                         base, entry->d_name) >= (int)sizeof(candidate)) continue;
            if (valid_game(candidate)) {
                snprintf(out, cap, "%s", candidate);
                closedir(dir);
                return 1;
            }
        }
        closedir(dir);
    }
    if (valid_game(base)) {
        snprintf(out, cap, "%s", base);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return off_easyrpg_application_main();
}

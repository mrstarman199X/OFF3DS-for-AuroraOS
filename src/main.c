/* OFF-specific AuroraOS entry point and multi-translation picker. */
#include <aurora_app.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>

#define OFF_MAX_PROJECTS 32
#define OFF_PATH_CAP 640
#define OFF_MAX_DEPTH 5

static char project_paths[OFF_MAX_PROJECTS][OFF_PATH_CAP];
static int project_count;

static int valid_off_root(const char *root) {
    char marker[OFF_PATH_CAP + 32];
    FILE *fp;
    if (snprintf(marker, sizeof(marker), "%s/Monster/dedan.png", root) >= (int)sizeof(marker)) return 0;
    fp = fopen(marker, "rb");
    if (!fp) return 0;
    fclose(fp);
    if (snprintf(marker, sizeof(marker), "%s/Title/off.png", root) >= (int)sizeof(marker)) return 0;
    fp = fopen(marker, "rb");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

static int valid_game(const char *path) {
    char file[OFF_PATH_CAP + 32];
    FILE *fp;
    if (snprintf(file, sizeof(file), "%s/RPG_RT.ldb", path) >= (int)sizeof(file))
        return 0;
    fp = fopen(file, "rb");
    if (!fp) return 0;
    fclose(fp);
    if (snprintf(file, sizeof(file), "%s/RPG_RT.lmt", path) >= (int)sizeof(file))
        return 0;
    fp = fopen(file, "rb");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

static int is_off_asset_directory(const char *name) {
    static const char *const assets[] = {
        "Backdrop", "Battle", "BattleCharSet", "BattleWeapon", "CharSet",
        "ChipSet", "FaceSet", "GameOver", "Monster", "Panorama", "Picture",
        "Sound", "System", "System2", "Title", NULL
    };
    int i;
    for (i = 0; assets[i]; ++i)
        if (strcmp(name, assets[i]) == 0) return 1;
    return 0;
}

static void add_project(const char *path);
static int safe_relative_path(const char *path);

/* The app can index raw OFF folders on first launch. The converter script
   writes the same format during package creation, but this lets a user copy
   new OFF translation folders onto the SD card without running a PC tool. */
static void save_project_index(const char *base) {
    char index_path[OFF_PATH_CAP];
    const size_t base_len = strlen(base);
    FILE *fp;
    if (snprintf(index_path, sizeof(index_path), "%s/OFF_TRANSLATIONS.idx", base) >=
        (int)sizeof(index_path)) return;
    fp = fopen(index_path, "wb");
    if (!fp) return;

    for (int i = 0; i < project_count; ++i) {
        const char *relative = NULL;
        if (strcmp(project_paths[i], base) == 0) {
            relative = ".";
        } else if (strncmp(project_paths[i], base, base_len) == 0 &&
                   project_paths[i][base_len] == '/') {
            relative = project_paths[i] + base_len + 1;
        }
        if (!relative || !safe_relative_path(relative)) continue;
        fwrite(relative, 1, strlen(relative), fp);
        fputc(10, fp);
    }
    fclose(fp);
}

static int safe_relative_path(const char *path) {
    const char *p = path;
    if (!path || !*path || path[0] == '/' || path[0] == '\\') return 0;
    while (*p) {
        const char *start = p;
        while (*p && *p != '/' && *p != '\\') ++p;
        if (p - start == 2 && start[0] == '.' && start[1] == '.') return 0;
        if (*p) ++p;
    }
    return 1;
}

static int load_project_index(const char *base) {
    char index_path[OFF_PATH_CAP];
    char relative[OFF_PATH_CAP];
    FILE *fp;
    if (snprintf(index_path, sizeof(index_path), "%s/OFF_TRANSLATIONS.idx", base) >=
        (int)sizeof(index_path)) return 0;
    fp = fopen(index_path, "rb");
    if (!fp) return 0;
    project_count = 0;
    while (fgets(relative, sizeof(relative), fp) && project_count < OFF_MAX_PROJECTS) {
        size_t n = strlen(relative);
        char full[OFF_PATH_CAP];
        while (n && (relative[n - 1] == '\n' || relative[n - 1] == '\r'))
            relative[--n] = 0;
        if (!n || !safe_relative_path(relative)) continue;
        if (strcmp(relative, ".") == 0) {
            add_project(base);
        } else if (snprintf(full, sizeof(full), "%s/%s", base, relative) <
                   (int)sizeof(full) && valid_game(full)) {
            add_project(full);
        }
    }
    fclose(fp);
    return project_count > 0;
}

static void add_project(const char *path) {
    int i;
    if (project_count >= OFF_MAX_PROJECTS) return;
    for (i = 0; i < project_count; ++i)
        if (strcmp(project_paths[i], path) == 0) return;
    snprintf(project_paths[project_count], OFF_PATH_CAP, "%s", path);
    ++project_count;
}

static void scan_projects(const char *path, int depth) {
    DIR *dir;
    struct dirent *entry;
    if (depth > OFF_MAX_DEPTH || project_count >= OFF_MAX_PROJECTS) return;

    if (valid_game(path))
        add_project(path);

    dir = opendir(path);
    if (!dir) return;
    while ((entry = readdir(dir)) != NULL) {
        char child[OFF_PATH_CAP];
        struct stat st;
        if (entry->d_name[0] == '.') continue;
        if (is_off_asset_directory(entry->d_name)) continue;
        if (snprintf(child, sizeof(child), "%s/%s", path, entry->d_name) >=
            (int)sizeof(child)) continue;
        if (stat(child, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        scan_projects(child, depth + 1);
        if (project_count >= OFF_MAX_PROJECTS) break;
    }
    closedir(dir);
}

static int compare_paths(const void *a, const void *b) {
    const char *pa = (const char *)a;
    const char *pb = (const char *)b;
    return strcmp(pa, pb);
}

static const char *project_label(const char *path, const char *base) {
    const char *slash;
    if (strcmp(path, base) == 0) return "OFF (default project)";
    slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* The app folder may contain the original OFF project at its root, plus any
 * number of complete community translations in arbitrarily named subfolders.
 * EasyRPG's own Meta.ini translation support also remains available inside
 * each selected project because the converter never rearranges those files. */
int off_choose_game_directory(char *out, size_t cap) {
    const char *base = app_dir();
    int selected = 0;
    int first_visible = 0;
    const int visible_rows = 9;

    /* OFF-specific signature check: this is not a general RPG Maker launcher.
       Find game databases first so OFF.fr (or any arbitrarily named translation
       directory) may be placed directly below the app's data folder. */
    if (!base || !out || cap == 0) return 0;
    project_count = 0;
    /* Hold SELECT when launching to refresh the on-device translation index
       after copying another OFF translation folder onto the SD card. */
    const int force_reindex = (hid_keys_held() & KEY_SELECT) != 0;
    /* Prefer the prebuilt/on-device index. If absent or explicitly refreshed,
       discover raw OFF folders once and write the index for later launches. */
    if (force_reindex || !load_project_index(base)) {
        project_count = 0;
        scan_projects(base, 0);
        if (project_count > 0)
            save_project_index(base);
    }
    if (project_count == 0) return 0;

    int has_off_signature = valid_off_root(base);
    for (int i = 0; i < project_count && !has_off_signature; ++i)
        has_off_signature = valid_off_root(project_paths[i]);
    if (!has_off_signature) {
        project_count = 0;
        return 0;
    }
    qsort(project_paths, (size_t)project_count, sizeof(project_paths[0]),
          compare_paths);
    if (project_count == 1) {
        snprintf(out, cap, "%s", project_paths[0]);
        return 1;
    }

    while (app_loop()) {
        uint32_t pressed;
        int row;

        gfx_clear(SCREEN_TOP, RGB(8, 8, 18));
        gfx_rect(SCREEN_TOP, 0, 0, 400, 8, RGB(95, 25, 30));
        gfx_print(SCREEN_TOP, 16, 22, FONT_TITLE, COLOR_WHITE, "OFF");
        gfx_print(SCREEN_TOP, 16, 55, FONT_REGULAR, COLOR_GRAY,
                  "Choose your translation");

        gfx_clear(SCREEN_BOTTOM, RGB(10, 10, 18));
        gfx_print(SCREEN_BOTTOM, 10, 8, FONT_SMALL, COLOR_GRAY,
                  "OFF GAME DATA");
        for (row = 0; row < visible_rows; ++row) {
            int index = first_visible + row;
            int y = 34 + row * 22;
            if (index >= project_count) break;
            if (index == selected)
                gfx_rect(SCREEN_BOTTOM, 4, y - 2, 312, 20,
                         RGB(55, 28, 36));
            gfx_print(SCREEN_BOTTOM, 12, y, FONT_SMALL,
                      index == selected ? COLOR_WHITE : COLOR_GRAY,
                      "%s", project_label(project_paths[index], base));
        }
        gfx_print(SCREEN_BOTTOM, 8, 226, FONT_SMALL, COLOR_GRAY,
                  "D-Pad: move   A: select");

        pressed = hid_keys_down();
        if (pressed & KEY_UP) {
            if (selected > 0) --selected;
        } else if (pressed & KEY_DOWN) {
            if (selected + 1 < project_count) ++selected;
        } else if (pressed & (KEY_A | KEY_START)) {
            snprintf(out, cap, "%s", project_paths[selected]);
            return 1;
        }

        if (hid_touch_down()) {
            int y = hid_touch_y();
            int tapped = first_visible + (y - 34) / 22;
            if (y >= 34 && y < 34 + visible_rows * 22 &&
                tapped >= 0 && tapped < project_count) {
                snprintf(out, cap, "%s", project_paths[tapped]);
                return 1;
            }
        }

        if (selected < first_visible)
            first_visible = selected;
        else if (selected >= first_visible + visible_rows)
            first_visible = selected - visible_rows + 1;
    }
    return 0;
}

int off_easyrpg_application_main(void);

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return off_easyrpg_application_main();
}

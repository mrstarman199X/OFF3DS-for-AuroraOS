/*
 * OFF AuroraOS save editor.
 * Uses liblcf's native RPG Maker 2003 LSD reader/writer so unrelated save
 * sections are retained instead of patching binary offsets.
 */
#include <aurora_app.h>
#include <lcf/lsd/reader.h>
#include <lcf/rpg/save.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

namespace {
constexpr int kSlots = 15;
constexpr int kFields = 6;
const char *field_names[kFields] = {"HP", "CP", "Level", "EXP", "Gold", "Item Qty"};

bool file_exists(const std::string &path) {
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

bool copy_file(const std::string &from, const std::string &to) {
    FILE *in = std::fopen(from.c_str(), "rb");
    if (!in) return false;
    FILE *out = std::fopen(to.c_str(), "wb");
    if (!out) { std::fclose(in); return false; }
    char buffer[4096];
    bool ok = true;
    size_t n;
    while ((n = std::fread(buffer, 1, sizeof(buffer), in)) != 0) {
        if (std::fwrite(buffer, 1, n, out) != n) { ok = false; break; }
    }
    if (std::ferror(in)) ok = false;
    if (std::fclose(in) != 0) ok = false;
    if (std::fclose(out) != 0) ok = false;
    return ok;
}

int32_t *field_ptr(lcf::rpg::Save &save, int actor, int field) {
    if (field == 4) return &save.inventory.gold;
    if (actor < 0 || actor >= static_cast<int>(save.actors.size())) return nullptr;
    auto &a = save.actors[static_cast<size_t>(actor)];
    switch (field) {
        case 0: return &a.current_hp;
        case 1: return &a.current_sp;
        case 2: return &a.level;
        case 3: return &a.exp;
        default: return nullptr;
    }
}

int32_t max_for_field(int field) {
    switch (field) {
        case 0: case 1: return 999999;
        case 2: return 99;
        case 3: return 99999999;
        case 5: return 99;
        default: return 9999999;
    }
}

std::string slot_path(const char *dir, int slot) {
    char name[24];
    std::snprintf(name, sizeof(name), "/Save%02d.lsd", slot);
    return std::string(dir) + name;
}

void draw_line(int y, const char *text, uint32_t color = COLOR_WHITE) {
    gfx_print(SCREEN_BOTTOM, 14, y, FONT_REGULAR, color, "%s", text);
}

bool save_safely(const std::string &path, const lcf::rpg::Save &save) {
    const std::string temp = path + ".tmp";
    const std::string backup_temp = path + ".bak.tmp";
    const std::string backup = path + ".bak";

    // Serialize completely before touching either the current save or backup.
    {
        std::ofstream out(temp.c_str(), std::ios::binary | std::ios::trunc);
        if (!out || !lcf::LSD_Reader::Save(out, save, lcf::EngineVersion::e2k3) || !out.good()) {
            std::remove(temp.c_str());
            return false;
        }
        out.close();
        if (!out.good()) {
            std::remove(temp.c_str());
            return false;
        }
    }

    // Stage the backup separately so a failed copy cannot destroy the last
    // known-good .bak. Rename publishes the complete backup in one step.
    std::remove(backup_temp.c_str());
    if (!copy_file(path, backup_temp)) {
        std::remove(temp.c_str());
        std::remove(backup_temp.c_str());
        return false;
    }
    if (std::rename(backup_temp.c_str(), backup.c_str()) != 0) {
        std::remove(temp.c_str());
        std::remove(backup_temp.c_str());
        return false;
    }

    // POSIX rename replaces the destination atomically. Unlike remove()+rename(),
    // this never leaves the active save path missing between the two operations.
    if (std::rename(temp.c_str(), path.c_str()) != 0) {
        std::remove(temp.c_str());
        return false;
    }
    return true;
}

void draw_slot_screen(int slot, const bool *valid, int selected) {
    gfx_clear(SCREEN_TOP, RGB(10, 10, 12));
    gfx_clear(SCREEN_BOTTOM, RGB(10, 10, 12));
    gfx_print(SCREEN_TOP, 16, 18, FONT_TITLE, COLOR_WHITE, "OFF");
    gfx_print(SCREEN_TOP, 16, 58, FONT_REGULAR, COLOR_WHITE, "SAVE EDITOR");
    gfx_print(SCREEN_BOTTOM, 12, 12, FONT_BOLD, COLOR_WHITE, "SELECT A SAVE");
    for (int i = 0; i < 8; ++i) {
        const int s = slot + i;
        if (s > kSlots) break;
        gfx_print(SCREEN_BOTTOM, 18, 38 + i * 22, FONT_REGULAR,
                  s == selected ? COLOR_WHITE : COLOR_GRAY,
                  "%c Save %02d   %s", s == selected ? '>' : ' ', s,
                  valid[s] ? "Ready" : "Empty");
    }
    draw_line(222, "UP/DOWN: SLOT   A: OPEN   B: EXIT", COLOR_WHITE);
}

void draw_editor_screen(const lcf::rpg::Save &save, int actor, int field,
                        int item_slot, const char *status) {
    gfx_clear(SCREEN_TOP, RGB(10, 10, 12));
    gfx_clear(SCREEN_BOTTOM, RGB(10, 10, 12));
    gfx_print(SCREEN_TOP, 16, 18, FONT_TITLE, COLOR_WHITE, "OFF");
    gfx_print(SCREEN_TOP, 16, 58, FONT_REGULAR, COLOR_WHITE, "SAVE EDITOR");
    gfx_print(SCREEN_TOP, 16, 90, FONT_SMALL, COLOR_GRAY,
              "Changes are written only when you confirm.");
    gfx_print(SCREEN_BOTTOM, 12, 10, FONT_BOLD, COLOR_WHITE, "CHARACTER / VALUES");
    if (save.actors.empty()) {
        draw_line(48, "No character data in this save.", COLOR_GRAY);
    } else {
        const int count = static_cast<int>(save.actors.size());
        const auto &a = save.actors[static_cast<size_t>(actor)];
        gfx_print(SCREEN_BOTTOM, 14, 36, FONT_REGULAR, COLOR_WHITE,
                  "Actor %d/%d  ID %d", actor + 1, count, a.ID);
        gfx_print(SCREEN_BOTTOM, 14, 58, FONT_SMALL, COLOR_GRAY,
                  "Use LEFT/RIGHT to choose character");
    }
    for (int i = 0; i < kFields; ++i) {
        const int y = 78 + i * 20;
        int32_t value = 0;
        if (i == 4) value = save.inventory.gold;
        else if (i == 5 && item_slot >= 0 &&
                 item_slot < static_cast<int>(save.inventory.item_counts.size()))
            value = save.inventory.item_counts[static_cast<size_t>(item_slot)];
        else if (i < 4 && !save.actors.empty()) {
            const auto &a = save.actors[static_cast<size_t>(actor)];
            if (i == 0) value = a.current_hp;
            if (i == 1) value = a.current_sp;
            if (i == 2) value = a.level;
            if (i == 3) value = a.exp;
        }
        if (i == 5) {
            const int item_id = item_slot >= 0 &&
                item_slot < static_cast<int>(save.inventory.item_ids.size())
                ? save.inventory.item_ids[static_cast<size_t>(item_slot)] : -1;
            gfx_print(SCREEN_BOTTOM, 18, y, FONT_REGULAR,
                      i == field ? COLOR_WHITE : COLOR_GRAY,
                      "%c Item %d  Qty %ld", i == field ? '>' : ' ',
                      item_id, static_cast<long>(value));
        } else {
            gfx_print(SCREEN_BOTTOM, 18, y, FONT_REGULAR,
                      i == field ? COLOR_WHITE : COLOR_GRAY,
                      "%c %-5s  %ld", i == field ? '>' : ' ', field_names[i],
                      static_cast<long>(value));
        }
    }
    gfx_print(SCREEN_BOTTOM, 12, 204, FONT_SMALL, COLOR_GRAY, "%s", status);
    draw_line(229, "UP/DOWN FIELD  L/R ACTOR OR ITEM  LEFT/RIGHT +/-  A SAVE  B BACK", COLOR_WHITE);
}
}

extern "C" int off_save_editor_run(const char *game_dir) {
    if (!game_dir || !*game_dir) return 1;
    bool valid[kSlots + 1] = {};
    for (int i = 1; i <= kSlots; ++i) valid[i] = file_exists(slot_path(game_dir, i));

    int selected = 1;
    int first_visible = 1;
    bool in_editor = false;
    int actor = 0;
    int field = 0;
    int item_slot = 0;
    int slot = 0;
    std::unique_ptr<lcf::rpg::Save> save;
    char status[64] = "Original save is untouched until you press A to save.";
    bool running = true;

    while (running && app_loop()) {
        const uint32_t keys = hid_keys_down();
        if (!in_editor) {
            if (keys & KEY_UP) selected = std::max(1, selected - 1);
            if (keys & KEY_DOWN) selected = std::min(kSlots, selected + 1);
            if (selected < first_visible) first_visible = selected;
            if (selected >= first_visible + 8) first_visible = selected - 7;
            if (keys & KEY_B) running = false;
            if (keys & KEY_A) {
                if (valid[selected]) {
                    const std::string path = slot_path(game_dir, selected);
                    save = lcf::LSD_Reader::Load(path);
                    if (save) {
                        slot = selected;
                        actor = 0;
                        field = 0;
                        in_editor = true;
                        std::snprintf(status, sizeof(status), "Editing Save %02d", slot);
                    } else {
                        std::snprintf(status, sizeof(status), "Could not read this save.");
                    }
                } else {
                    std::snprintf(status, sizeof(status), "That save slot is empty.");
                }
            }
            draw_slot_screen(first_visible, valid, selected);
            if (status[0]) gfx_print(SCREEN_TOP, 16, 122, FONT_SMALL, COLOR_GRAY, "%s", status);
        } else {
            if (keys & KEY_B) {
                in_editor = false;
                save.reset();
                std::snprintf(status, sizeof(status), "Choose another save or press B to exit.");
            }
            if (keys & KEY_UP) field = (field + kFields - 1) % kFields;
            if (keys & KEY_DOWN) field = (field + 1) % kFields;
            if (field == 5 && !save->inventory.item_counts.empty()) {
                const int count = static_cast<int>(save->inventory.item_counts.size());
                if (keys & KEY_L) item_slot = (item_slot + count - 1) % count;
                if (keys & KEY_R) item_slot = (item_slot + 1) % count;
            } else if (field < 4 && !save->actors.empty()) {
                const int count = static_cast<int>(save->actors.size());
                if (keys & KEY_L) actor = (actor + count - 1) % count;
                if (keys & KEY_R) actor = (actor + 1) % count;
            }
            int32_t *value = field == 5 ? nullptr : field_ptr(*save, actor, field);
            if (field == 5 && item_slot < static_cast<int>(save->inventory.item_counts.size()) &&
                (keys & (KEY_LEFT | KEY_RIGHT | KEY_X | KEY_Y))) {
                int qty = save->inventory.item_counts[static_cast<size_t>(item_slot)];
                int delta = (keys & (KEY_X | KEY_Y)) ? 10 : 1;
                if (keys & (KEY_LEFT | KEY_X)) delta = -delta;
                save->inventory.item_counts[static_cast<size_t>(item_slot)] =
                    static_cast<uint8_t>(std::max(0, std::min(99, qty + delta)));
            } else if (value && (keys & (KEY_LEFT | KEY_RIGHT | KEY_X | KEY_Y))) {
                int64_t delta = 1;
                if (keys & (KEY_X | KEY_Y)) delta = 10;
                if (keys & (KEY_LEFT | KEY_X)) delta = -delta;
                const int64_t next = std::max<int64_t>(0,
                    std::min<int64_t>(max_for_field(field), static_cast<int64_t>(*value) + delta));
                *value = static_cast<int32_t>(next);
            }
            if (keys & KEY_A) {
                const std::string path = slot_path(game_dir, slot);
                if (save_safely(path, *save)) {
                    std::snprintf(status, sizeof(status), "Saved. Backup: Save%02d.lsd.bak", slot);
                    valid[slot] = true;
                } else {
                    std::snprintf(status, sizeof(status), "Save failed; original was preserved.");
                }
            }
            draw_editor_screen(*save, actor, field, item_slot, status);
        }
    }
    gfx_clear(SCREEN_TOP, RGB(0, 0, 0));
    gfx_clear(SCREEN_BOTTOM, RGB(0, 0, 0));
    return 1;
}

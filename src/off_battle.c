/* Native RPG Maker 2003 battle database reader.
 * The field IDs follow liblcf's RPG2003 LCF schema.
 */
#include "off_battle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_var(const unsigned char *b, size_t end, size_t *p, uint32_t *out) {
    uint32_t v = 0;
    unsigned int n = 0;
    unsigned char c;
    do {
        if (*p >= end || n++ >= 5) return 0;
        c = b[(*p)++];
        v = (v << 7) | (uint32_t)(c & 0x7f);
    } while (c & 0x80);
    *out = v;
    return 1;
}

static int field_next(const unsigned char *b, size_t end, size_t *p,
                      uint32_t *id, size_t *value, size_t *length) {
    uint32_t n;
    if (!read_var(b, end, p, id)) return 0;
    if (*id == 0) return 2;
    if (!read_var(b, end, p, &n) || n > end - *p) return 0;
    *value = *p;
    *length = (size_t)n;
    *p += n;
    return 1;
}

static int field_int(const unsigned char *b, size_t at, size_t len, int *out) {
    uint32_t v;
    size_t p = at;
    if (!len || !read_var(b, at + len, &p, &v)) return 0;
    *out = (int)v;
    return 1;
}

static void field_string(const unsigned char *b, size_t at, size_t len,
                         char *out, size_t cap) {
    size_t n = len < cap - 1 ? len : cap - 1;
    if (!cap) return;
    memcpy(out, b + at, n);
    out[n] = 0;
}

static int parse_enemy_records(const unsigned char *b, size_t at, size_t end,
                               OffBattleDatabase *db) {
    uint32_t count, i;
    if (!read_var(b, end, &at, &count) || count > OFF_BATTLE_MAX_ENEMIES)
        return 0;
    for (i = 0; i < count; ++i) {
        uint32_t record, fid;
        size_t p, value, len;
        OffBattleEnemy *e;
        int rc;
        if (!read_var(b, end, &at, &record)) return 0;
        if (record == 0) continue;
        e = &db->enemies[db->enemy_count++];
        memset(e, 0, sizeof(*e));
        e->id = (int)record;
        while (at < end) {
            rc = field_next(b, end, &at, &fid, &value, &len);
            if (rc == 2) break;
            if (rc != 1) return 0;
            switch (fid) {
                case 0x01: field_string(b,value,len,e->name,sizeof(e->name)); break;
                case 0x02: field_string(b,value,len,e->graphic,sizeof(e->graphic)); break;
                case 0x04: field_int(b,value,len,&e->max_hp); break;
                case 0x05: field_int(b,value,len,&e->max_sp); break;
                case 0x06: field_int(b,value,len,&e->attack); break;
                case 0x07: field_int(b,value,len,&e->defense); break;
                case 0x08: field_int(b,value,len,&e->spirit); break;
                case 0x09: field_int(b,value,len,&e->agility); break;
                case 0x0b: field_int(b,value,len,&e->exp); break;
                case 0x0c: field_int(b,value,len,&e->gold); break;
                case 0x0d: field_int(b,value,len,&e->drop_id); break;
                case 0x0e: field_int(b,value,len,&e->drop_rate); break;
                default: break;
            }
        }
    }
    return 1;
}

static int parse_troop_members(const unsigned char *b, size_t at, size_t end,
                               OffBattleTroop *t) {
    uint32_t count, i;
    if (!read_var(b, end, &at, &count) || count > OFF_BATTLE_MAX_MEMBERS)
        return 0;
    for (i = 0; i < count; ++i) {
        uint32_t record, fid;
        size_t value, len;
        OffBattleMember *m;
        int rc;
        if (!read_var(b, end, &at, &record)) return 0;
        if (!record) continue;
        m = &t->members[t->member_count++];
        memset(m, 0, sizeof(*m));
        while (at < end) {
            rc = field_next(b, end, &at, &fid, &value, &len);
            if (rc == 2) break;
            if (rc != 1) return 0;
            switch (fid) {
                case 0x01: field_int(b,value,len,&m->enemy_id); break;
                case 0x02: field_int(b,value,len,&m->x); break;
                case 0x03: field_int(b,value,len,&m->y); break;
                case 0x04: field_int(b,value,len,&m->hidden); break;
                default: break;
            }
        }
    }
    return 1;
}

static int parse_troop_records(const unsigned char *b, size_t at, size_t end,
                               OffBattleDatabase *db) {
    uint32_t count, i;
    if (!read_var(b, end, &at, &count) || count > OFF_BATTLE_MAX_TROOPS)
        return 0;
    for (i = 0; i < count; ++i) {
        uint32_t record, fid;
        size_t value, len;
        OffBattleTroop *t;
        int rc;
        if (!read_var(b, end, &at, &record)) return 0;
        if (!record) continue;
        t = &db->troops[db->troop_count++];
        memset(t, 0, sizeof(*t));
        t->id = (int)record;
        while (at < end) {
            rc = field_next(b, end, &at, &fid, &value, &len);
            if (rc == 2) break;
            if (rc != 1) return 0;
            if (fid == 0x01) {
                field_string(b,value,len,t->name,sizeof(t->name));
            } else if (fid == 0x02) {
                if (!parse_troop_members(b,value,value+len,t)) return 0;
            }
        }
    }
    return 1;
}

int off_battle_database_load(const char *game_dir, OffBattleDatabase *out) {
    char path[768];
    FILE *f;
    long size;
    unsigned char *b;
    size_t at = 12;
    int got_enemies = 0, got_troops = 0;
    if (!game_dir || !out) return 0;
    memset(out, 0, sizeof(*out));
    if (snprintf(path,sizeof(path),"%s/RPG_RT.ldb",game_dir) >= (int)sizeof(path))
        return 0;
    f = fopen(path,"rb");
    if (!f) return 0;
    if (fseek(f,0,SEEK_END) != 0) { fclose(f); return 0; }
    size = ftell(f);
    rewind(f);
    if (size < 16 || size > 16*1024*1024) { fclose(f); return 0; }
    b = (unsigned char*)malloc((size_t)size);
    if (!b) { fclose(f); return 0; }
    if (fread(b,1,(size_t)size,f) != (size_t)size) {
        fclose(f); free(b); return 0;
    }
    fclose(f);
    if (b[0] != 11 || memcmp(b+1,"LcfDataBase",11) != 0) {
        free(b); return 0;
    }
    while (at < (size_t)size) {
        uint32_t id;
        size_t value, len;
        int rc = field_next(b,(size_t)size,&at,&id,&value,&len);
        if (rc == 2) break;
        if (rc != 1) { free(b); return 0; }
        if (id == 0x0e) {
            if (!parse_enemy_records(b,value,value+len,out)) {
                free(b); return 0;
            }
            got_enemies = 1;
        } else if (id == 0x0f) {
            if (!parse_troop_records(b,value,value+len,out)) {
                free(b); return 0;
            }
            got_troops = 1;
        }
    }
    free(b);
    return got_enemies && got_troops && out->enemy_count > 0 && out->troop_count > 0;
}

const OffBattleEnemy *off_battle_enemy(const OffBattleDatabase *db, int id) {
    int i;
    if (!db || id <= 0) return 0;
    for (i=0;i<db->enemy_count;i++)
        if (db->enemies[i].id == id) return &db->enemies[i];
    return 0;
}

const OffBattleTroop *off_battle_troop(const OffBattleDatabase *db, int id) {
    int i;
    if (!db || id <= 0) return 0;
    for (i=0;i<db->troop_count;i++)
        if (db->troops[i].id == id) return &db->troops[i];
    return 0;
}

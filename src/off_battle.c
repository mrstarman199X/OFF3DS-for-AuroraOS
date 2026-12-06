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

static uint32_t field_bits(const unsigned char *b, size_t at, size_t len) {
    uint32_t v=0; size_t i, n=len<4?len:4;
    for(i=0;i<n;i++) v |= (uint32_t)b[at+i] << (8u*i);
    return v;
}

static void field_string(const unsigned char *b, size_t at, size_t len,
                         char *out, size_t cap) {
    size_t n = len < cap - 1 ? len : cap - 1;
    if (!cap) return;
    memcpy(out, b + at, n);
    out[n] = 0;
}


static int parse_enemy_actions(const unsigned char *b, size_t at, size_t end,
                               OffBattleEnemy *enemy) {
    uint32_t count,i;
    if(!read_var(b,end,&at,&count) || count>8) return 0;
    for(i=0;i<count;i++) {
        uint32_t record,fid; size_t value,len; int rc; OffBattleEnemyAction *a;
        if(!read_var(b,end,&at,&record)) return 0;
        if(!record) continue;
        a=&enemy->actions[enemy->action_count++]; memset(a,0,sizeof(*a));
        while(at<end) {
            rc=field_next(b,end,&at,&fid,&value,&len);
            if(rc==2) break;
            if(rc!=1) return 0;
            switch(fid) {
                case 0x01: field_int(b,value,len,&a->kind); break;
                case 0x02: field_int(b,value,len,&a->basic); break;
                case 0x03: field_int(b,value,len,&a->skill_id); break;
                case 0x04: field_int(b,value,len,&a->enemy_id); break;
                case 0x05: field_int(b,value,len,&a->condition_type); break;
                case 0x06: field_int(b,value,len,&a->condition_param1); break;
                case 0x07: field_int(b,value,len,&a->condition_param2); break;
                case 0x0d: field_int(b,value,len,&a->rating); break;
                default: break;
            }
        }
    }
    return 1;
}

static int parse_enemy_records(const unsigned char *b, size_t at, size_t end,
                               OffBattleDatabase *db) {
    uint32_t count, i;
    if (!read_var(b, end, &at, &count) || count > OFF_BATTLE_MAX_ENEMIES)
        return 0;
    for (i = 0; i < count; ++i) {
        uint32_t record, fid;
        size_t value, len;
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
                case 0x15: field_int(b,value,len,&e->critical_hit); break;
                case 0x16: field_int(b,value,len,&e->critical_hit_chance); break;
                case 0x1a: field_int(b,value,len,&e->miss); break;
                case 0x2a: if(!parse_enemy_actions(b,value,value+len,e)) return 0; break;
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

static void parse_troop_message_commands(const unsigned char *b,size_t at,size_t end,
                                             OffBattleTroop *troop,char *speaker,size_t speaker_cap) {
    while(at<end && troop->dialogue_count<12) {
        uint32_t code,indent,text_len,param_count,i;
        char text[160];
        if(!read_var(b,end,&at,&code) || !read_var(b,end,&at,&indent) ||
           !read_var(b,end,&at,&text_len) || text_len>end-at) return;
        (void)indent;
        text[0]=0;
        if(text_len) {
            size_t take=text_len<sizeof(text)-1?text_len:sizeof(text)-1;
            memcpy(text,b+at,take);
            text[take]=0;
        }
        at+=text_len;
        if(!read_var(b,end,&at,&param_count) || param_count>1024) return;
        for(i=0;i<param_count;i++) {
            uint32_t ignored;
            if(!read_var(b,end,&at,&ignored)) return;
        }
        if(code==10130 && text[0]) {
            snprintf(speaker,speaker_cap,"%s",text);
        } else if((code==10110 || code==20110) && text[0]) {
            OffBattleDialogue *d=&troop->dialogue[troop->dialogue_count++];
            snprintf(d->speaker,sizeof(d->speaker),"%s",speaker);
            snprintf(d->text,sizeof(d->text),"%s",text);
        }
        if(code==0) return;
    }
}

static void parse_troop_event_pages(const unsigned char *b,size_t at,size_t end,
                                    OffBattleTroop *troop) {
    uint32_t count,page;
    if(!read_var(b,end,&at,&count) || count>64) return;
    for(page=0;page<count;page++) {
        uint32_t record,fid;
        char speaker[48]="";
        if(!read_var(b,end,&at,&record)) return;
        if(!record) continue;
        while(at<end) {
            size_t value,len;
            int rc=field_next(b,end,&at,&fid,&value,&len);
            if(rc==2) break;
            if(rc!=1) return;
            if(fid==0x0c)
                parse_troop_message_commands(b,value,value+len,troop,speaker,sizeof(speaker));
        }
    }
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
            } else if (fid == 0x0b) {
                parse_troop_event_pages(b,value,value+len,t);
            }
        }
    }
    return 1;
}



static int parse_actor_skills(const unsigned char *b, size_t at, size_t end,
                              OffBattleActor *actor) {
    uint32_t count,i;
    if(!read_var(b,end,&at,&count) || count>64) return 0;
    for(i=0;i<count;i++) {
        uint32_t record,fid; size_t value,len; int rc,skill_id=0; 
        if(!read_var(b,end,&at,&record)) return 0;
        if(!record) continue;
        while(at<end) {
            rc=field_next(b,end,&at,&fid,&value,&len);
            if(rc==2) break;
            if(rc!=1) return 0;
            if(fid==0x02) field_int(b,value,len,&skill_id);
        }
        if(skill_id>0 && actor->skill_count<64)
            actor->skills[actor->skill_count++]=skill_id;
    }
    return 1;
}

static int parse_actor_records(const unsigned char *b, size_t at, size_t end,
                               OffBattleDatabase *db) {
    uint32_t count, i;
    if (!read_var(b,end,&at,&count) || count > OFF_BATTLE_MAX_ACTORS) return 0;
    for (i=0;i<count;i++) {
        uint32_t record,fid; size_t value,len; int rc; OffBattleActor *a;
        if (!read_var(b,end,&at,&record)) return 0;
        if (!record) continue;
        a=&db->actors[db->actor_count++]; memset(a,0,sizeof(*a)); a->id=(int)record;
        while (at<end) {
            rc=field_next(b,end,&at,&fid,&value,&len);
            if (rc==2) break; if (rc!=1) return 0;
            switch(fid) {
                case 0x01: field_string(b,value,len,a->name,sizeof(a->name)); break;
                case 0x03: field_string(b,value,len,a->character,sizeof(a->character)); break;
                case 0x07: field_int(b,value,len,&a->initial_level); break;
                case 0x08: field_int(b,value,len,&a->final_level); break;
                case 0x09: field_int(b,value,len,&a->critical_hit); break;
                case 0x0a: field_int(b,value,len,&a->critical_hit_chance); break;
                case 0x3f: if(!parse_actor_skills(b,value,value+len,a)) return 0; break;
                case 0x1f: {
                    int stat,level;
                    if (len >= 6u*99u*2u) {
                        for(stat=0;stat<6;stat++) for(level=0;level<99;level++) {
                            size_t off=value+((size_t)stat*99u+(size_t)level)*2u;
                            a->parameters[stat][level]=(int16_t)(b[off]|((uint16_t)b[off+1]<<8));
                        }
                    }
                    break;
                }
                default: break;
            }
        }
    }
    return 1;
}

static int parse_skill_records(const unsigned char *b, size_t at, size_t end,
                               OffBattleDatabase *db) {
    uint32_t count,i;
    if (!read_var(b,end,&at,&count) || count>OFF_BATTLE_MAX_SKILLS) return 0;
    for(i=0;i<count;i++) {
        uint32_t record,fid; size_t value,len; int rc; OffBattleSkill *s;
        if(!read_var(b,end,&at,&record)) return 0;
        if(!record) continue;
        s=&db->skills[db->skill_count++]; memset(s,0,sizeof(*s)); s->id=(int)record;
        while(at<end) {
            rc=field_next(b,end,&at,&fid,&value,&len);
            if(rc==2) break;
            if(rc!=1) return 0;
            switch(fid) {
                case 0x01: field_string(b,value,len,s->name,sizeof(s->name)); break;
                case 0x02: field_string(b,value,len,s->description,sizeof(s->description)); break;
                case 0x08: field_int(b,value,len,&s->type); break;
                case 0x0b: field_int(b,value,len,&s->sp_cost); break;
                case 0x0c: field_int(b,value,len,&s->scope); break;
                case 0x0e: field_int(b,value,len,&s->animation_id); break;
                case 0x18: field_int(b,value,len,&s->power); break;
                case 0x15: field_int(b,value,len,&s->physical_rate); break;
                case 0x16: field_int(b,value,len,&s->magical_rate); break;
                case 0x17: field_int(b,value,len,&s->variance); break;
                case 0x19: field_int(b,value,len,&s->hit); break;
                case 0x14: field_int(b,value,len,&s->reverse_state_effect); break;
                case 0x2a: s->state_effects=field_bits(b,value,len); break;
                case 0x2c: s->attribute_effects=field_bits(b,value,len); break;
                case 0x1f: field_int(b,value,len,&s->affect_hp); break;
                case 0x20: field_int(b,value,len,&s->affect_sp); break;
                case 0x21: field_int(b,value,len,&s->affect_attack); break;
                case 0x22: field_int(b,value,len,&s->affect_defense); break;
                case 0x23: field_int(b,value,len,&s->affect_spirit); break;
                case 0x24: field_int(b,value,len,&s->affect_agility); break;
                default: break;
            }
        }
    }
    return 1;
}

static int parse_item_records(const unsigned char *b, size_t at, size_t end,
                              OffBattleDatabase *db) {
    uint32_t count,i;
    if(!read_var(b,end,&at,&count) || count>OFF_BATTLE_MAX_ITEMS) return 0;
    for(i=0;i<count;i++) {
        uint32_t record,fid; size_t value,len; int rc; OffBattleItem *it;
        if(!read_var(b,end,&at,&record)) return 0;
        if(!record) continue;
        it=&db->items[db->item_count++]; memset(it,0,sizeof(*it)); it->id=(int)record;
        while(at<end) {
            rc=field_next(b,end,&at,&fid,&value,&len);
            if(rc==2) break;
            if(rc!=1) return 0;
            switch(fid) {
                case 0x01: field_string(b,value,len,it->name,sizeof(it->name)); break;
                case 0x02: field_string(b,value,len,it->description,sizeof(it->description)); break;
                case 0x03: field_int(b,value,len,&it->type); break;
                case 0x05: field_int(b,value,len,&it->price); break;
                case 0x06: field_int(b,value,len,&it->uses); break;
                case 0x20: field_int(b,value,len,&it->recover_hp_rate); break;
                case 0x21: field_int(b,value,len,&it->recover_hp); break;
                case 0x22: field_int(b,value,len,&it->recover_sp_rate); break;
                case 0x23: field_int(b,value,len,&it->recover_sp); break;
                case 0x26: field_int(b,value,len,&it->ko_only); break;
                case 0x35: field_int(b,value,len,&it->skill_id); break;
                case 0x40: it->state_set=field_bits(b,value,len); break;
                case 0x43: field_int(b,value,len,&it->state_chance); break;
                default: break;
            }
        }
    }
    return 1;
}

static int parse_state_records(const unsigned char *b, size_t at, size_t end,
                               OffBattleDatabase *db) {
    uint32_t count,i;
    if(!read_var(b,end,&at,&count) || count>OFF_BATTLE_MAX_STATES) return 0;
    for(i=0;i<count;i++) {
        uint32_t record,fid; size_t value,len; int rc; OffBattleState *s;
        if(!read_var(b,end,&at,&record)) return 0;
        if(!record) continue;
        s=&db->states[db->state_count++]; memset(s,0,sizeof(*s)); s->id=(int)record;
        while(at<end) {
            rc=field_next(b,end,&at,&fid,&value,&len);
            if(rc==2) break;
            if(rc!=1) return 0;
            switch(fid) {
                case 0x01: field_string(b,value,len,s->name,sizeof(s->name)); break;
                case 0x04: field_int(b,value,len,&s->priority); break;
                case 0x05: field_int(b,value,len,&s->restriction); break;
                case 0x15: field_int(b,value,len,&s->hold_turn); break;
                case 0x16: field_int(b,value,len,&s->auto_release_prob); break;
                default: break;
            }
        }
    }
    return 1;
}



static void parse_system_sound(const unsigned char *b,size_t at,size_t end,
                               char *name,size_t cap) {
    uint32_t fid; size_t value,len;
    while(at<end) {
        int rc=field_next(b,end,&at,&fid,&value,&len);
        if(rc==2)break;
        if(rc!=1)break;
        if(fid==0x01)field_string(b,value,len,name,cap);
    }
}

static void parse_system_background(const unsigned char *b,size_t at,size_t end,
                                    OffBattleDatabase *db) {
    uint32_t fid; size_t value,len;
    while(at<end) {
        int rc=field_next(b,end,&at,&fid,&value,&len);
        if(rc==2)break;
        if(rc!=1)break;
        if(fid==0x54)
            field_string(b,value,len,db->test_background,sizeof(db->test_background));
        else if(fid==0x2d)parse_system_sound(b,value,value+len,db->battle_se,sizeof(db->battle_se));
        else if(fid==0x2f)parse_system_sound(b,value,value+len,db->enemy_attack_se,sizeof(db->enemy_attack_se));
        else if(fid==0x30)parse_system_sound(b,value,value+len,db->enemy_damaged_se,sizeof(db->enemy_damaged_se));
        else if(fid==0x31)parse_system_sound(b,value,value+len,db->actor_damaged_se,sizeof(db->actor_damaged_se));
        else if(fid==0x33)parse_system_sound(b,value,value+len,db->enemy_death_se,sizeof(db->enemy_death_se));
    }
}

int off_battle_database_load(const char *game_dir, OffBattleDatabase *out) {
    char path[768];
    FILE *f;
    long size;
    unsigned char *b;
    size_t at = 12;
    int got_actors=0, got_skills=0, got_items=0, got_states=0;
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
        if (id == 0x16) {
            parse_system_background(b,value,value+len,out);
        } else if (id == 0x0b) {
            if (!parse_actor_records(b,value,value+len,out)) { free(b); return 0; }
            got_actors=1;
        } else if (id == 0x0c) {
            if (!parse_skill_records(b,value,value+len,out)) { free(b); return 0; }
            got_skills=1;
        } else if (id == 0x0d) {
            if (!parse_item_records(b,value,value+len,out)) { free(b); return 0; }
            got_items=1;
        } else if (id == 0x12) {
            if (!parse_state_records(b,value,value+len,out)) { free(b); return 0; }
            got_states=1;
        } else if (id == 0x0e) {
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
    return got_actors && got_skills && got_items && got_states && got_enemies && got_troops
        && out->actor_count>0 && out->skill_count>0 && out->item_count>0
        && out->state_count>0 && out->enemy_count>0 && out->troop_count>0;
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

const OffBattleActor *off_battle_actor(const OffBattleDatabase *db, int id) {
    int i; if (!db || id<=0) return 0;
    for(i=0;i<db->actor_count;i++) if(db->actors[i].id==id) return &db->actors[i];
    return 0;
}
const OffBattleSkill *off_battle_skill(const OffBattleDatabase *db, int id) {
    int i; if (!db || id<=0) return 0;
    for(i=0;i<db->skill_count;i++) if(db->skills[i].id==id) return &db->skills[i];
    return 0;
}
const OffBattleItem *off_battle_item(const OffBattleDatabase *db, int id) {
    int i; if (!db || id<=0) return 0;
    for(i=0;i<db->item_count;i++) if(db->items[i].id==id) return &db->items[i];
    return 0;
}
const OffBattleState *off_battle_state(const OffBattleDatabase *db, int id) {
    int i; if (!db || id<=0) return 0;
    for(i=0;i<db->state_count;i++) if(db->states[i].id==id) return &db->states[i];
    return 0;
}

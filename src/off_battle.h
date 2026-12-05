#ifndef OFF_BATTLE_H
#define OFF_BATTLE_H

#include <stddef.h>
#include <stdint.h>

#define OFF_BATTLE_MAX_ACTORS 32
#define OFF_BATTLE_MAX_SKILLS 256
#define OFF_BATTLE_MAX_ITEMS 256
#define OFF_BATTLE_MAX_STATES 32
#define OFF_BATTLE_MAX_ENEMIES 256
#define OFF_BATTLE_MAX_TROOPS 256
#define OFF_BATTLE_MAX_MEMBERS 8

typedef struct {
    int id;
    int max_hp, max_sp, attack, defense, spirit, agility;
    int exp, gold, drop_id, drop_rate;
    char name[64];
    char graphic[64];
} OffBattleEnemy;

typedef struct {
    int enemy_id, x, y, hidden;
} OffBattleMember;

typedef struct {
    int id, initial_level, final_level, critical_hit, critical_hit_chance;
    char name[64], character[64];
} OffBattleActor;

typedef struct {
    int id, type, scope, sp_cost, power, hit, animation_id;\n    int physical_rate, magical_rate, variance, reverse_state_effect;\n    uint32_t state_effects, attribute_effects;
    int affect_hp, affect_sp, affect_attack, affect_defense, affect_spirit, affect_agility;
    char name[64], description[128];
} OffBattleSkill;

typedef struct {
    int id, type, uses, price, recover_hp, recover_hp_rate, recover_sp, recover_sp_rate;
    int skill_id, state_chance, ko_only;\n    uint32_t state_set;
    char name[64], description[128];
} OffBattleItem;

typedef struct {
    int id, restriction, priority, hold_turn, auto_release_prob;
    char name[64];
} OffBattleState;

typedef struct {
    int id, member_count;
    char name[64];
    OffBattleMember members[OFF_BATTLE_MAX_MEMBERS];
} OffBattleTroop;

typedef struct {
    int actor_count, skill_count, item_count, state_count;
    int enemy_count, troop_count;
    OffBattleActor actors[OFF_BATTLE_MAX_ACTORS];
    OffBattleSkill skills[OFF_BATTLE_MAX_SKILLS];
    OffBattleItem items[OFF_BATTLE_MAX_ITEMS];
    OffBattleState states[OFF_BATTLE_MAX_STATES];
    OffBattleEnemy enemies[OFF_BATTLE_MAX_ENEMIES];
    OffBattleTroop troops[OFF_BATTLE_MAX_TROOPS];
} OffBattleDatabase;

extern OffBattleDatabase off_battle_db;
extern int off_battle_db_valid;

/* Loads the RPG Maker 2003 combat database directly from RPG_RT.ldb. */
int off_battle_database_load(const char *game_dir, OffBattleDatabase *out);
int off_battle_run_test(const char *game_dir, int troop_id);\n\nconst OffBattleActor *off_battle_actor(const OffBattleDatabase *db, int id);
const OffBattleSkill *off_battle_skill(const OffBattleDatabase *db, int id);
const OffBattleItem *off_battle_item(const OffBattleDatabase *db, int id);
const OffBattleState *off_battle_state(const OffBattleDatabase *db, int id);
const OffBattleEnemy *off_battle_enemy(const OffBattleDatabase *db, int id);
const OffBattleTroop *off_battle_troop(const OffBattleDatabase *db, int id);

#endif

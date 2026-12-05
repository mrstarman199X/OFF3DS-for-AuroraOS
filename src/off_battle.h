#ifndef OFF_BATTLE_H
#define OFF_BATTLE_H

#include <stddef.h>
#include <stdint.h>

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
    int id, member_count;
    char name[64];
    OffBattleMember members[OFF_BATTLE_MAX_MEMBERS];
} OffBattleTroop;

typedef struct {
    int enemy_count, troop_count;
    OffBattleEnemy enemies[OFF_BATTLE_MAX_ENEMIES];
    OffBattleTroop troops[OFF_BATTLE_MAX_TROOPS];
} OffBattleDatabase;

extern OffBattleDatabase off_battle_db;
extern int off_battle_db_valid;

/* Loads the RPG Maker 2003 combat database directly from RPG_RT.ldb. */
int off_battle_database_load(const char *game_dir, OffBattleDatabase *out);
const OffBattleEnemy *off_battle_enemy(const OffBattleDatabase *db, int id);
const OffBattleTroop *off_battle_troop(const OffBattleDatabase *db, int id);

#endif

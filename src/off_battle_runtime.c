/* OFF's native RPG Maker 2003 battle loop (Old 3DS / AuroraOS). */
#include "off_battle.h"
#include <aurora_app.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int id, enemy, hp, sp, max_hp, max_sp;
    int atk, def, spi, agi, gauge, defending, alive;
    uint32_t states;
    int state_turns[32];
} BattleUnit;

static int sound_handles[5]={-2,-2,-2,-2,-2};
void off_battle_sound_reset(void) {
    int i; for(i=0;i<5;i++)sound_handles[i]=-2;
}
static void play_battle_sound(const char *game_dir,const char *name,int slot) {
    char path[800];
    if(slot<0 || slot>=5 || !name || !name[0] || !app_from_home() || !snd_available())return;
    if(sound_handles[slot]==-2) {
        if(snprintf(path,sizeof(path),"%s/Sound/%s.wav",game_dir,name)>=(int)sizeof(path))return;
        sound_handles[slot]=snd_load(path);
    }
    if(sound_handles[slot]>=0)snd_play_volume(sound_handles[slot],100);
}
static int clampi(int v,int lo,int hi) { return v<lo?lo:(v>hi?hi:v); }
static int random_between(int lo,int hi) {
    if(hi<=lo) return lo;
    return lo + rand() % (hi-lo+1);
}
static int variance(int value,int percent) {
    int spread;
    if(percent<=0 || value<=0) return value;
    spread=percent*value/10;
    if(spread<1) spread=1;
    return value+random_between(0,spread)-spread/2;
}
static void init_actor(BattleUnit *u,const OffBattleActor *a) {
    int level=a->initial_level>0?a->initial_level:1;
    int idx=clampi(level,1,99)-1;
    memset(u,0,sizeof(*u));
    u->id=a->id; u->max_hp=a->parameters[0][idx];
    u->max_sp=a->parameters[1][idx]; u->atk=a->parameters[2][idx];
    u->def=a->parameters[3][idx]; u->spi=a->parameters[4][idx];
    u->agi=a->parameters[5][idx];
    if(u->max_hp<1)u->max_hp=1;
    u->hp=u->max_hp; u->sp=u->max_sp; u->alive=1;
}
static void init_enemy(BattleUnit *u,const OffBattleEnemy *e) {
    memset(u,0,sizeof(*u)); u->id=e->id; u->enemy=1;
    u->max_hp=e->max_hp; u->max_sp=e->max_sp;
    u->atk=e->attack; u->def=e->defense; u->spi=e->spirit; u->agi=e->agility;
    if(u->max_hp<1)u->max_hp=1;
    u->hp=u->max_hp; u->sp=u->max_sp; u->alive=1;
}
static int basic_damage(const BattleUnit *src,const BattleUnit *dst,int critical) {
    int damage=src->atk/2-dst->def/4;
    if(damage<0)damage=0;
    if(critical)damage*=3;
    damage=variance(damage,4);
    if(dst->defending)damage/=2;
    return damage<0?0:damage;
}
static int skill_damage(const BattleUnit *src,const BattleUnit *dst,
                        const OffBattleSkill *skill,int target_is_ally) {
    int damage=skill->power;
    damage+=skill->physical_rate*src->atk/20;
    damage+=skill->magical_rate*src->spi/40;
    if(!target_is_ally) {
        damage-=skill->physical_rate*dst->def/40;
        damage-=skill->magical_rate*dst->spi/80;
    }
    if(damage<0)damage=0;
    return variance(damage,skill->variance);
}
static int unit_can_act(const OffBattleDatabase *db,const BattleUnit *u) {
    int i;
    for(i=0;i<db->state_count && i<32;i++) {
        if((u->states & (1u<<i)) && db->states[i].restriction==1)
            return 0;
    }
    return 1;
}
static void apply_skill_states(const OffBattleDatabase *db,BattleUnit *dst,
                               const OffBattleSkill *s) {
    int i,had_death=(dst->states & 1u)!=0;
    for(i=0;i<db->state_count && i<32;i++) if(s->state_effects & (1u<<i)) {
        uint32_t bit=1u<<i;
        const OffBattleState *state=off_battle_state(db,i+1);
        if(s->reverse_state_effect) {
            dst->states |= bit;
            dst->state_turns[i]=state?state->hold_turn:0;
        } else {
            dst->states &= ~bit;
            dst->state_turns[i]=0;
        }
    }
    if(dst->states & 1u) { dst->hp=0; dst->alive=0; }
    else if(had_death) { dst->hp=1; dst->alive=1; }
}
static void tick_unit_states(const OffBattleDatabase *db,BattleUnit *u) {
    int i;
    for(i=0;i<db->state_count && i<32;i++) if(u->states & (1u<<i)) {
        const OffBattleState *s=off_battle_state(db,i+1);
        if(i==1 && u->alive) {
            int poison=u->max_hp/10;
            if(poison<1)poison=1;
            u->hp=clampi(u->hp-poison,0,u->max_hp);
            if(!u->hp) { u->alive=0; u->states|=1u; }
        }
        if(u->state_turns[i]>0 && --u->state_turns[i]<=0) {
            if(s && s->auto_release_prob>0 &&
               random_between(1,100)<=s->auto_release_prob)
                u->states &= ~(1u<<i);
            else if(s && s->hold_turn>0)
                u->state_turns[i]=s->hold_turn;
        }
    }
}
static int apply_skill(const OffBattleDatabase *db,BattleUnit *src,BattleUnit *dst,const OffBattleSkill *s,int target_is_ally,int pay_cost) {
    int effect, changed=0;
    if(!s || (pay_cost && src->sp<s->sp_cost) || !dst ||
       (!dst->alive && !(s->state_effects&1u && !s->reverse_state_effect)))return 0;
    if(pay_cost)src->sp-=s->sp_cost;
    if(s->hit>0 && random_between(1,100)>s->hit) return 1;
    effect=skill_damage(src,dst,s,target_is_ally);
    if(s->affect_hp) {
        dst->hp=clampi(dst->hp+(target_is_ally?effect:-effect),0,dst->max_hp);
        changed=1;
    }
    if(s->affect_sp) { dst->sp=clampi(dst->sp+(target_is_ally?effect:-effect),0,dst->max_sp); changed=1; }
    if(s->affect_attack) { dst->atk=clampi(dst->atk+(target_is_ally?effect:-effect),1,9999); changed=1; }
    if(s->affect_defense) { dst->def=clampi(dst->def+(target_is_ally?effect:-effect),1,9999); changed=1; }
    if(s->affect_spirit) { dst->spi=clampi(dst->spi+(target_is_ally?effect:-effect),1,9999); changed=1; }
    if(s->affect_agility) { dst->agi=clampi(dst->agi+(target_is_ally?effect:-effect),1,9999); changed=1; }
    if(dst->hp==0) { dst->alive=0; dst->states|=1u; }
    else dst->alive=1;
    apply_skill_states(db,dst,s);
    if(dst->hp==0) { dst->alive=0; dst->states|=1u; }
    return changed || s->state_effects!=0;
}
static void draw_bar(int screen,int x,int y,int w,int h,int value,int max) {
    int fill=max>0?(w*clampi(value,0,max))/max:0;
    gfx_rect(screen,x,y,w,h,RGB(45,45,45));
    if(fill>0)gfx_rect(screen,x,y,fill,h,RGB(210,210,210));
    gfx_rect_outline(screen,x,y,w,h,1,RGB(125,125,125));
}
static void draw_battle(const OffBattleDatabase *db,const OffBattleTroop *troop,
                        BattleUnit *party,int party_n,BattleUnit *foes,int foe_n,
                        GfxImage **images,GfxImage *background,int selected,int mode,int skill_index) {
    int i,slotw=400/(foe_n?foe_n:1);
    gfx_clear(SCREEN_TOP,RGB(10,11,14));
    if(background) {
        int bw,bh,bx,by;
        if((long)background->w*240L>(long)background->h*400L) {
            bh=240; bw=(int)((long)background->w*240L/background->h);
            bx=(400-bw)/2; by=0;
        } else {
            bw=400; bh=(int)((long)background->h*400L/background->w);
            bx=0; by=(240-bh)/2;
        }
        gfx_image_scaled(SCREEN_TOP,background,bx,by,bw,bh);
    }
    gfx_print(SCREEN_TOP,8,6,FONT_SMALL,COLOR_GRAY,"OFF");
    for(i=0;i<foe_n;i++) {
        const OffBattleEnemy *e=off_battle_enemy(db,foes[i].id);
        int x=i*slotw, y=28;
        if(images[i] && foes[i].alive) {
            int w=images[i]->w,h=images[i]->h;
            if(w>slotw-8){h=h*(slotw-8)/w;w=slotw-8;}
            if(h>150){w=w*150/h;h=150;}
            if(w<1)w=1;
            if(h<1)h=1;
            gfx_image_scaled(SCREEN_TOP,images[i],x+(slotw-w)/2,y,w,h);
        }
        gfx_print(SCREEN_TOP,x+4,184,FONT_SMALL,COLOR_WHITE,"%s",e?e->name:"?");
        draw_bar(SCREEN_TOP,x+4,203,slotw-8,7,foes[i].hp,foes[i].max_hp);
        gfx_print(SCREEN_TOP,x+4,214,FONT_SMALL,COLOR_GRAY,"%d/%d",foes[i].hp,foes[i].max_hp);
        draw_bar(SCREEN_TOP,x+4,226,slotw-8,3,foes[i].gauge,10000);
        if(mode==2 && selected==i)
            gfx_rect_outline(SCREEN_TOP,x+2,24,slotw-4,208,2,RGB(255,255,255));
        if(!foes[i].alive)gfx_print(SCREEN_TOP,x+4,64,FONT_REGULAR,COLOR_GRAY,"PURIFIED");
    }
    gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
    gfx_round_rect(SCREEN_BOTTOM,5,5,310,230,5,RGB(26,28,34));
    gfx_rect_outline(SCREEN_BOTTOM,5,5,310,230,1,RGB(130,130,130));
    for(i=0;i<party_n;i++) {
        const OffBattleActor *a=off_battle_actor(db,party[i].id);
        int y=14+i*34;
        gfx_print(SCREEN_BOTTOM,14,y,FONT_SMALL,COLOR_WHITE,"%s",a?a->name:"");
        gfx_print(SCREEN_BOTTOM,175,y,FONT_SMALL,COLOR_WHITE,"HP %d/%d  SP %d",party[i].hp,party[i].max_hp,party[i].sp);
        draw_bar(SCREEN_BOTTOM,14,y+17,286,6,party[i].hp,party[i].max_hp);
        draw_bar(SCREEN_BOTTOM,14,y+25,286,3,party[i].gauge,10000);
    }
    if(mode==0) {
        const char *opts[4]={"ATTAQUER","COMPETENCES","DEFENDRE","FUIR"};
        gfx_print(SCREEN_BOTTOM,14,158,FONT_SMALL,COLOR_GRAY,
                  party[0].gauge>=10000?"CHOISIR UNE ACTION":"EN ATTENTE");
        for(i=0;i<4;i++)gfx_print(SCREEN_BOTTOM,18,176+i*14,FONT_SMALL,
            selected==i && party[0].gauge>=10000?COLOR_WHITE:COLOR_GRAY,
            "%s %s",selected==i?">":" ",opts[i]);
    } else if(mode==1) {
        const OffBattleActor *a=off_battle_actor(db,party[0].id);
        gfx_print(SCREEN_BOTTOM,14,158,FONT_SMALL,COLOR_WHITE,"COMPETENCES");
        if(a) {
            int first=skill_index>3?skill_index-3:0;
            for(i=0;i<4 && first+i<a->skill_count;i++) {
                int index=first+i;
                const OffBattleSkill *s=off_battle_skill(db,a->skills[index]);
                gfx_print(SCREEN_BOTTOM,18,176+i*14,FONT_SMALL,
                    skill_index==index?COLOR_WHITE:COLOR_GRAY,"%s %s",
                    skill_index==index?">":" ",s?s->name:"?");
            }
        }
    } else {
        gfx_print(SCREEN_BOTTOM,14,166,FONT_REGULAR,COLOR_WHITE,"CHOISIR UNE CIBLE");
        for(i=0;i<foe_n;i++)gfx_print(SCREEN_BOTTOM,18,186+i*12,FONT_SMALL,
            selected==i?COLOR_WHITE:COLOR_GRAY,"%s %s",selected==i?">":" ",
            off_battle_enemy(db,foes[i].id)?off_battle_enemy(db,foes[i].id)->name:"?");
    }
    (void)troop;
}
static void battle_decode_text(const char *src,char *dst,size_t cap) {
    size_t i=0,o=0;
    while(src[i] && o+2<cap) {
        unsigned char ch=(unsigned char)src[i++];
        if(ch=='\\' && src[i]) {
            char tag=src[i++];
            if(tag=='C' || tag=='N') {
                if(src[i]=='[') {
                    while(src[i] && src[i]!=']') i++;
                    if(src[i]==']') i++;
                }
                if(tag=='N') {
                    const char *name="Batter";
                    while(*name && o+1<cap) dst[o++]=*name++;
                }
                continue;
            }
        }
        if(ch<0x80) dst[o++]=(char)ch;
        else { dst[o++]=(char)(0xc0|(ch>>6)); dst[o++]=(char)(0x80|(ch&0x3f)); }
    }
    dst[o]=0;
}
static void show_troop_dialogue(const OffBattleTroop *troop,GfxImage *background) {
    int i;
    for(i=0;i<troop->dialogue_count;i++) {
        char speaker[128],message[320];
        battle_decode_text(troop->dialogue[i].speaker,speaker,sizeof(speaker));
        battle_decode_text(troop->dialogue[i].text,message,sizeof(message));
        gfx_clear(SCREEN_TOP,RGB(10,11,14));
        if(background) {
            int bw,bh,bx,by;
            if((long)background->w*240L>(long)background->h*400L) {
                bh=240; bw=(int)((long)background->w*240L/background->h);
                bx=(400-bw)/2; by=0;
            } else {
                bw=400; bh=(int)((long)background->h*400L/background->w);
                bx=0; by=(240-bh)/2;
            }
            gfx_image_scaled(SCREEN_TOP,background,bx,by,bw,bh);
        }
        gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
        gfx_round_rect(SCREEN_BOTTOM,6,6,308,228,6,RGB(27,30,36));
        gfx_rect_outline(SCREEN_BOTTOM,6,6,308,228,2,RGB(185,185,185));
        if(speaker[0])
            gfx_print(SCREEN_BOTTOM,16,18,FONT_SMALL,COLOR_GRAY,"%s",speaker);
        gfx_print(SCREEN_BOTTOM,16,58,FONT_REGULAR,COLOR_WHITE,"%s",message);
        gfx_print(SCREEN_BOTTOM,16,208,FONT_SMALL,COLOR_GRAY,"A: CONTINUER");
        while(app_loop()) if(hid_keys_down()&(KEY_A|KEY_B)) break;
    }
}

int off_battle_run_test(const char *game_dir,int troop_id) {
    BattleUnit party[1],foes[OFF_BATTLE_MAX_MEMBERS];
    GfxImage *images[OFF_BATTLE_MAX_MEMBERS]={0};
    GfxImage *background=0;
    const OffBattleTroop *troop;
    const OffBattleActor *actor;
    int party_n=1,foe_n=0,i,selected=0,mode=0,skill_index=0,done=0;
    char path[800];
    if(!off_battle_db_valid || !off_battle_actor(&off_battle_db,1))return 0;
    actor=off_battle_actor(&off_battle_db,1);
    troop=off_battle_troop(&off_battle_db,troop_id);
    if(!troop)return 0;
    init_actor(&party[0],actor);
    play_battle_sound(game_dir,off_battle_db.battle_se,0);
    if(off_battle_db.test_background[0]) {
        snprintf(path,sizeof(path),"%s/Backdrop/%s.png",game_dir,off_battle_db.test_background);
        background=gfx_image_load(path);
    }
    for(i=0;i<troop->member_count;i++) {
        const OffBattleEnemy *e=off_battle_enemy(&off_battle_db,troop->members[i].enemy_id);
        if(!e || troop->members[i].hidden || foe_n>=OFF_BATTLE_MAX_MEMBERS)continue;
        init_enemy(&foes[foe_n],e);
        snprintf(path,sizeof(path),"%s/Monster/%s.png",game_dir,e->graphic);
        images[foe_n]=gfx_image_load(path);
        foe_n++;
    }
    if(!foe_n) {
        for(i=0;i<OFF_BATTLE_MAX_MEMBERS;i++)
            if(images[i]) gfx_image_free(images[i]);
        if(background) gfx_image_free(background);
        return 0;
    }
    show_troop_dialogue(troop,background);
    while(app_loop() && !done) {
        uint32_t k=hid_keys_down();
        if(party[0].alive && party[0].gauge<10000)
            party[0].gauge=clampi(party[0].gauge+party[0].agi*2,0,10000);
        for(i=0;i<foe_n;i++) if(foes[i].alive && foes[i].gauge<10000)
            foes[i].gauge=clampi(foes[i].gauge+foes[i].agi*2,0,10000);
        if(mode==0) {
            if(k&KEY_UP)selected=(selected+3)%4;
            if(k&KEY_DOWN)selected=(selected+1)%4;
            if((k&KEY_A) && party[0].gauge>=10000) {
                if(selected==0)mode=2;
                else if(selected==1){mode=1;skill_index=0;}
                else if(selected==2){party[0].defending=1;party[0].gauge=0;mode=0;selected=0;}
                else {done=1;break;}
            }
        } else if(mode==1) {
            if(k&KEY_B)mode=0;
            if(k&KEY_UP){if(skill_index>0)skill_index--;}
            if(k&KEY_DOWN){if(skill_index+1<actor->skill_count)skill_index++;}
            if(k&KEY_A && actor->skill_count) {
                const OffBattleSkill *s=off_battle_skill(&off_battle_db,actor->skills[skill_index]);
                if(s && party[0].sp>=s->sp_cost) {
                    if(s->scope<=1) {
                        if(s->scope==1) {
                            {
                                int pay=1;
                                for(selected=0;selected<foe_n;selected++)
                                    if(foes[selected].alive) {
                                        apply_skill(&off_battle_db,&party[0],&foes[selected],s,0,pay);
                                        if(s->affect_hp)play_battle_sound(game_dir,off_battle_db.enemy_damaged_se,2);
                                        if(!foes[selected].alive)play_battle_sound(game_dir,off_battle_db.enemy_death_se,4);
                                        pay=0;
                                    }
                            }
                        } else {
                            selected=0;while(selected<foe_n&&!foes[selected].alive)selected++;
                            if(selected<foe_n) {
                                apply_skill(&off_battle_db,&party[0],&foes[selected],s,0,1);
                                if(s->affect_hp)play_battle_sound(game_dir,off_battle_db.enemy_damaged_se,2);
                                if(!foes[selected].alive)play_battle_sound(game_dir,off_battle_db.enemy_death_se,4);
                            }
                        }
                    } else {
                        apply_skill(&off_battle_db,&party[0],&party[0],s,1,1);
                    }
                    party[0].gauge=0;tick_unit_states(&off_battle_db,&party[0]);mode=0;selected=0;
                }
            }
        } else if(mode==2) {
            if(k&KEY_B)mode=0;
            if(k&KEY_LEFT)selected=selected>0?selected-1:0;
            if(k&KEY_RIGHT)selected=selected+1<foe_n?selected+1:foe_n-1;
            if(k&KEY_A) {
                if(foes[selected].alive) {
                    int crit=actor->critical_hit && actor->critical_hit_chance>0 &&
                        random_between(1,100)<=actor->critical_hit_chance;
                    int dmg=basic_damage(&party[0],&foes[selected],crit);
                    foes[selected].hp=clampi(foes[selected].hp-dmg,0,foes[selected].max_hp);
                    play_battle_sound(game_dir,off_battle_db.enemy_damaged_se,2);
                    if(!foes[selected].hp) {
                        foes[selected].alive=0; foes[selected].states|=1u;
                        play_battle_sound(game_dir,off_battle_db.enemy_death_se,4);
                    }
                    party[0].gauge=0;tick_unit_states(&off_battle_db,&party[0]);mode=0;selected=0;
                }
            }
        }
        for(i=0;i<foe_n && party[0].alive;i++) if(foes[i].alive && foes[i].gauge>=10000) {
            int crit=0,dmg,used_skill=0,j;
            if(!unit_can_act(&off_battle_db,&foes[i])) {
                foes[i].gauge=0;
                tick_unit_states(&off_battle_db,&foes[i]);
                continue;
            }
            const OffBattleEnemy *e=off_battle_enemy(&off_battle_db,foes[i].id);
            if(e && e->critical_hit && e->critical_hit_chance>0)
                crit=random_between(1,100)<=e->critical_hit_chance;
            if(e) {
                int chosen=-1,total=0;
                for(j=0;j<e->action_count;j++) {
                    const OffBattleEnemyAction *a=&e->actions[j];
                    if(a->condition_type==0 && a->rating>0) {
                        total+=a->rating;
                        if(random_between(1,total)<=a->rating)chosen=j;
                    }
                }
                if(chosen>=0 && e->actions[chosen].skill_id>0) {
                    const OffBattleSkill *s=off_battle_skill(&off_battle_db,e->actions[chosen].skill_id);
                    if(s && foes[i].sp>=s->sp_cost)
                        if(s->scope<=1)
                        used_skill=apply_skill(&off_battle_db,&foes[i],&party[0],s,0,1);
                    else
                        used_skill=apply_skill(&off_battle_db,&foes[i],&foes[i],s,1,1);
                }
            }
            if(!used_skill && (!e || random_between(1,100) <= (e->miss?70:90))) {
                play_battle_sound(game_dir,off_battle_db.enemy_attack_se,1);
                dmg=basic_damage(&foes[i],&party[0],crit);
                party[0].hp=clampi(party[0].hp-dmg,0,party[0].max_hp);
                play_battle_sound(game_dir,off_battle_db.actor_damaged_se,3);
                if(!party[0].hp) { party[0].alive=0; party[0].states|=1u; }
            } else if(used_skill) {
                play_battle_sound(game_dir,off_battle_db.actor_damaged_se,3);
            }
            foes[i].gauge=0;
            tick_unit_states(&off_battle_db,&foes[i]);
            party[0].defending=0;
        }
        {
            int alive=0;for(i=0;i<foe_n;i++)alive+=foes[i].alive;
            if(!alive || !party[0].alive)done=1;
        }
        draw_battle(&off_battle_db,troop,party,party_n,foes,foe_n,images,background,selected,mode,skill_index);
    }
    gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
    gfx_print(SCREEN_BOTTOM,14,90,FONT_TITLE,COLOR_WHITE,
              party[0].alive?"VICTOIRE":"DEFAITE");
    gfx_print(SCREEN_BOTTOM,14,208,FONT_SMALL,COLOR_GRAY,"A: RETOUR");
    while(app_loop())if(hid_keys_down()&(KEY_A|KEY_B))break;
    for(i=0;i<foe_n;i++)if(images[i])gfx_image_free(images[i]);
    if(background)gfx_image_free(background);
    return party[0].alive;
}

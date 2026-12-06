/* OFF AuroraOS runtime - first native LCF map engine layer.
 * Reads RPG Maker 2000/2003 LCF chunks directly and renders the real map
 * layers on AuroraOS. This is deliberately freestanding C for Old 3DS.
 */
#include <aurora_app.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "off_battle.h"

#define MAP_LIMIT 512
#define TILE_SIZE 16

typedef struct { int x,y,command_start,command_count; char name[40]; } OffEvent;
typedef struct { int code, indent, param_count, params[16]; char text[192]; } OffCommand;
typedef struct {
    int width, height, chipset, scroll;
    int16_t *lower, *upper;
    size_t cells, upper_cells;
    OffEvent events[128];
    int event_count;
    OffCommand *commands;
    int command_count, command_capacity;
} OffMap;

static int read_var(const unsigned char *p, size_t n, size_t *at, uint32_t *out) {
    uint32_t v = 0; int count = 0; unsigned char b;
    do {
        if (*at >= n || count++ >= 5) return 0;
        b = p[(*at)++];
        v = (v << 7) | (uint32_t)(b & 0x7f);
    } while (b & 0x80);
    *out = v; return 1;
}
static uint16_t le16(const unsigned char *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static void map_free(OffMap *m) {
    free(m->lower); free(m->upper); free(m->commands); memset(m, 0, sizeof(*m));
}
static void parse_event_commands(const unsigned char *b, size_t start, size_t end, OffMap *m) {
    size_t q=start;
    while(q+4<=end && !(b[q]==0 && b[q+1]==0 && b[q+2]==0 && b[q+3]==0)) {
        uint32_t code,indent,sl,pc,v; OffCommand *c;
        if (m->command_count >= 4096) return;
        if (m->command_count >= m->command_capacity) {
            int next = m->command_capacity ? m->command_capacity * 2 : 32;
            OffCommand *grown;
            if (next > 4096) next = 4096;
            grown = (OffCommand *)realloc(m->commands, (size_t)next * sizeof(*grown));
            if (!grown) return;
            m->commands = grown; m->command_capacity = next;
        }
        c = &m->commands[m->command_count];
        if(!read_var(b,end,&q,&code) || !read_var(b,end,&q,&indent) || !read_var(b,end,&q,&sl) || sl>end-q) break;
        c->code=(int)code; c->indent=(int)indent;
        {
            size_t take=sl<sizeof(c->text)-1?sl:sizeof(c->text)-1;
            memcpy(c->text,b+q,take); c->text[take]=0;
        }
        q+=sl;
        if(!read_var(b,end,&q,&pc) || pc>1024) break;
        c->param_count=(int)(pc<16?pc:16);
        for(v=0;v<pc;v++) {
            uint32_t value;
            if(!read_var(b,end,&q,&value)) return;
            if(v<16)c->params[v]=(int)value;
        }
        m->command_count++;
    }
}
static void parse_event_pages(const unsigned char *b, size_t start, size_t end, OffMap *m) {
    size_t q=start; uint32_t count,n; int parsed_page=0;
    if(!read_var(b,end,&q,&count) || count>128) return;
    for(n=0;n<count;n++) {
        uint32_t record;
        if(!read_var(b,end,&q,&record)) return;
        while(q<end) {
            uint32_t id,len; size_t field_end;
            if(!read_var(b,end,&q,&id)) return;
            if(id==0) break;
            if(!read_var(b,end,&q,&len) || len>end-q) return;
            field_end=q+len;
            if(id==0x34 && !parsed_page) {
                parse_event_commands(b,q,field_end,m);
                parsed_page=1;
            }
            q=field_end;
        }
        }
    }

static int load_map(const char *path, OffMap *m) {
    FILE *f = fopen(path, "rb"); long sz; unsigned char *buf; size_t at = 0;
    if (!f) return 0;
    fseek(f, 0, SEEK_END); sz = ftell(f); rewind(f);
    if (sz < 12 || sz > 8 * 1024 * 1024) { fclose(f); return 0; }
    buf = (unsigned char *)malloc((size_t)sz);
    if (!buf) { fclose(f); return 0; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); free(buf); return 0; }
    fclose(f);
    if (buf[0] != 10 || memcmp(buf + 1, "LcfMapUnit", 10) != 0) { free(buf); return 0; }
    at = 11;
    m->width = 20; m->height = 15;
    while (at < (size_t)sz) {
        uint32_t id, len; size_t end, i;
        if (!read_var(buf, (size_t)sz, &at, &id) ||
            !read_var(buf, (size_t)sz, &at, &len) || len > (size_t)sz - at) break;
        end = at + len;
        if (id == 1 && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->chipset=(int)v; }
        else if (id == 2 && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->width=(int)v; }
        else if (id == 3 && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->height=(int)v; }
        else if (id == 0x0b && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->scroll=(int)v; }
        else if (id == 0x51 && len) {
            uint32_t count=0, n; size_t q=at;
            if(read_var(buf,end,&q,&count)) {
                for(n=0;n<count && n<512 && q<end;n++) {
                    uint32_t record; int ex=0,ey=0; char ename[40]=""; int command_start=m->command_count; int command_start=m->command_count;
                    if(!read_var(buf,end,&q,&record)) break;
                    while(q<end) {
                        uint32_t fid,flen; size_t fend;
                        if(!read_var(buf,end,&q,&fid)) break;
                        if(fid==0) break;
                        if(!read_var(buf,end,&q,&flen)||flen>end-q){q=end;break;}
                        fend=q+flen;
                        if(fid==1 && flen) {
                            size_t take=flen<sizeof(ename)-1?flen:sizeof(ename)-1;
                            memcpy(ename,buf+q,take); ename[take]=0;
                        } else if(fid==5 && flen) {
                            parse_event_pages(buf,q,fend,m);
                        } else if(fid==2 && flen) { size_t z=q; uint32_t v; if(read_var(buf,fend,&z,&v)) ex=(int)v; }
                        else if(fid==3 && flen) { size_t z=q; uint32_t v; if(read_var(buf,fend,&z,&v)) ey=(int)v; }
                        q=fend;
                    }
                    if(ex>=0 && ey>=0 && m->event_count<128) {
                        OffEvent *ev=&m->events[m->event_count++];
                        ev->x=ex; ev->y=ey; ev->command_start=command_start; ev->command_count=m->command_count-command_start; snprintf(ev->name,sizeof(ev->name),"%s",ename);
                    }
                }
            }
        }
        else if ((id == 0x47 || id == 0x48) && len >= 2) {
            size_t count = len / 2;
            int16_t *a = (int16_t *)malloc(count * sizeof(int16_t));
            if (a) {
                for (i=0;i<count;i++) a[i]=(int16_t)le16(buf+at+i*2);
                if (id == 0x47) { free(m->lower); m->lower=a; m->cells=count; }
                else { free(m->upper); m->upper=a; m->upper_cells=count; }
            }
        }
        at = end;
    }
    free(buf);
    if (m->width <= 0 || m->height <= 0 || m->width > 500 || m->height > 500) return 0;
    if (!m->lower || m->cells < (size_t)m->width * (size_t)m->height) return 0;
    return 1;
}
static int load_start_position(const char *game_dir, int *map_id, int *px, int *py) {
    char path[640]; FILE *f; long size; unsigned char *b; size_t at=0;
    snprintf(path,sizeof(path),"%s/RPG_RT.lmt",game_dir);
    f=fopen(path,"rb"); if(!f)return 0;
    fseek(f,0,SEEK_END); size=ftell(f); rewind(f);
    if(size<16 || size>8*1024*1024){fclose(f);return 0;}
    b=(unsigned char*)malloc((size_t)size); if(!b){fclose(f);return 0;}
    if(fread(b,1,(size_t)size,f)!=(size_t)size){fclose(f);free(b);return 0;} fclose(f);
    if(b[0]!=10 || memcmp(b+1,"LcfMapTree",10)!=0){free(b);return 0;}
    at=11;
    {
        uint32_t count,n,skip,active;
        if(!read_var(b,(size_t)size,&at,&count) || count>2048){free(b);return 0;}
        for(n=0;n<count;n++){
            uint32_t rec;
            if(!read_var(b,(size_t)size,&at,&rec)){free(b);return 0;}
            while(at<(size_t)size){
                uint32_t id,len;
                if(!read_var(b,(size_t)size,&at,&id)){free(b);return 0;}
                if(id==0)break;
                if(!read_var(b,(size_t)size,&at,&len)||len>(size_t)size-at){free(b);return 0;}
                at+=len;
            }
        }
        if(!read_var(b,(size_t)size,&at,&skip) || skip>4096){free(b);return 0;}
        for(n=0;n<skip;n++){uint32_t v;if(!read_var(b,(size_t)size,&at,&v)){free(b);return 0;}}
        if(!read_var(b,(size_t)size,&at,&active)){free(b);return 0;}
    }
    while(at<(size_t)size){
        uint32_t id,len,v=0; size_t q;
        if(!read_var(b,(size_t)size,&at,&id))break;
        if(id==0)break;
        if(!read_var(b,(size_t)size,&at,&len)||len>(size_t)size-at)break;
        q=at;
        if(len)read_var(b,at+len,&q,&v);
        if(id==1)*map_id=(int)v;
        else if(id==2)*px=(int)v;
        else if(id==3)*py=(int)v;
        at+=len;
    }
    free(b);
    return *map_id>0;
}


typedef struct {
    int id, parent, mode;
    char name[128];
} OffMapBgm;

static int current_bgm_handle = -1;
static char current_bgm_name[128];

static void stop_bgm(void) {
    if (app_from_home() && snd_available()) {
        snd_stop_music();
        snd_unload_all();
        off_battle_sound_reset();
    }
    current_bgm_handle = -1;
    current_bgm_name[0] = 0;
}

static void play_bgm(const char *game_dir, const char *name, int volume) {
    char path[900];
    int handle;
    if (!name || !name[0]) return;
    if (!strcmp(name, "(OFF)") || !strcmp(name, "OFF")) {
        stop_bgm();
        return;
    }
    if (!app_from_home() || !snd_available()) return;
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    if (current_bgm_handle >= 0 && !strcmp(current_bgm_name, name)) {
        snd_music_volume(current_bgm_handle, volume);
        return;
    }
    snprintf(path, sizeof(path), "%s/Music/%s.wav", game_dir, name);
    snd_stop_music();
    snd_unload_all();
    off_battle_sound_reset();
    handle = snd_load(path);
    current_bgm_handle = handle;
    current_bgm_name[0] = 0;
    if (handle >= 0) {
        snprintf(current_bgm_name, sizeof(current_bgm_name), "%s", name);
        snd_music_volume(handle, volume);
    }
}

static int find_map_bgm(const char *game_dir, int wanted, char *name,
                        size_t capacity, int *mode_out) {
    char path[640];
    FILE *f;
    long size;
    unsigned char *b;
    size_t at = 11;
    uint32_t count, n;
    OffMapBgm *maps;
    int found = 0;

    if (mode_out) *mode_out = 0;
    if (!name || !capacity || wanted < 0) return 0;
    name[0] = 0;
    snprintf(path, sizeof(path), "%s/RPG_RT.lmt", game_dir);
    f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);
    if (size < 16 || size > 8 * 1024 * 1024) { fclose(f); return 0; }
    b = (unsigned char *)malloc((size_t)size);
    if (!b) { fclose(f); return 0; }
    if (fread(b, 1, (size_t)size, f) != (size_t)size) {
        fclose(f); free(b); return 0;
    }
    fclose(f);
    if (b[0] != 10 || memcmp(b + 1, "LcfMapTree", 10) != 0 ||
        !read_var(b, (size_t)size, &at, &count) || count > 2048) {
        free(b); return 0;
    }
    maps = (OffMapBgm *)calloc(count ? count : 1, sizeof(*maps));
    if (!maps) { free(b); return 0; }

    for (n = 0; n < count; n++) {
        uint32_t record;
        OffMapBgm *meta = &maps[n];
        if (!read_var(b, (size_t)size, &at, &record)) break;
        meta->id = (int)record;
        while (at < (size_t)size) {
            uint32_t id, len, value = 0;
            size_t end, q;
            if (!read_var(b, (size_t)size, &at, &id)) { at = (size_t)size; break; }
            if (id == 0) break;
            if (!read_var(b, (size_t)size, &at, &len) || len > (size_t)size - at) {
                at = (size_t)size; break;
            }
            end = at + len;
            q = at;
            if (id == 2 && len && read_var(b, end, &q, &value))
                meta->parent = (int)value;
            else if (id == 11 && len && read_var(b, end, &q, &value))
                meta->mode = (int)value;
            else if (id == 12 && len) {
                while (q < end) {
                    uint32_t sub, sublen;
                    if (!read_var(b, end, &q, &sub)) break;
                    if (sub == 0) break;
                    if (!read_var(b, end, &q, &sublen) || sublen > end - q) break;
                    if (sub == 1) {
                        size_t take = sublen < sizeof(meta->name) - 1
                                          ? sublen : sizeof(meta->name) - 1;
                        memcpy(meta->name, b + q, take);
                        meta->name[take] = 0;
                    }
                    q += sublen;
                }
            }
            at = end;
        }
    }

    {
        int current = wanted;
        for (int depth = 0; depth < 16; depth++) {
            OffMapBgm *meta = 0;
            for (n = 0; n < count; n++)
                if (maps[n].id == current) { meta = &maps[n]; break; }
            if (!meta) break;
            if (mode_out) *mode_out = meta->mode;
            if (meta->mode == 1) break; /* Leave music to event commands. */
            if (meta->mode == 2) {
                if (meta->name[0] && strlen(meta->name) < capacity) {
                    strcpy(name, meta->name);
                    found = 1;
                }
                break;
            }
            if (meta->mode != 0 || meta->parent == current || current == 0) break;
            current = meta->parent;
        }
    }
    free(maps);
    free(b);
    return found;
}

static void play_map_bgm(const char *game_dir, int map_id) {
    char name[128];
    int mode = 0;
    if (find_map_bgm(game_dir, map_id, name, sizeof(name), &mode))
        play_bgm(game_dir, name, 100);
    /* Mode 1 deliberately leaves the current event-controlled music alone. */
}

static int find_chipset_name(const char *game_dir, int wanted, char *out, size_t cap) {
    char path[640]; FILE *f; long size; unsigned char *b; size_t at=0;
    snprintf(path,sizeof(path),"%s/RPG_RT.ldb",game_dir);
    f=fopen(path,"rb"); if(!f)return 0;
    fseek(f,0,SEEK_END); size=ftell(f); rewind(f);
    if(size<12 || size>16*1024*1024){fclose(f);return 0;}
    b=(unsigned char*)malloc((size_t)size); if(!b){fclose(f);return 0;}
    if(fread(b,1,(size_t)size,f)!=(size_t)size){fclose(f);free(b);return 0;} fclose(f);
    if(b[0] != 11 || memcmp(b+1,"LcfDataBase",11)!=0){free(b);return 0;}
    at=12;
    while(at<(size_t)size){
        uint32_t id,len; size_t end;
        if(!read_var(b,(size_t)size,&at,&id)||id==0)break;
        if(!read_var(b,(size_t)size,&at,&len)||len>(size_t)size-at)break;
        end=at+len;
        if(id==0x14){
            uint32_t count; size_t q=at;
            if(read_var(b,end,&q,&count) && count<2048){
                uint32_t n;
                for(n=0;n<count && q<end;n++){
                    uint32_t rec; char name[256]="";
                    if(!read_var(b,end,&q,&rec))break;
                    while(q<end){
                        uint32_t fid,flen; size_t fend;
                        if(!read_var(b,end,&q,&fid))break;
                        if(fid==0)break;
                        if(!read_var(b,end,&q,&flen)||flen>end-q){q=end;break;}
                        fend=q+flen;
                        if(fid==2 && flen){
                            size_t take=flen<sizeof(name)-1?flen:sizeof(name)-1;
                            memcpy(name,b+q,take); name[take]=0;
                        }
                        q=fend;
                    }
                    if((int)rec==wanted && name[0]){
                        snprintf(out,cap,"%s",name); free(b); return 1;
                    }
                }
            }
        }
        at=end;
    }
    free(b); return 0;
}
/* D-autotile quadrant layout adapted from EasyRPG Player tilemap_layer.cpp
 * (GPL-3.0-or-later); used to decode RPG Maker 2000/2003 chipset tiles.
 */
static const uint8_t d_sub[50][2][2][2] = {
    {{{1,2},{1,2}},{{1,2},{1,2}}}, {{{2,0},{1,2}},{{1,2},{1,2}}},
    {{{1,2},{2,0}},{{1,2},{1,2}}}, {{{2,0},{2,0}},{{1,2},{1,2}}},
    {{{1,2},{1,2}},{{1,2},{2,0}}}, {{{2,0},{1,2}},{{1,2},{2,0}}},
    {{{1,2},{2,0}},{{1,2},{2,0}}}, {{{2,0},{2,0}},{{1,2},{2,0}}},
    {{{1,2},{1,2}},{{2,0},{1,2}}}, {{{2,0},{1,2}},{{2,0},{1,2}}},
    {{{1,2},{2,0}},{{2,0},{1,2}}}, {{{2,0},{2,0}},{{2,0},{1,2}}},
    {{{1,2},{1,2}},{{2,0},{2,0}}}, {{{2,0},{1,2}},{{2,0},{2,0}}},
    {{{1,2},{2,0}},{{2,0},{2,0}}}, {{{2,0},{2,0}},{{2,0},{2,0}}},
    {{{0,2},{0,2}},{{0,2},{0,2}}}, {{{0,2},{2,0}},{{0,2},{0,2}}},
    {{{0,2},{0,2}},{{0,2},{2,0}}}, {{{0,2},{2,0}},{{0,2},{2,0}}},
    {{{1,1},{1,1}},{{1,1},{1,1}}}, {{{1,1},{1,1}},{{1,1},{2,0}}},
    {{{1,1},{1,1}},{{2,0},{1,1}}}, {{{1,1},{1,1}},{{2,0},{2,0}}},
    {{{2,2},{2,2}},{{2,2},{2,2}}}, {{{2,2},{2,2}},{{2,0},{2,2}}},
    {{{2,0},{2,2}},{{2,2},{2,2}}}, {{{2,0},{2,2}},{{2,0},{2,2}}},
    {{{1,3},{1,3}},{{1,3},{1,3}}}, {{{2,0},{1,3}},{{1,3},{1,3}}},
    {{{1,3},{2,0}},{{1,3},{1,3}}}, {{{2,0},{2,0}},{{1,3},{1,3}}},
    {{{0,2},{2,2}},{{0,2},{2,2}}}, {{{1,1},{1,1}},{{1,3},{1,3}}},
    {{{0,1},{0,1}},{{0,1},{0,1}}}, {{{0,1},{0,1}},{{0,1},{2,0}}},
    {{{2,1},{2,1}},{{2,1},{2,1}}}, {{{2,1},{2,1}},{{2,0},{2,1}}},
    {{{2,3},{2,3}},{{2,3},{2,3}}}, {{{2,0},{2,3}},{{2,3},{2,3}}},
    {{{0,3},{0,3}},{{0,3},{0,3}}}, {{{0,3},{2,0}},{{0,3},{0,3}}},
    {{{0,1},{2,1}},{{0,1},{2,1}}}, {{{0,1},{0,1}},{{0,3},{0,3}}},
    {{{0,3},{2,3}},{{0,3},{2,3}}}, {{{2,1},{2,1}},{{2,3},{2,3}}},
    {{{0,1},{2,1}},{{0,3},{2,3}}}, {{{1,2},{1,2}},{{1,2},{1,2}}},
    {{{1,2},{1,2}},{{1,2},{1,2}}}, {{{0,0},{0,0}},{{0,0},{0,0}}}
};
static void draw_chip_tile(const GfxImage *img, int tile, int x, int y) {
    int cols;
    if(!img || tile<0 || tile>=10000 || img->w<16 || img->h<16) return;
    cols=img->w/16; if(cols<=0) return;
    if(tile>=4000 && tile<4600) {
        int id=tile-4000, block=id/50, sub=id%50, bx,by,i,j;
        if(block>=12) return;
        if(block<4) { bx=(block%2)*3; by=8+(block/2)*4; }
        else { bx=6+(block%2)*3; by=((block-4)/2)*4; }
        for(j=0;j<2;j++) for(i=0;i<2;i++) {
            int sx=(bx+d_sub[sub][j][i][0])*16+i*8;
            int sy=(by+d_sub[sub][j][i][1])*16+j*8;
            if(sx+8<=img->w && sy+8<=img->h)
                gfx_image_part(SCREEN_TOP,img,sx,sy,8,8,x+i*8,y+j*8);
        }
        return;
    }
    if(tile>=3000 && tile<4000) {
        int sx=(3+(tile-3000)/50)*16, sy=4*16;
        if(sx+16<=img->w && sy+16<=img->h)
            gfx_image_part(SCREEN_TOP,img,sx,sy,16,16,x,y);
        return;
    }
    if(tile>=5000 && tile<5144) {
        int id=tile-5000, col, row;
        if(id<96) { col=12+id%6; row=id/6; }
        else { col=18+(id-96)%6; row=(id-96)/6; }
        if((col+1)*16<=img->w && (row+1)*16<=img->h)
            gfx_image_part(SCREEN_TOP,img,col*16,row*16,16,16,x,y);
        return;
    }
    if(tile>=cols*(img->h/16)) return;
    gfx_image_part(SCREEN_TOP,img,(tile%cols)*16,(tile/cols)*16,16,16,x,y);
}

static uint32_t tile_color(int v, int upper) {
    static const uint32_t pal[] = {
        0x15191D,0x303C42,0x53635C,0x8C8875,0xB2A58B,0x5D6B70,
        0x8B6E59,0x4B5551,0x6D7770,0xA0A39A,0xC1B8A4,0x3B4749
    };
    unsigned n = (unsigned)(v < 0 ? -v : v);
    uint32_t c = pal[(n + (unsigned)(v >> 5)) % (sizeof(pal)/sizeof(pal[0]))];
    if (upper && v == 0) return 0;
    if (upper) c = RGB(((c>>16)&255)*3/4,((c>>8)&255)*3/4,(c&255)*3/4);
    return c;
}
static void draw_map(const OffMap *m, const GfxImage *chip, int camx, int camy, int player_x, int player_y) {
    int x,y, xoff = m->width < 25 ? (25-m->width)*8 : 0;
    gfx_clear(SCREEN_TOP, RGB(8,10,12));
    for (y=0;y<15;y++) for (x=0;x<25;x++) {
        int mx=camx+x, my=camy+y;
        if (mx<0 || my<0 || mx>=m->width || my>=m->height) continue;
        size_t k=(size_t)my*m->width+mx;
        int a=m->lower[k];
        if(chip) draw_chip_tile(chip,a,xoff+x*TILE_SIZE,y*TILE_SIZE);
        else gfx_rect(SCREEN_TOP,xoff+x*TILE_SIZE,y*TILE_SIZE,TILE_SIZE,TILE_SIZE,tile_color(a,0));
        {
            int ei;
            for(ei=0;ei<m->event_count;ei++) if(m->events[ei].x==mx && m->events[ei].y==my)
                gfx_rect(SCREEN_TOP,xoff+x*TILE_SIZE+5,y*TILE_SIZE+5,6,6,RGB(240,210,100));
        }
        if (m->upper && k<m->upper_cells) {
            int b=m->upper[k];
            if(b) {
                if(chip) draw_chip_tile(chip,b,xoff+x*TILE_SIZE,y*TILE_SIZE);
                else gfx_rect(SCREEN_TOP,xoff+x*TILE_SIZE,y*TILE_SIZE,TILE_SIZE,TILE_SIZE,tile_color(b,1));
            }
        }
    }
    if(player_x>=camx && player_x<camx+25 && player_y>=camy && player_y<camy+15) {
        int px=xoff+(player_x-camx)*TILE_SIZE+8, py=(player_y-camy)*TILE_SIZE+8;
        gfx_circle(SCREEN_TOP,px,py,5,RGB(245,245,240));
        gfx_circle(SCREEN_TOP,px,py,2,RGB(35,35,35));
    }
    gfx_rect(SCREEN_BOTTOM,0,0,320,240,RGB(17,19,23));
    gfx_print(SCREEN_BOTTOM,10,10,FONT_TITLE,COLOR_WHITE,"OFF");
    gfx_print(SCREEN_BOTTOM,10,43,FONT_REGULAR,COLOR_WHITE,"Zone %d",m->chipset);
    gfx_print(SCREEN_BOTTOM,10,67,FONT_SMALL,COLOR_GRAY,"%d x %d tiles | %d events",m->width,m->height,m->event_count);
    gfx_print(SCREEN_BOTTOM,10,104,FONT_SMALL,COLOR_WHITE,"D-Pad: move   A: interact");
    gfx_print(SCREEN_BOTTOM,10,126,FONT_SMALL,COLOR_WHITE,"B: return");
    gfx_print(SCREEN_BOTTOM,10,202,FONT_SMALL,COLOR_GRAY," ");
}
static void latin1_text(const char *src, char *dst, size_t cap) {
    size_t i=0,o=0;
    while(src[i] && o+2<cap) {
        unsigned char c=(unsigned char)src[i++];
        if(c=='\\' && src[i]) {
            char tag=src[i++];
            if(tag=='C' || tag=='N') {
                if(src[i]=='[') { while(src[i] && src[i]!=']') i++; if(src[i]==']') i++; }
                if(tag=='N') {
                    const char *name="Batter";
                    while(*name && o+1<cap) dst[o++]=*name++;
                }
                continue;
            }
        }
        if(c<0x80) dst[o++]=(char)c;
        else { dst[o++]=(char)(0xC0|(c>>6)); dst[o++]=(char)(0x80|(c&0x3F)); }
    }
    dst[o]=0;
}
static void wait_for_a(void) {
    while(app_loop()) if(hid_keys_down()&(KEY_A|KEY_B)) break;
}
static void show_game_message(const char *raw) {
    char text[512]; latin1_text(raw,text,sizeof(text));
    gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
    gfx_round_rect(SCREEN_BOTTOM,6,6,308,228,6,RGB(27,30,36));
    gfx_rect_outline(SCREEN_BOTTOM,6,6,308,228,2,RGB(190,190,190));
    gfx_print(SCREEN_BOTTOM,16,20,FONT_REGULAR,COLOR_WHITE,"%s",text);
    gfx_print(SCREEN_BOTTOM,16,208,FONT_SMALL,COLOR_GRAY,"A: continue");
    wait_for_a();
}
static int run_opening_sequence(const char *game_dir, const OffMap *m, int *map_id, int *player_x, int *player_y) {
    int i=0, transferred=0;
    char message[640]="";
    for(i=0;i<m->command_count;i++) {
        const OffCommand *c=&m->commands[i];
        if(c->code==10110 || c->code==20110) {
            size_t n=strlen(message), add=strlen(c->text);
            if(n && n+1<sizeof(message)) message[n++]='\n';
            if(n+add<sizeof(message)) memcpy(message+n,c->text,add+1);
            if(i+1>=m->command_count || m->commands[i+1].code!=20110) {
                show_game_message(message); message[0]=0;
            }
        } else if(c->code==11510) {
            int volume = c->param_count > 1 ? c->params[1] : 100;
            play_bgm(game_dir, c->text, volume);
        } else if(c->code==11520) {
            stop_bgm();
        } else if(c->code==11110) {
            char path[800]; GfxImage *pic=0;
            if(message[0]) { show_game_message(message); message[0]=0; }
            snprintf(path,sizeof(path),"%s/Picture/%s.png",game_dir,c->text);
            pic=gfx_image_load(path);
            gfx_clear(SCREEN_TOP,RGB(0,0,0));
            if(pic) { gfx_image_scaled(SCREEN_TOP,pic,40,0,320,240); gfx_image_free(pic); }
            gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
            gfx_print(SCREEN_BOTTOM,12,18,FONT_REGULAR,COLOR_WHITE,"OFF");
            gfx_print(SCREEN_BOTTOM,12,50,FONT_SMALL,COLOR_GRAY,"Opening sequence");
            gfx_present();
        } else if(c->code==11410) {
            int frames=c->param_count?c->params[0]:1, n;
            if(frames>180)frames=180;
            for(n=0;n<frames;n++) if(!app_loop()) return transferred;
        } else if(c->code==11130) {
            gfx_clear(SCREEN_TOP,RGB(0,0,0));
        } else if(c->code==10740) {
            if(message[0]) { show_game_message(message); message[0]=0; }
            gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
            gfx_print(SCREEN_BOTTOM,12,18,FONT_REGULAR,COLOR_WHITE,"Enter your name");
            gfx_print(SCREEN_BOTTOM,12,52,FONT_REGULAR,COLOR_WHITE,"Batter");
            gfx_print(SCREEN_BOTTOM,12,208,FONT_SMALL,COLOR_GRAY,"A: continue");
            wait_for_a();
        } else if(c->code==10140) {
            char choices[4][64]={{0}}; int count=0,j,selected=0;
            if(message[0]) { show_game_message(message); message[0]=0; }
            for(j=i+1;j<m->command_count && count<4;j++) {
                if(m->commands[j].code==20140 && m->commands[j].text[0])
                    strncpy(choices[count++],m->commands[j].text,63);
                if(m->commands[j].code==20141) break;
            }
            gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
            gfx_round_rect(SCREEN_BOTTOM,6,6,308,228,6,RGB(27,30,36));
            gfx_print(SCREEN_BOTTOM,16,18,FONT_REGULAR,COLOR_WHITE,"%s",c->text);
            for(j=0;j<count;j++)
                gfx_print(SCREEN_BOTTOM,24,64+j*30,FONT_REGULAR,COLOR_WHITE,"%s%s",selected==j?"> ":"  ",choices[j]);
            gfx_print(SCREEN_BOTTOM,16,208,FONT_SMALL,COLOR_GRAY,"Up/Down + A");
            while(app_loop()) {
                uint32_t k=hid_keys_down();
                if(k&KEY_UP) selected=selected>0?selected-1:0;
                if(k&KEY_DOWN) selected=selected+1<count?selected+1:selected;
                if(k&KEY_A) break;
                gfx_clear(SCREEN_BOTTOM,RGB(12,14,18));
                gfx_round_rect(SCREEN_BOTTOM,6,6,308,228,6,RGB(27,30,36));
                gfx_print(SCREEN_BOTTOM,16,18,FONT_REGULAR,COLOR_WHITE,"%s",c->text);
                for(j=0;j<count;j++)
                    gfx_print(SCREEN_BOTTOM,24,64+j*30,FONT_REGULAR,COLOR_WHITE,"%s%s",selected==j?"> ":"  ",choices[j]);
                gfx_print(SCREEN_BOTTOM,16,208,FONT_SMALL,COLOR_GRAY,"Up/Down + A");
            }
            while(i<m->command_count && m->commands[i].code!=20141) i++;
        } else if(c->code==10810 && c->param_count>=3) {
            *map_id=c->params[0]; *player_x=c->params[1]; *player_y=c->params[2];
            transferred=1;
        }
    }
    if(message[0]) show_game_message(message);
    return transferred;
}


/* Execute the active map event's basic interaction stream. Event commands are
 * retained per event while parsing the LCF map, rather than accidentally
 * sharing the first event's command list. */
static int interact_map_event(const char *game_dir, OffMap *map, int px, int py,
                              int facing_x, int facing_y,
                              int *next_map, int *next_x, int *next_y) {
    int i, e;
    for (e = 0; e < map->event_count; ++e) {
        OffEvent *ev = &map->events[e];
        char message[640] = "";
        if (ev->x != px + facing_x || ev->y != py + facing_y) continue;
        for (i = 0; i < ev->command_count; ++i) {
            OffCommand *c = &map->commands[ev->command_start + i];
            if (c->code == 10110 || c->code == 20110) {
                size_t used = strlen(message), add = strlen(c->text);
                if (used && used + 1 < sizeof(message)) message[used++] = '\n';
                if (used + add < sizeof(message)) memcpy(message + used, c->text, add + 1);
                if (i + 1 < ev->command_count &&
                    map->commands[ev->command_start + i + 1].code == 20110) continue;
                show_game_message(message);
                message[0] = 0;
            } else if (c->code == 11510) {
                play_bgm(game_dir, c->text, c->param_count > 1 ? c->params[1] : 100);
            } else if (c->code == 11520) {
                stop_bgm();
            } else if (c->code == 10810 && c->param_count >= 3) {
                *next_map = c->params[0];
                *next_x = c->params[1];
                *next_y = c->params[2];
                return *next_map > 0;
            } else if (c->code == 11110) {
                char path[800];
                GfxImage *pic;
                snprintf(path, sizeof(path), "%s/Picture/%s.png", game_dir, c->text);
                pic = gfx_image_load(path);
                if (pic) {
                    gfx_clear(SCREEN_TOP, RGB(0,0,0));
                    gfx_image_scaled(SCREEN_TOP, pic, 0, 0, 400, 240);
                    gfx_image_free(pic);
                    gfx_present();
                }
            } else if (c->code == 11130) {
                gfx_clear(SCREEN_TOP, RGB(0,0,0));
            }
        }
        if (message[0]) show_game_message(message);
        return 0;
    }
    return 0;
}

OffBattleDatabase off_battle_db;
int off_battle_db_valid = 0;

int off_engine_run(const char *game_dir) {
    char path[640], chipname[256], chip_path[900];
    OffMap map = {0};
    GfxImage *chip = 0;
    int cx = 0, cy = 0, map_id = 1, player_x = 10, player_y = 7;
    int intro_done = 0, facing_x = 0, facing_y = 1;
    off_battle_db_valid = off_battle_database_load(game_dir, &off_battle_db);
    load_start_position(game_dir, &map_id, &player_x, &player_y);

    {
        int last_bgm_map = -1;
        for (;;) {
            int map_change = 0;
            if (last_bgm_map != map_id) {
                play_map_bgm(game_dir, map_id);
                last_bgm_map = map_id;
            }
            snprintf(path, sizeof(path), "%s/Map%04d.lmu", game_dir, map_id);
            if (!load_map(path, &map)) {
                int retry = 0;
                gfx_clear(SCREEN_TOP, RGB(12, 12, 16));
                gfx_clear(SCREEN_BOTTOM, RGB(12, 12, 16));
                gfx_print(SCREEN_TOP, 12, 16, FONT_TITLE, COLOR_WHITE,
                          "OFF - Map load failed");
                gfx_print(SCREEN_TOP, 12, 52, FONT_SMALL, COLOR_WHITE,
                          "Could not decode %s", path);
                gfx_print(SCREEN_BOTTOM, 12, 16, FONT_REGULAR, COLOR_WHITE,
                          "A: retry   B: return");
                while (app_loop()) {
                    uint32_t k = hid_keys_down();
                    if (k & KEY_Y) {
                    off_battle_run_test(game_dir, 7);
                    continue;
                }
                if (k & KEY_B) { stop_bgm(); return 0; }
                    if (k & KEY_A) { retry = 1; break; }
                }
                if (!retry) { stop_bgm(); return 0; }
                continue;
            }

            if (chip) { gfx_image_free(chip); chip = 0; }
            if (find_chipset_name(game_dir, map.chipset, chipname, sizeof(chipname))) {
                snprintf(chip_path, sizeof(chip_path), "%s/ChipSet/%s.png",
                         game_dir, chipname);
                chip = gfx_image_load(chip_path);
                if (chip && chip->pixels) {
                    size_t px, total = (size_t)chip->w * (size_t)chip->h;
                    for (px = 0; px < total; px++)
                        if ((chip->pixels[px] & 0x00FFFFFFu) == 0x00FF00FFu)
                            chip->pixels[px] = 0;
                }
            }

            if (map_id == 9 && !intro_done) {
                if (run_opening_sequence(game_dir, &map, &map_id,
                                         &player_x, &player_y)) {
                    map_free(&map);
                    if (chip) { gfx_image_free(chip); chip = 0; }
                    intro_done = 1;
                    continue;
                }
                intro_done = 1;
            }

            if (player_x >= map.width) player_x = map.width - 1;
            if (player_y >= map.height) player_y = map.height - 1;
            cx = map.width > 25 ? player_x - 12 : 0;
            cy = map.height > 15 ? player_y - 7 : 0;
            if (cx < 0) cx = 0;
            if (cy < 0) cy = 0;
            if (cx > map.width - 25) cx = map.width > 25 ? map.width - 25 : 0;
            if (cy > map.height - 15) cy = map.height > 15 ? map.height - 15 : 0;

            while (app_loop()) {
                uint32_t k = hid_keys_down();
                if (k & KEY_Y) {
                    off_battle_run_test(game_dir, 7);
                    continue;
                }
                if (k & KEY_B) {
                    if (chip) gfx_image_free(chip);
                    map_free(&map);
                    stop_bgm();
                    return 0;
                }
                if (k & KEY_RIGHT) { facing_x=1; facing_y=0; player_x++; }
                else if (k & KEY_LEFT) { facing_x=-1; facing_y=0; player_x--; }
                else if (k & KEY_DOWN) { facing_x=0; facing_y=1; player_y++; }
                else if (k & KEY_UP) { facing_x=0; facing_y=-1; player_y--; }
                if (k & KEY_A) {
                    int target_map=map_id, target_x=player_x, target_y=player_y;
                    if (interact_map_event(game_dir, &map, player_x, player_y,
                                           facing_x, facing_y,
                                           &target_map, &target_x, &target_y)) {
                        map_id=target_map; player_x=target_x; player_y=target_y;
                        if (chip) { gfx_image_free(chip); chip=0; }
                        map_free(&map); map_change=1; break;
                    }
                }
                if (player_x < 0) player_x = 0;
                if (player_y < 0) player_y = 0;
                if (player_x >= map.width) player_x = map.width - 1;
                if (player_y >= map.height) player_y = map.height - 1;
                cx = map.width > 25 ? player_x - 12 : 0;
                cy = map.height > 15 ? player_y - 7 : 0;
                if (cx < 0) cx = 0;
                if (cy < 0) cy = 0;
                if (cx > map.width - 25) cx = map.width > 25 ? map.width - 25 : 0;
                if (cy > map.height - 15) cy = map.height > 15 ? map.height - 15 : 0;
                draw_map(&map, chip, cx, cy, player_x, player_y);
            }
            if (!map_change) {
                if (chip) gfx_image_free(chip);
                map_free(&map);
                stop_bgm();
                return 0;
            }
        }
    }
    stop_bgm();
    return 0;
}

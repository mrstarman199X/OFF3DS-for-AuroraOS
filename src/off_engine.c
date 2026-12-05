/* OFF AuroraOS runtime - first native LCF map engine layer.
 * Reads RPG Maker 2000/2003 LCF chunks directly and renders the real map
 * layers on AuroraOS. This is deliberately freestanding C for Old 3DS.
 */
#include <aurora_app.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define MAP_LIMIT 512
#define TILE_SIZE 16

typedef struct {
    int width, height, chipset, scroll;
    int16_t *lower, *upper;
    size_t cells;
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
    free(m->lower); free(m->upper); memset(m, 0, sizeof(*m));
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
    if (memcmp(buf, "LcfMapUnit", 10) != 0) { free(buf); return 0; }
    at = 10;
    while (at < (size_t)sz) {
        uint32_t id, len; size_t end, i;
        if (!read_var(buf, (size_t)sz, &at, &id) ||
            !read_var(buf, (size_t)sz, &at, &len) || len > (size_t)sz - at) break;
        end = at + len;
        if (id == 1 && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->chipset=(int)v; }
        else if (id == 2 && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->width=(int)v; }
        else if (id == 3 && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->height=(int)v; }
        else if (id == 0x0b && len) { uint32_t v=0; size_t q=at; if(read_var(buf,end,&q,&v)) m->scroll=(int)v; }
        else if ((id == 0x47 || id == 0x48) && len >= 2) {
            size_t count = len / 2;
            int16_t *a = (int16_t *)malloc(count * sizeof(int16_t));
            if (a) {
                for (i=0;i<count;i++) a[i]=(int16_t)le16(buf+at+i*2);
                if (id == 0x47) { free(m->lower); m->lower=a; m->cells=count; }
                else { free(m->upper); m->upper=a; }
            }
        }
        at = end;
    }
    free(buf);
    if (m->width <= 0 || m->height <= 0 || m->width > 500 || m->height > 500) return 0;
    if (!m->lower || m->cells < (size_t)m->width * (size_t)m->height) return 0;
    return 1;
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
static void draw_map(const OffMap *m, int camx, int camy) {
    int x,y;
    gfx_clear(SCREEN_TOP, RGB(8,10,12));
    for (y=0;y<15;y++) for (x=0;x<25;x++) {
        int mx=camx+x, my=camy+y;
        if (mx<0 || my<0 || mx>=m->width || my>=m->height) continue;
        size_t k=(size_t)my*m->width+mx;
        int a=m->lower[k];
        gfx_rect(SCREEN_TOP,x*TILE_SIZE,y*TILE_SIZE,TILE_SIZE,TILE_SIZE,tile_color(a,0));
        if (m->upper && k<m->cells) {
            int b=m->upper[k];
            if (b) gfx_rect(SCREEN_TOP,x*TILE_SIZE,y*TILE_SIZE,TILE_SIZE,TILE_SIZE,tile_color(b,1));
        }
        gfx_rect_outline(SCREEN_TOP,x*TILE_SIZE,y*TILE_SIZE,TILE_SIZE,TILE_SIZE,1,RGB(0,0,0));
    }
    gfx_rect(SCREEN_BOTTOM,0,0,320,240,RGB(17,19,23));
    gfx_print(SCREEN_BOTTOM,10,10,FONT_TITLE,COLOR_WHITE,"OFF - Map Runtime");
    gfx_print(SCREEN_BOTTOM,10,43,FONT_REGULAR,COLOR_WHITE,"Map 0001  |  Chipset %d",m->chipset);
    gfx_print(SCREEN_BOTTOM,10,67,FONT_SMALL,COLOR_GRAY,"%d x %d tiles",m->width,m->height);
    gfx_print(SCREEN_BOTTOM,10,104,FONT_SMALL,COLOR_WHITE,"D-Pad: move map view");
    gfx_print(SCREEN_BOTTOM,10,126,FONT_SMALL,COLOR_WHITE,"A: next map   B: quit");
    gfx_print(SCREEN_BOTTOM,10,202,FONT_SMALL,COLOR_GRAY,"FPS %d",app_fps());
}
int off_engine_run(const char *game_dir) {
    char path[640]; OffMap map={0}; int cx=0,cy=0, map_id=1;
    for (;;) {
        snprintf(path,sizeof(path),"%s/Map%04d.lmu",game_dir,map_id);
        if (!load_map(path,&map)) {
            gfx_clear(SCREEN_TOP,RGB(12,12,16)); gfx_clear(SCREEN_BOTTOM,RGB(12,12,16));
            gfx_print(SCREEN_TOP,12,16,FONT_TITLE,COLOR_WHITE,"OFF - Map load failed");
            gfx_print(SCREEN_TOP,12,52,FONT_SMALL,COLOR_WHITE,"Could not decode %s",path);
            gfx_print(SCREEN_BOTTOM,12,16,FONT_REGULAR,COLOR_WHITE,"A: retry   B: return");
            while(app_loop()) { uint32_t k=hid_keys_down(); if(k&KEY_B) return 0; if(k&KEY_A) break; }
            continue;
        }
        cx=0; cy=0;
        while(app_loop()) {
            uint32_t k=hid_keys_down();
            if(k&KEY_B) { map_free(&map); return 0; }
            if(k&KEY_RIGHT) cx++;
            if(k&KEY_LEFT) cx--;
            if(k&KEY_DOWN) cy++;
            if(k&KEY_UP) cy--;
            if(k&KEY_A) { map_free(&map); map_id++; break; }
            if(cx<0)cx=0; if(cy<0)cy=0;
            if(cx>map.width-25)cx=map.width>25?map.width-25:0;
            if(cy>map.height-15)cy=map.height>15?map.height-15:0;
            draw_map(&map,cx,cy);
        }
    }
}

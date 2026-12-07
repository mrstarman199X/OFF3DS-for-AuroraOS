#include "../blit11.h"

#define TOP_WIDTH 400u
#define BOTTOM_WIDTH 320u
#define SCREEN_HEIGHT 240u

static inline uint32_t load_bgra(const uint8_t *p) {
    return *(const uint32_t *)p;
}

static inline void store_bgr(uint8_t *q, uint32_t pixel) {
    q[0] = (uint8_t)pixel;
    q[1] = (uint8_t)(pixel >> 8);
    q[2] = (uint8_t)(pixel >> 16);
}

/* The LCD framebuffer is column-major and vertically reversed. Clear only
 * letterbox columns/rows; the old ARM9 path cleared all 400x240 pixels before
 * redrawing almost all of them. */
static void clear_column(uint8_t *dst, uint32_t x,
                         uint32_t y0, uint32_t y1) {
    uint8_t *q = dst + (x * SCREEN_HEIGHT + (SCREEN_HEIGHT - 1u - y0)) * 3u;
    for (uint32_t y = y0; y < y1; ++y) {
        q[0] = 0;
        q[1] = 0;
        q[2] = 0;
        q -= 3;
    }
}

__attribute__((section(".text.entry")))
void blit11_entry(uint32_t arg) {
    const AuroraBlitParams *p = (const AuroraBlitParams *)arg;
    const uint8_t *src = (const uint8_t *)p->src_top;
    const uint8_t *bottom = (const uint8_t *)p->src_bottom;
    uint8_t *dst = (uint8_t *)p->dst_top;
    uint8_t *lower = (uint8_t *)p->dst_bottom;
    const uint32_t *xmap = (const uint32_t *)p->top_x_map;
    const uint32_t *ymap = (const uint32_t *)p->top_y_map;

    /* Clear the bars that are not overwritten by the game image. */
    for (uint32_t x = 0; x < p->left; ++x)
        clear_column(dst, x, 0, SCREEN_HEIGHT);
    for (uint32_t x = p->left + p->draw_w; x < TOP_WIDTH; ++x)
        clear_column(dst, x, 0, SCREEN_HEIGHT);
    for (uint32_t x = p->left; x < p->left + p->draw_w; ++x) {
        if (p->top)
            clear_column(dst, x, 0, p->top);
        if (p->top + p->draw_h < SCREEN_HEIGHT)
            clear_column(dst, x, p->top + p->draw_h, SCREEN_HEIGHT);
    }

    /* Top screen: nearest-neighbour scaling, using the ARM9's cached maps. */
    for (uint32_t x = 0; x < p->draw_w; ++x) {
        const uint32_t sx = xmap[x];
        uint8_t *q = dst +
            ((p->left + x) * SCREEN_HEIGHT + (SCREEN_HEIGHT - 1u - p->top)) * 3u;
        for (uint32_t y = 0; y < p->draw_h; ++y) {
            const uint8_t *pixel = src + ymap[y] * p->src_pitch + sx * 4u;
            store_bgr(q, load_bgra(pixel));
            q -= 3;
        }
    }

    /* Bottom screen: native 320x240, with the original RPG Maker windows. */
    for (uint32_t x = 0; x < BOTTOM_WIDTH; ++x) {
        const uint8_t *column = bottom + x * 4u;
        uint8_t *q = lower + (x * SCREEN_HEIGHT + SCREEN_HEIGHT - 1u) * 3u;
        for (uint32_t y = 0; y < SCREEN_HEIGHT; ++y) {
            const uint8_t *pixel = column + y * p->bottom_pitch;
            store_bgr(q, load_bgra(pixel));
            q -= 3;
        }
    }
}

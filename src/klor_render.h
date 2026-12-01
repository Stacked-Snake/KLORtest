/* Pure-C 1-bit renderer for the KLOR OLEDs. No Zephyr/ZMK dependencies, so it can be
 * unit-tested on a PC.  Output format: SSD1306-style vertically tiled pages. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

struct kr_canvas {
    uint8_t *fb;        /* pw * ph / 8 bytes                                   */
    int pw, ph;         /* physical panel size in pixels (ph multiple of 8)    */
    int rot;            /* 0, 90, 180, 270: how the logical screen is rotated  */
    bool msb_first;     /* bit 7 = top pixel of a page (else bit 0)            */
    bool lit_is_one;    /* value of a lit pixel in the buffer                  */
    int lw, lh;         /* logical size (set by kr_init)                       */
};

void kr_init(struct kr_canvas *c, uint8_t *fb, int pw, int ph, int rot, bool msb_first, bool lit_is_one);
void kr_clear(struct kr_canvas *c);
void kr_px(struct kr_canvas *c, int x, int y, bool on);
void kr_fill_rect(struct kr_canvas *c, int x, int y, int w, int h, bool on);
void kr_rect(struct kr_canvas *c, int x, int y, int w, int h, bool on);
int  kr_text_width(const char *s, int scale);
void kr_text(struct kr_canvas *c, int x, int y, const char *s, int scale, bool on);

/* Layer screen: name of the highest active layer, plus one box per layer
 * (filled = active).  active_mask bit n = layer n active. */
void kr_draw_layer_screen(struct kr_canvas *c, uint32_t active_mask, int highest,
                          const char *const *names, int nlayers);

/* Rolling cat. tick advances one animation step. */
void kr_draw_cat_screen(struct kr_canvas *c, uint32_t tick);

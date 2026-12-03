#include "klor_render.h"
#include "font5x7.h"
#include "cat_frames.h"
#include <string.h>

void kr_init(struct kr_canvas *c, uint8_t *fb, int pw, int ph, int rot, bool msb_first, bool lit_is_one)
{
    c->fb = fb; c->pw = pw; c->ph = ph; c->rot = rot;
    c->msb_first = msb_first; c->lit_is_one = lit_is_one;
    if (rot == 90 || rot == 270) { c->lw = ph; c->lh = pw; }
    else                         { c->lw = pw; c->lh = ph; }
}

void kr_clear(struct kr_canvas *c)
{
    memset(c->fb, c->lit_is_one ? 0x00 : 0xFF, (size_t)c->pw * c->ph / 8);
}

void kr_px(struct kr_canvas *c, int x, int y, bool on)
{
    if (x < 0 || y < 0 || x >= c->lw || y >= c->lh) return;
    int px, py;
    switch (c->rot) {
    case 90:  px = c->pw - 1 - y; py = x; break;
    case 180: px = c->pw - 1 - x; py = c->ph - 1 - y; break;
    case 270: px = y;             py = c->ph - 1 - x; break;
    default:  px = x;             py = y; break;
    }
    size_t idx = (size_t)(py / 8) * c->pw + px;
    uint8_t bit = c->msb_first ? (uint8_t)(0x80 >> (py % 8)) : (uint8_t)(1 << (py % 8));
    bool set = on ? c->lit_is_one : !c->lit_is_one;
    if (set) c->fb[idx] |= bit; else c->fb[idx] &= (uint8_t)~bit;
}

void kr_fill_rect(struct kr_canvas *c, int x, int y, int w, int h, bool on)
{
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) kr_px(c, x + i, y + j, on);
}

void kr_rect(struct kr_canvas *c, int x, int y, int w, int h, bool on)
{
    for (int i = 0; i < w; i++) { kr_px(c, x + i, y, on); kr_px(c, x + i, y + h - 1, on); }
    for (int j = 0; j < h; j++) { kr_px(c, x, y + j, on); kr_px(c, x + w - 1, y + j, on); }
}

static int glyph_index(char ch)
{
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    const char *p = strchr(KR_FONT_CHARS, ch);
    if (!p || !ch) p = strchr(KR_FONT_CHARS, '?');
    return (int)(p - KR_FONT_CHARS);
}

int kr_text_width(const char *s, int scale)
{
    int n = (int)strlen(s);
    return n ? n * 6 * scale - scale : 0;      /* 5px glyph + 1px gap */
}

void kr_text(struct kr_canvas *c, int x, int y, const char *s, int scale, bool on)
{
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *g = kr_font[glyph_index(*s)];
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (g[row] & (0x10 >> col))
                    kr_fill_rect(c, x + col * scale, y + row * scale, scale, scale, on);
    }
}

void kr_draw_layer_screen(struct kr_canvas *c, uint32_t active_mask, int highest,
                          const char *const *names, int nlayers)
{
    kr_clear(c);
    if (nlayers <= 0) return;
    if (highest < 0) highest = 0;
    const bool tall = c->lh >= 48;
    const char *name = (highest < nlayers && names[highest]) ? names[highest] : "?";

    /* box row */
    const int gap = 3, margin = 2;
    const int bh = tall ? 13 : 11;
    const int by = c->lh - bh - (tall ? 1 : 0);
    const int bw = (c->lw - 2 * margin - (nlayers - 1) * gap) / nlayers;
    for (int i = 0; i < nlayers; i++) {
        int bx = margin + i * (bw + gap);
        char num[2] = { (char)('0' + i % 10), 0 };
        bool act = (active_mask >> i) & 1;
        int tx = bx + (bw - 5) / 2, ty = by + (bh - 7) / 2;
        if (act) { kr_fill_rect(c, bx, by, bw, bh, true); kr_text(c, tx, ty, num, 1, false); }
        else     { kr_rect(c, bx, by, bw, bh, true);      kr_text(c, tx, ty, num, 1, true); }
    }

    if (tall) {
        kr_text(c, margin, 2, "LAYER", 1, true);
        char n[8]; n[0] = (char)('0' + highest % 10); n[1] = 0;
        kr_text(c, c->lw - margin - kr_text_width(n, 1), 2, n, 1, true);
        kr_fill_rect(c, margin, 11, c->lw - 2 * margin, 1, true);
        int avail_h = by - 14 - 2;
        int scale = 1;
        for (int s = 4; s >= 1; s--)
            if (kr_text_width(name, s) <= c->lw - 2 * margin && 7 * s <= avail_h) { scale = s; break; }
        int tx = (c->lw - kr_text_width(name, scale)) / 2;
        int ty = 14 + (avail_h - 7 * scale) / 2;
        kr_text(c, tx, ty, name, scale, true);
    } else {
        int scale = kr_text_width(name, 2) <= c->lw - 2 * margin ? 2 : 1;
        int tx = (c->lw - kr_text_width(name, scale)) / 2;
        kr_text(c, tx, 2 + (14 - 7 * scale) / 2, name, scale, true);
    }
}

void kr_draw_cat_screen(struct kr_canvas *c, uint32_t tick)
{
    kr_clear(c);
    const bool big = c->lh >= 48;
    const int S = big ? CAT_LARGE_SIZE : CAT_SMALL_SIZE;
    const int bpr = (S + 7) / 8;
    const int step = (S * 2 + 6) / 12;              /* ~ circumference / frame count */
    int span = c->lw - S - 4;
    int n = span / step + 1; if (n < 2) n = 2;     /* number of resting positions */
    const int hold = 3;
    int period = 2 * (n - 1) + 2 * hold;
    int t = (int)(tick % (uint32_t)period), pos;
    if (t < n) pos = t;                             /* rolling right */
    else if (t < n + hold) pos = n - 1;             /* rest at right edge */
    else if (t < 2 * n + hold - 1) pos = n - 1 - (t - (n + hold - 1)); /* rolling left */
    else pos = 0;                                   /* rest at left edge */
    int x0 = (c->lw - ((n - 1) * step + S)) / 2;
    int x = x0 + pos * step;
    int ground = c->lh - 2;
    int y = ground - S;
    const uint8_t *spr = big ? &cat_large_frames[pos % CAT_FRAME_COUNT][0]
                             : &cat_small_frames[pos % CAT_FRAME_COUNT][0];
    for (int j = 0; j < S; j++)
        for (int i = 0; i < S; i++)
            if (spr[j * bpr + i / 8] & (0x80 >> (i % 8))) kr_px(c, x + i, y + j, true);
    kr_fill_rect(c, 0, ground + 1, c->lw, 1, true);
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
typedef struct { uint16_t off, adv; int8_t bx; uint8_t by, bw, bh; } aag_t;
typedef struct {
    uint8_t h, asc, first, last, nex;
    uint16_t nk;
    const uint8_t *g;
    const uint8_t *data;
    const uint16_t *kkey;
    const int8_t *kd;
    const uint8_t *ex;
    uint8_t psh;
    const uint8_t *hc;
} aafont_t;
typedef struct { const char *name; uint16_t bg[2], bgl, surf[2], text, mid, line[2], raise[2], rec, c[4], r[4], a[4], g, ga; uint8_t hc; } ui_pal_t;
typedef struct { uint16_t off; uint8_t w; const char *label; } kc_t;
#include "ui_fonts_p.h"
#include "ui_tokens.h"
#include "ui_palettes.h"
#include "splash_logo.h"
#include "ui_keycaps_p.h"
#define ELLIPSIS '\x85'

#ifndef GFX_HOOK_TEXT
#define GFX_HOOKS 0
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) ((void)0)
#define GFX_HOOK_BLIT(x, y, r0) ((void)0)
#define GFX_HOOK_BEGIN() ((void)0)
#define GFX_HOOK_PIXELS(n) ((void)0)
#endif
#ifndef GFX_HOOKS
#define GFX_HOOKS 1
#endif
#ifndef GFX_HOOK_CELL
#define GFX_HOOK_CELL(x0, y0, x1, y1) ((void)0)
#endif
#ifndef GFX_HOOK_ALLOW
#define GFX_HOOK_ALLOW(x0, y0, x1, y1) ((void)0)
#endif
#define CV_HL(x, y, w, h) GFX_HOOK_ALLOW((x), (y), (x) + (w), (y) + (h))
#ifndef GFX_HOOK_INK
#define GFX_HOOK_INK(ink, bg) ((void)0)
#endif
#ifndef GFX_HOOK_RULE
#endif
#ifndef GFX_HOOK_PEN
#define GFX_HOOK_PEN(y, f) ((void)0)
#endif
#ifndef GFX_HOOK_ALIGN
#define GFX_HOOK_ALIGN(x0, y0, x1, y1, mode, tag) ((void)0)
#define GFX_HOOK_ITEM(x0, y0, x1, y1) ((void)0)
#define GFX_HOOK_ICON(x, y, size, id) ((void)0)
#endif
#define AL_H 1u
#define AL_V 2u
#define AL_HV 3u
#define AL_B 4u
#define AL_R 8u
#define AL_PASS 16u
#define AL_CELLS 32u
#define AL_N(n) ((uint32_t)(n) << 8)

#ifndef CV_ROWS
#define CV_ROWS 124u
#endif
#define CV_MAX (240u * CV_ROWS)
static uint16_t cv_px[CV_MAX] __attribute__((section(".pool")));
static uint32_t cv_w, cv_h;
static uint16_t cv_bg;
static uint8_t cv_scroll;
static int32_t cv_oy;
static int32_t cv_by;
#define CV_OY (cv_oy - cv_by)
static int16_t cv_cy0, cv_cy1;
static uint8_t cv_flip;

#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

static struct {
    uint16_t bg, base, text, theme, accent;
    uint16_t mid, dim, line, sel, tint, ink, rec, raise, key, lane, grid;
    uint16_t kink;
    uint8_t light, mono;
    uint16_t pth[2], psel[2], ptint[2], plane[2];
    uint16_t pend[2][2];
    uint16_t pacc[2], pfill[2];
    uint16_t gth, gacc;
    uint8_t fader[2], layer, pal;
    uint8_t glob;
    uint8_t part, bw;
    uint32_t gen;
} ux;
#define T_BG ux.bg
#define T_BASE ux.base
#define T_BASE_P1 (UI_PALETTES[ux.pal % NPALETTES].surf[0])
#define T_TEXT ux.text
#define T_THEME ux.theme
#define T_ACCENT ux.accent
#define T_MID ux.mid
#define T_DIM ux.dim
#define T_LINE ux.line
#define T_SEL ux.sel
#define T_TINT ux.tint
#define T_KINK ux.kink
#define T_INK ux.ink
#define T_REC ux.rec
#define T_RAISE ux.raise
#define T_KEY ux.key
#define T_PFILL(k) ux.pfill[(k) & 1u]
#define T_PACC(k) ux.pacc[(k) & 1u]
#define T_PEND(k, b) ux.pend[(k) & 1u][(b) & 1u]
#define T_PTHEME(k) ux.pth[(k) & 1u]
#define T_PSEL(k) ux.psel[(k) & 1u]
#define T_PTINT(k) ux.ptint[(k) & 1u]
#define T_LANE ux.lane
#define T_GRID ux.grid
#define NPALETTES UI_NPALETTES

static inline uint16_t ux_gray(uint32_t x5) { return (uint16_t)((x5 << 11) | (x5 << 6) | x5); }
static uint16_t ux_mix(uint16_t a, uint16_t b, int32_t pct)
{
    static const uint8_t SH[3] = {11, 5, 0}, MK[3] = {31, 63, 31};
    uint32_t out = 0, k;
    if (ux.mono) {
        int32_t x = a >> 11, d = ((b >> 11) - x) * pct;
        return ux_gray((uint32_t)(x + (d + (d >= 0 ? 50 : -50)) / 100));
    }
    for (k = 0; k < 3u; k++) {
        int32_t x = (a >> SH[k]) & MK[k], d = (((b >> SH[k]) & MK[k]) - x) * pct;
        out |= (uint32_t)(x + (d + (d >= 0 ? 50 : -50)) / 100) << SH[k];
    }
    return (uint16_t)out;
}
static uint32_t ux_luma(uint16_t c)
{
    return ((c >> 11) * 255u / 31u * 54u + ((c >> 5) & 63u) * 255u / 63u * 183u + (c & 31u) * 255u / 31u * 19u) >> 8;
}

static uint32_t ux_y(uint16_t c)
{
    uint32_t r = (c >> 11) * 255u / 31u, g = ((c >> 5) & 63u) * 255u / 63u, b = (c & 31u) * 255u / 31u;
    return (54u * r * r + 183u * g * g + 19u * b * b) >> 8;
}
static uint32_t ux_cr(uint16_t a, uint16_t b)
{
    uint32_t x = ux_y(a), y = ux_y(b);
    if (x < y) { uint32_t t = x; x = y; y = t; }
    return (x + 3251u) * 100u / (y + 3251u);
}
static uint16_t vt(uint16_t c, uint16_t bg) { return ux_cr(c, bg) >= 300u ? c : ux.text; }

static void part_theme(uint32_t part)
{
    const ui_pal_t *p = &UI_PALETTES[ux.pal % NPALETTES];
    uint32_t k;
    uint32_t both = ux.layer || ux.glob;
    part &= 1u;
    ux.part = (uint8_t)part;
    ux.bg = both ? p->bgl : p->bg[part];
    {
        uint16_t sf = both ? ux_mix(p->surf[0], p->surf[1], 50) : p->surf[part];
        ux.base = sf;
        ux.line = both ? ux_mix(p->line[0], p->line[1], 50) : p->line[part];
        ux.raise = both ? ux_mix(p->raise[0], p->raise[1], 50) : p->raise[part];
    }
    ux.dim = ux_mix(ux.bg, p->text, UI_DIM_PCT);
    ux.key = ux_mix(ux.bg, p->text, UI_KEY_PCT);
    ux.kink = ux.bg;
    ux.light = ux_luma(ux.bg) > 128u;
    ux.grid = ux_mix(ux.base, p->text, 6);
    for (k = 0; k < 2u; k++) {
        uint32_t f = ux.fader[k] > 127u ? 127u : ux.fader[k], i = 2u * k;
        ux.pend[k][0] = p->r[i];
        ux.pend[k][1] = p->r[i + 1u];
        if (p->hc) {
            i += f >= 64u;
            ux.pth[k] = p->r[i]; ux.pfill[k] = p->c[i]; ux.pacc[k] = p->a[i];
        } else {
            int32_t pct = (int32_t)(f * 100u / 127u);
            ux.pth[k] = ux_mix(p->r[i], p->r[i + 1u], pct);
            ux.pfill[k] = ux_mix(p->c[i], p->c[i + 1u], pct);
            ux.pacc[k] = ux_mix(p->a[i], p->a[i + 1u], pct);
        }
        ux.psel[k] = ux_mix(ux.bg, ux.pth[k], UI_SEL_PCT);
        ux.ptint[k] = ux_mix(ux.bg, ux.pth[k], UI_TINT_PCT);
        ux.plane[k] = ux_mix(ux.base, ux.pth[k], 10);
    }
    if (ux.bw) {
        ux.mid = ux.key = ux.rec = p->text;
        ux.dim = ux.line = ux.raise = ux.lane = UI_BW_GREY;
        ux.tint = ux.grid = p->bg[0];
        ux.psel[0] = ux.psel[1] = p->text;
        ux.ptint[0] = ux.ptint[1] = p->bg[0];
        ux.plane[0] = ux.plane[1] = UI_BW_GREY;
    }
    ux.gth = ux_mix(p->r[0], p->r[2], 50);
    ux.gacc = ux_mix(ux.gth, p->text, 45);
    if (ux.bw)
        ux.gth = ux.gacc = p->text;
    if (ux.glob) {
        ux.ink = ux_cr(ux.bg, ux.gth) >= ux_cr(p->text, ux.gth) ? ux.bg : p->text;
        ux.theme = ux.gth;
        ux.accent = ux.gacc;
        ux.sel = ux.bw ? p->text : ux_mix(ux.bg, ux.gth, UI_SEL_PCT);
        ux.tint = ux.bw ? p->bg[0] : ux_mix(ux.bg, ux.gth, UI_TINT_PCT);
        ux.lane = ux.bw ? UI_BW_GREY : ux_mix(ux.base, ux.gth, 10);
    } else {
        ux.ink = ux_cr(ux.bg, ux.pth[part]) >= ux_cr(p->text, ux.pth[part]) ? ux.bg : p->text;
        ux.theme = ux.pth[part];
        ux.accent = ux.pacc[part];
        ux.sel = ux.psel[part];
        ux.tint = ux.ptint[part];
        ux.lane = ux.plane[part];
    }
    if (ux.bw) { ux.tint = p->bg[0]; ux.ink = ux.bg; }
    ux.gen++;
}
static uint16_t grad_col(int32_t x)
{
    if (ux.bw)
        return ux.text;
    return ux_mix(ux.pend[0][0], ux.pend[1][0], (x < 0 ? 0 : x > 239 ? 239 : x) * 100 / 239);
}
static int theme_follow(uint32_t part, uint32_t f0, uint32_t f1, uint32_t layer, uint32_t glob)
{
    part &= 1u;
    layer = layer != 0u;
    glob = glob != 0u;
    if (part == ux.part && f0 == ux.fader[0] && f1 == ux.fader[1] && layer == ux.layer && glob == ux.glob)
        return 0;
    ux.fader[0] = (uint8_t)f0; ux.fader[1] = (uint8_t)f1; ux.layer = (uint8_t)layer; ux.glob = (uint8_t)glob;
    part_theme(part);
    return 1;
}
static void palette_set(uint32_t i)
{
    const ui_pal_t *p = &UI_PALETTES[i % NPALETTES];
    i %= NPALETTES;
    ux.pal = (uint8_t)i;
    ux.mono = i == UI_GREY_INDEX;
    ux.bw = i == UI_BW_INDEX;
    ux.text = p->text; ux.mid = p->mid; ux.rec = p->rec;
    part_theme(ux.part);
}

static uint32_t palette_from_stored(uint32_t v)
{
    return v >= UI_PAL_TAG && v - UI_PAL_TAG < NPALETTES ? v - UI_PAL_TAG : UI_DEFAULT_INDEX;
}
static uint32_t palette_to_stored(uint32_t i) { return UI_PAL_TAG + i % NPALETTES; }
static int palette_stored_ok(uint32_t v) { return v >= UI_PAL_TAG && v - UI_PAL_TAG < NPALETTES; }

static inline uint16_t swap16(uint32_t c) { return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8)); }

static void cv_begin(uint32_t w, uint32_t h, uint16_t bg)
{
    uint32_t i, n;
    uint16_t s = swap16(bg);
    if (w * h > CV_MAX)
        h = CV_MAX / w;
    lcd_sync();
    GFX_HOOK_BEGIN();
    cv_w = w;
    cv_h = h;
    cv_cy0 = 0;
    cv_cy1 = (int16_t)h;
    cv_bg = bg;
    n = w * h;
    for (i = 0; i < n; i++)
        cv_px[i] = s;
}

static void cv_blit(uint32_t x, uint32_t y)
{
    GFX_HOOK_BLIT(x, y, 0u);
    lcd_blit(x, y, cv_w, cv_h, cv_px);
}

static uint32_t cv_bw, cv_bh;
static uint16_t cv_bbg;
static uint32_t cv_band_rows(void)
{
    uint32_t r = CV_MAX / cv_bw, left = cv_bh - (uint32_t)cv_by;
    return left < r ? left : r;
}
static int cv_band_first(uint32_t w, uint32_t h, uint16_t bg)
{
    cv_bw = w;
    cv_bh = h;
    cv_bbg = bg;
    cv_by = 0;
    cv_begin(w, cv_band_rows(), bg);
    return 1;
}
static int cv_band_next(void)
{
    cv_by += (int32_t)cv_h;
    if ((uint32_t)cv_by >= cv_bh) {
        cv_by = 0;
        cv_bh = 0;
        return 0;
    }
    cv_begin(cv_bw, cv_band_rows(), cv_bbg);
    return 1;
}
#define CV_FULL_H (cv_bh ? cv_bh : cv_h)
#define CV_BANDS(w, h, bg) for (int cv_b_ = cv_band_first((w), (h), (bg)); cv_b_; cv_b_ = cv_band_next())

static inline void cv_pset(int32_t x, int32_t y, uint16_t c)
{
    y += CV_OY;
    if ((uint32_t)x < cv_w && (uint32_t)y < cv_h)
        cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16(c);
}

static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h + CV_OY, i;
    uint16_t sc = swap16(c);
    y += CV_OY;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x1 > (int32_t)cv_w)
        x1 = (int32_t)cv_w;
    if (y1 > (int32_t)cv_h)
        y1 = (int32_t)cv_h;
    for (; y < y1; y++)
        for (i = x; i < x1; i++)
            cv_px[(uint32_t)y * cv_w + (uint32_t)i] = sc;
}

static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}

static void cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 2000;
    while (guard--) {
        int32_t e2 = 2 * err;
        cv_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void cv_line_t(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c, int32_t thick)
{
    int32_t t;
    for (t = 0; t < thick; t++)
        cv_line(x0, y0 + t, x1, y1 + t, c);
}

static uint32_t rr_cov(int32_t r, int32_t i, int32_t j)
{
    int32_t sx, sy, n = 0;
    for (sy = 0; sy < 4; sy++)
        for (sx = 0; sx < 4; sx++) {
            int32_t dx = r * 8 - ((i * 4 + sx) * 2 + 1), dy = r * 8 - ((j * 4 + sy) * 2 + 1);
            n += dx * dx + dy * dy <= r * r * 64;
        }
    return (uint32_t)n;
}
static void cv_rrect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c, uint16_t under)
{
    int32_t i, j;
    GFX_HOOK_CELL(x, y + cv_oy, x + w, y + h + cv_oy);
    if (r < 0) r = -r;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 1) {
        cv_rect(x, y, w, h, c);
        return;
    }
    cv_rect(x + r, y, w - 2 * r, h, c);
    cv_rect(x, y + r, r, h - 2 * r, c);
    cv_rect(x + w - r, y + r, r, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = rr_cov(r, i, j);
            uint16_t px = a >= 16u ? c : a == 0u ? under : ux_mix(under, c, (int32_t)(a * 100u / 16u));
            cv_pset(x + i, y + j, px);
            cv_pset(x + w - 1 - i, y + j, px);
            cv_pset(x + i, y + h - 1 - j, px);
            cv_pset(x + w - 1 - i, y + h - 1 - j, px);
        }
}

static void cv_card(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint16_t under)
{
    GFX_HOOK_CELL(x, y + cv_oy, x + w, y + h + cv_oy);
    cv_rect(x, y, w, h, c);
    cv_rect(x, y, UT_CARD_CORNER_A, 1, under);
    cv_rect(x + w - UT_CARD_CORNER_A, y, UT_CARD_CORNER_A, 1, under);
    cv_rect(x, y + h - 1, UT_CARD_CORNER_A, 1, under);
    cv_rect(x + w - UT_CARD_CORNER_A, y + h - 1, UT_CARD_CORNER_A, 1, under);
    cv_rect(x, y + 1, UT_CARD_CORNER_B, 1, under);
    cv_rect(x + w - UT_CARD_CORNER_B, y + 1, UT_CARD_CORNER_B, 1, under);
    cv_rect(x, y + h - 2, UT_CARD_CORNER_B, 1, under);
    cv_rect(x + w - UT_CARD_CORNER_B, y + h - 2, UT_CARD_CORNER_B, 1, under);
}

static const uint8_t CURVE_DARK[16] = {0, 24, 43, 62, 80, 97, 114, 130, 147, 163, 178, 194, 210, 225, 240, 255};
static const uint8_t CURVE_LIGHT[16] = {0, 12, 27, 42, 58, 75, 91, 109, 126, 144, 162, 180, 199, 217, 236, 255};
#define NRAMP 6u
static struct {
    uint16_t fg[NRAMP], bg[NRAMP], v[NRAMP][16];
    uint32_t gen;
    uint8_t next, n;
} rc;

static const uint16_t *ramp(uint16_t fg, uint16_t bg)
{
    static const uint8_t SH[3] = {11, 5, 0}, MK[3] = {31, 63, 31};
    const uint8_t *cv = ux.light ? CURVE_LIGHT : CURVE_DARK;
    uint32_t i, a, k;
    uint16_t *v;
    if (fg == bg)
        fg = ux.bg;
    GFX_HOOK_INK(fg, bg);
    if (rc.gen != ux.gen) {
        rc.gen = ux.gen;
        rc.n = rc.next = 0;
    }
    for (i = 0; i < rc.n; i++)
        if (rc.fg[i] == fg && rc.bg[i] == bg)
            return rc.v[i];
    i = rc.next;
    rc.next = (uint8_t)((i + 1u) % NRAMP);
    if (rc.n < NRAMP)
        rc.n++;
    rc.fg[i] = fg;
    rc.bg[i] = bg;
    v = rc.v[i];
    for (a = 0; a < 16u; a++) {
        uint32_t out = 0;
        int32_t w = cv[a];
        if (ux.mono) {
            int32_t x = bg >> 11;
            out = ux_gray((uint32_t)(x + ((((fg >> 11) - x) * w + 128) >> 8)));
        } else {
            for (k = 0; k < 3u; k++) {
                int32_t x = (bg >> SH[k]) & MK[k], y = (fg >> SH[k]) & MK[k];
                out |= (uint32_t)(x + (((y - x) * w + 128) >> 8)) << SH[k];
            }
        }
        v[a] = swap16(out);
    }
    return v;
}

static void ramp_lin(uint16_t *v, uint16_t fg, uint16_t bg)
{
    static const uint8_t SH[3] = {11, 5, 0}, MK[3] = {31, 63, 31};
    uint32_t a, k;
    if (fg == bg)
        fg = ux.bg;
    GFX_HOOK_INK(fg, bg);
    for (a = 0; a < 16u; a++) {
        uint32_t out = 0;
        int32_t w = (int32_t)a * 17;
        if (ux.mono) {
            int32_t x = bg >> 11;
            out = ux_gray((uint32_t)(x + ((((fg >> 11) - x) * w + 128) >> 8)));
        } else {
            for (k = 0; k < 3u; k++) {
                int32_t x = (bg >> SH[k]) & MK[k], y = (fg >> SH[k]) & MK[k];
                out |= (uint32_t)(x + (((y - x) * w + 128) >> 8)) << SH[k];
            }
        }
        v[a] = swap16(out);
    }
}

static void cv_alpha(int32_t x, int32_t y, uint32_t w, uint32_t h, const uint8_t *d, const uint16_t *rv)
{
    uint32_t k = 0, gx, gy;
    y += CV_OY;
    for (gy = 0; gy < h; gy++) {
        int32_t py = y + (int32_t)gy;
        uint16_t *row;
        if (py < cv_cy0 || py >= cv_cy1) {
            k += w;
            continue;
        }
        row = cv_px + (uint32_t)py * cv_w;
        for (gx = 0; gx < w; gx++, k++) {
            uint32_t v = (d[k >> 1] >> ((k & 1u) ? 0 : 4)) & 15u;
            int32_t px = x + (int32_t)gx;
            if (v && (uint32_t)px < cv_w)
                row[px] = rv[v];
        }
    }
    GFX_HOOK_PIXELS(w * h);
}

#define HC_PRE 320u
static void cv_alpha_hc(int32_t x, int32_t y, uint32_t w, uint32_t h, const uint8_t *d, const uint8_t *hc,
                        const uint16_t *rv)
{
    const uint8_t *lut = hc - HC_PRE, *ln = hc - 64;
    uint32_t gy, v = 0, run = 0, acc = 0, nb = 0;
    y += CV_OY;
    for (gy = 0; gy < h; gy++) {
        int32_t py = y + (int32_t)gy;
        uint16_t *row = py < cv_cy0 || py >= cv_cy1 ? 0 : cv_px + (uint32_t)py * cv_w;
        uint32_t gx = 0;
        while (gx < w) {
            uint32_t n;
            if (!run) {
                uint32_t e, s;
                while (nb < 16u) {
                    acc = acc << 8 | *d++;
                    nb += 8;
                }
                e = lut[(acc >> (nb - 8u)) & 255u];
                if (e) {
                    nb -= ln[e - 1u];
                    s = hc[14u + e];
                } else {
                    uint32_t code = 0, first = 0, idx = 0, len = 0;
                    for (;;) {
                        code |= (acc >> --nb) & 1u;
                        if (code - first < hc[len])
                            break;
                        idx += hc[len];
                        first = (first + hc[len]) << 1;
                        code <<= 1;
                        len++;
                    }
                    s = hc[15u + idx + code - first];
                }
                v = s & 15u;
                run = (s >> 4) + 1u;
            }
            n = run < w - gx ? run : w - gx;
            if (v && row) {
                int32_t px = cv_flip ? x + (int32_t)(w - 1u - gx) : x + (int32_t)gx, dx = cv_flip ? -1 : 1;
                uint32_t k;
                for (k = 0; k < n; k++, px += dx)
                    if ((uint32_t)px < cv_w)
                        row[px] = rv[v];
            }
            gx += n;
            run -= n;
        }
    }
    GFX_HOOK_PIXELS(w * h);
}

static void cv_pill(int32_t x, int32_t y, uint32_t w, const uint8_t *ix, const uint16_t *rv)
{
    uint32_t gx, gy;
    y += CV_OY;
    for (gx = 0; gx < w; gx++, x++) {
        const uint8_t *d = KC_COL + ix[gx] * ((KC_H + 1u) / 2u);
        if ((uint32_t)x >= cv_w)
            continue;
        for (gy = 0; gy < KC_H; gy++) {
            uint32_t v = (d[gy >> 1] >> ((gy & 1u) ? 0 : 4)) & 15u;
            int32_t py = y + (int32_t)gy;
            if (v && py >= cv_cy0 && py < cv_cy1)
                cv_px[(uint32_t)py * cv_w + (uint32_t)x] = rv[v];
        }
    }
    GFX_HOOK_PIXELS(w * KC_H);
}

static int32_t glyph_at(const aafont_t *f, uint32_t ch)
{
    uint32_t i;
    if (ch >= f->first && ch <= f->last)
        return (int32_t)(ch - f->first);
    for (i = 0; i < f->nex; i++)
        if (f->ex[i] == ch)
            return (int32_t)(f->last - f->first + 1u + i);
    return -1;
}

static uint32_t glyph(const aafont_t *f, uint32_t ch)
{
    int32_t k;
    if (ch >= 'a' && ch <= 'z' && f->last < 'a' && glyph_at(f, ch) < 0)
        ch -= 32u;
    if ((k = glyph_at(f, ch)) < 0 && (ch != (uint8_t)ELLIPSIS || (k = glyph_at(f, '.')) < 0) &&
        (k = glyph_at(f, '?')) < 0)
        k = 0;
    return (uint32_t)k << f->psh;
}

static aag_t aag(const aafont_t *f, uint32_t k)
{
    const uint8_t *r = f->g + (k >> f->psh) * (3u + (3u << f->psh)), *p = r + 3u + 3u * (k & ((1u << f->psh) - 1u));
    uint32_t a = r[0] | (uint32_t)r[1] << 8 | (uint32_t)r[2] << 16, b = p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
    aag_t g;
    g.off = (uint16_t)(b & 16383u);
    g.adv = (uint16_t)(a & 1023u);
    g.bx = (int8_t)((int32_t)(b >> 14 & 15u) - 2);
    g.by = (uint8_t)(a >> 10 & 63u);
    g.bw = (uint8_t)(b >> 18);
    g.bh = (uint8_t)(a >> 16);
    return g;
}

static int32_t kern(const aafont_t *f, uint32_t a, uint32_t b)
{
    uint32_t key = (a << 8) | b, lo = 0, hi = f->nk;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2u;
        if (f->kkey[m] == key)
            return f->kd[m];
        if (f->kkey[m] < key)
            lo = m + 1u;
        else
            hi = m;
    }
    return 0;
}

static uint32_t fold(const aafont_t *f, uint32_t c) { return c >= 'a' && c <= 'z' && f->last < 'a' && glyph_at(f, c) < 0 ? c - 32u : c; }

static int32_t text_w16(const aafont_t *f, const char *s)
{
    int32_t pen = 0;
    uint32_t prev = 0;
    for (; *s; s++) {
        uint32_t c = fold(f, (uint8_t)*s);
        if (prev)
            pen += kern(f, prev, c);
        pen += aag(f, glyph(f, c)).adv;
        prev = c;
    }
    return pen;
}

static int32_t text_w(const aafont_t *f, const char *s)
{
    int32_t pen = 0;
    uint32_t prev = 0;
    for (; *s; s++) {
        uint32_t c = fold(f, (uint8_t)*s);
        if (prev)
            pen += kern(f, prev, c);
        pen += aag(f, glyph(f, c)).adv;
        prev = c;
    }
    return (pen + 8) >> 4;
}

static const uint16_t *text_rv;
static uint8_t text_exact;
static int32_t text_trk;
static int32_t text_pen0;
static int32_t text_run(int32_t x, int32_t y, const aafont_t *f, const char *s, const uint16_t *rv, int32_t *bb)
{
    int32_t pen = text_pen0, err = 0, x0 = 0x7FFF, y0 = 0x7FFF, x1 = -0x7FFF, y1 = -0x7FFF;
    const int32_t step = 16 >> f->psh;
    uint32_t prev = 0;
    for (; *s; s++) {
        uint32_t c = fold(f, (uint8_t)*s);
        uint32_t k, phs;
        aag_t g;
        int32_t pos, d0, d1;
        if (prev)
            pen += kern(f, prev, c);
        k = glyph(f, c);
        g = aag(f, k);
        phs = f->psh && aag(f, k + 1u).off != g.off;
        if (text_exact) {
            int32_t st = phs ? step : 16, q = pen / st, rm = pen - q * st;
            if (rm * 2 > st || (rm * 2 == st && (q & 1)))
                q++;
            pos = q * st;
            if (st != 16)
                g = aag(f, k + (((uint32_t)pos >> (4u - f->psh)) & ((1u << f->psh) - 1u)));
        } else if (phs) {
            pos = pen - (pen & (step - 1));
            d0 = pos - pen - err;
            d1 = d0 + step;
            if ((d0 < 0 ? -d0 : d0) > (d1 < 0 ? -d1 : d1))
                pos += step;
            g = aag(f, k + (((uint32_t)pos >> (4u - f->psh)) & ((1u << f->psh) - 1u)));
        } else {
            pos = (pen + 8) & ~15;
        }
        err = pos - pen;
        if (g.bw) {
            int32_t gx = x + (pos >> 4) + g.bx, gy = y + g.by;
            if (!rv)
                ;
            else if (f->hc)
                cv_alpha_hc(gx, gy, g.bw, g.bh, f->data + g.off, f->hc, rv);
            else
                cv_alpha(gx, gy, g.bw, g.bh, f->data + g.off, rv);
            if (gx < x0) x0 = gx;
            if (gx + g.bw > x1) x1 = gx + g.bw;
            if (GFX_HOOKS && gy < y0) y0 = gy;
            if (GFX_HOOKS && gy + g.bh > y1) y1 = gy + g.bh;
        }
        pen += g.adv + text_trk;
        prev = c;
    }
    bb[0] = x0;
    bb[2] = x1;
    if (GFX_HOOKS) {
        bb[1] = y0;
        bb[3] = y1;
    }
    return pen;
}
static int32_t cv_text_flags(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg,
                             uint32_t flags)
{
    int32_t b[4], pen = text_run(x, y, f, s, text_rv ? text_rv : ramp(fg, bg), b);
    if (GFX_HOOKS && b[2] > b[0]) {
        int32_t y0 = b[1], y1 = b[3];
        if (b[0] < 0 || b[2] > (int32_t)cv_w || y0 + cv_oy < cv_cy0 || y1 + cv_oy > cv_cy1)
            flags |= 2u;
        if (cv_scroll) {
            flags |= 32u;
            if (y0 + cv_oy < cv_cy0) y0 = cv_cy0 - cv_oy;
            if (y1 + cv_oy > cv_cy1) y1 = cv_cy1 - cv_oy;
        }
        GFX_HOOK_PEN(y, f);
        GFX_HOOK_TEXT(b[0], y0 + cv_oy, b[2], y1 + cv_oy, s, flags);
    }
    (void)flags;
    return x + ((pen + 8) >> 4);
}
static char *gfx_said;
static uint32_t gfx_said_max;
static uint8_t gfx_said_glue;
static void gfx_said_add(const char *s)
{
    uint32_t n = 0;
    while (gfx_said[n])
        n++;
    if (n && !gfx_said_glue && gfx_said[n - 1u] != ':' && gfx_said[n - 1u] != ',' && n + 2u < gfx_said_max)
        gfx_said[n++] = '.';
    if (n && n + 1u < gfx_said_max)
        gfx_said[n++] = ' ';
    gfx_said_glue = 0;
    while (*s && n + 1u < gfx_said_max)
        gfx_said[n++] = *s++;
    gfx_said[n] = 0;
}
static int32_t cv_text_on(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    if (gfx_said)
        gfx_said_add(s);
    return cv_text_flags(x, y, f, s, fg, bg, 0);
}
static int32_t cv_text_x16(int32_t x16, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    int32_t r;
    uint16_t v[16];
    ramp_lin(v, fg, bg);
    text_rv = v;
    text_pen0 = x16 & 15;
    text_exact = 1;
    r = cv_text_flags(x16 >> 4, y, f, s, fg, bg, 0);
    text_exact = 0;
    text_pen0 = 0;
    text_rv = 0;
    return r;
}
static int32_t cv_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg)
{
    return cv_text_flags(x, y, f, s, fg, cv_bg, 0);
}
static int32_t cv_text_grad(int32_t x, int32_t y, const aafont_t *f, const char *s, int32_t x0)
{
    char pre[48], ch[2] = {0, 0};
    uint32_t i;
    if (ux.bw)
        return cv_text(x, y, f, s, ux.text);
    for (i = 0; s[i] && i + 1u < sizeof pre; i++) {
        int32_t px;
        pre[i] = s[i];
        pre[i + 1u] = 0;
        ch[0] = s[i];
        px = x + text_w(f, pre) - text_w(f, ch);
        cv_text(px, y, f, ch, grad_col(x0 + (px - x) + text_w(f, ch) / 2));
    }
    return x + text_w(f, s);
}
#define POLICE_TITLE_PLAIN 1
static int32_t cv_text_title(int32_t x, int32_t y, const aafont_t *f, const char *s, int32_t x0)
{
    if (POLICE_TITLE_PLAIN && str_eq(UI_PALETTES[ux.pal % NPALETTES].name, "POLICE"))
        return cv_text(x, y, f, s, ux.text);
    return cv_text_grad(x, y, f, s, x0);
}
static void cv_rect_grad(int32_t x, int32_t y, int32_t w, int32_t h, int32_t x0)
{
    int32_t i, n;
    for (i = 0; i < w; i += 6) {
        n = w - i < 6 ? w - i : 6;
        cv_rect(x + i, y, n, h, grad_col(x0 + i + n / 2));
    }
}
static int32_t cv_text_r(int32_t xr, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    int32_t w = text_w(f, s);
    cv_text_on(xr - w, y, f, s, fg, bg);
    return xr - w;
}

static void text_ink(const aafont_t *f, const char *s, int32_t *b) { text_run(0, 0, f, s, 0, b); }
#define HALF_UP(v) ((v) >> 1)
#define CAP_IN(F, h) (HALF_UP((h) - AF_##F##_CAP_H) - AF_##F##_CAP_Y)
static int32_t ink_in(const aafont_t *f, const char *s, int32_t w)
{
    int32_t b[4];
    text_ink(f, s, b);
    return HALF_UP(w - (b[2] - b[0])) - b[0];
}
static int32_t cv_text_in(int32_t x0, int32_t y, int32_t w, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    return cv_text_on(x0 + ink_in(f, s, w), y, f, s, fg, bg);
}

static int text_fit(char *d, uint32_t n, const char *s, const aafont_t *f, int32_t maxw)
{
    uint32_t k = 0;
    while (s[k] && k + 1u < n) {
        d[k] = s[k];
        k++;
    }
    d[k] = 0;
    if (!s[k] && text_w(f, d) <= maxw)
        return 0;
    if (k + 2u > n)
        k = n - 2u;
    for (;;) {
        while (k && d[k - 1u] == ' ')
            k--;
        d[k] = ELLIPSIS;
        d[k + 1u] = 0;
        if (!k || text_w(f, d) <= maxw)
            return 1;
        k--;
    }
}
static int32_t cv_text_fit(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg,
                           int32_t maxw)
{
    char b[48];
    int cut = text_fit(b, sizeof b, s, f, maxw);
    return cv_text_flags(x, y, f, b, fg, bg, cut ? 1u : 0u);
}
static int32_t cv_free_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg,
                            int32_t maxw)
{
    char b[48];
    int cut = text_fit(b, sizeof b, s, f, maxw);
    return cv_text_flags(x, y, f, b, fg, bg, cut ? 9u : 8u);
}

#define NKRAMP 4u
static struct {
    uint16_t key[NKRAMP][3], v[NKRAMP][16];
    uint32_t gen;
    uint8_t next, n;
} kr __attribute__((section(".pool")));
static const uint16_t *kc_ramp(uint16_t under, uint16_t fill, uint16_t ink)
{
    uint32_t i, a;
    uint16_t *v;
    if (ink == fill)
        ink = ux.bg;
    GFX_HOOK_INK(ink, fill);
    if (kr.gen != ux.gen) {
        kr.gen = ux.gen;
        kr.n = kr.next = 0;
    }
    for (i = 0; i < kr.n; i++)
        if (kr.key[i][0] == under && kr.key[i][1] == fill && kr.key[i][2] == ink)
            return kr.v[i];
    i = kr.next;
    kr.next = (uint8_t)((i + 1u) % NKRAMP);
    if (kr.n < NKRAMP)
        kr.n++;
    kr.key[i][0] = under;
    kr.key[i][1] = fill;
    kr.key[i][2] = ink;
    v = kr.v[i];
    v[0] = swap16(under);
    for (a = 1; a < 16u; a++) {
        int32_t p = a < 5u ? (int32_t)a * 20 : (int32_t)(a - 5u) * 10;
        v[a] = swap16(a < 5u ? ux_mix(under, fill, p) : ux_mix(fill, ink, p));
    }
    return v;
}
#define KC_IS_KNOB(id) ((id) >= KC_K1 && (id) <= KC_K4)
static int32_t kc_w(uint32_t id) { return KC_IS_KNOB(id) ? 12 : id < KC_COUNT ? KC[id].w : 0; }
static int32_t cv_keycap(int32_t x, int32_t y, uint32_t id, uint16_t fill, uint16_t ink, uint16_t under)
{
    const kc_t *k = &KC[id < KC_COUNT ? id : 0u];
    const uint16_t *rv;
    char *said = gfx_said;
    if (said) {
        static const char *const KNOB_SAID[4] = {"KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
        gfx_said_add(KC_IS_KNOB(id) ? KNOB_SAID[id - KC_K1] : k->label);
        gfx_said_glue = 1;
        gfx_said = 0;
    }
    if (KC_IS_KNOB(id)) {
        char d[2] = {(char)('1' + (id - KC_K1)), 0};
        y += (KC_H - 11) / 2;
        cv_rrect(x, y, 11, 11, 5, T_TEXT, under);
        cv_text_in(x, y + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, d, T_BG, T_TEXT);
        gfx_said = said;
        return x + 12;
    }
    rv = kc_ramp(under, fill, ink);
    cv_pill(x, y, k->w, KC_IX + k->off, rv);
    if (x < 0 || x + k->w > (int32_t)cv_w || y + cv_oy < 0 || y + KC_H + cv_oy > (int32_t)cv_h)
        GFX_HOOK_TEXT(x, y + cv_oy, x + k->w, y + KC_H + cv_oy, k->label, 6u);
    else
        GFX_HOOK_TEXT(x, y + cv_oy, x + k->w, y + KC_H + cv_oy, k->label, 4u);
    gfx_said = said;
    return x + k->w;
}

#define KH_GAP 4
static int32_t kh_w(uint32_t id, const char *act) { return kc_w(id) + (act && act[0] ? KH_GAP + text_w(&AF_S, act) : 0); }
static int32_t kh_ink(uint32_t id, const char *act)
{
    int32_t b[4];
    if (!act || !act[0])
        return kc_w(id);
    text_ink(&AF_S, act, b);
    return kc_w(id) + KH_GAP + b[2];
}
static int32_t cv_key_hint(int32_t x, int32_t y, uint32_t id, const char *act, int on, uint16_t under)
{
    x = cv_keycap(x, y, id, on ? T_KEY : T_DIM, T_KINK, under);
    if (act && act[0]) {
        GFX_HOOK_ALIGN(0, y, 0, y + KC_H, AL_V | AL_PASS, "key hint word on its keycap's line");
        x = cv_text_on(x + KH_GAP, y - 3, &AF_S, act, on ? T_TEXT : T_DIM, under);
    }
    return x;
}
typedef struct { uint8_t key; const char *act; } khint_t;
static void cv_key_row(int32_t x0, int32_t x1, int32_t y, const khint_t *h, uint32_t n, uint32_t on, uint16_t under)
{
    uint32_t i, words = n;
    int32_t w, gap, x = x0;
    for (;;) {
        w = 0;
        for (i = 0; i < n; i++)
            w += kh_w(h[i].key, i < words ? h[i].act : 0);
        if (w + 6 * (int32_t)(n - 1u) <= x1 - x0 || !words)
            break;
        words--;
    }
    gap = n > 1u ? (x1 - x0 - w) / (int32_t)(n - 1u) : 0;
    for (i = 0; i < n; i++) {
        if (n > 1u && i + 1u == n)
            x = x1 - kh_w(h[i].key, i < words ? h[i].act : 0);
        x = cv_key_hint(x, y, h[i].key, i < words ? h[i].act : 0, (on >> i) & 1u, under) + gap;
    }
}

static int32_t kc_tag(const char *s, uint32_t *len)
{
    uint32_t i, n;
    if (s[0] != '[')
        return -1;
    for (n = 1; s[n] && s[n] != ']'; n++)
        if (n > 8u)
            return -1;
    if (s[n] != ']')
        return -1;
    for (i = 0; i < KC_COUNT; i++) {
        const char *l = KC[i].label;
        uint32_t k = 0;
        while (k + 1u < n && l[k] == s[k + 1u])
            k++;
        if (k + 1u == n && !l[k]) {
            *len = n + 1u;
            return (int32_t)i;
        }
    }
    return -1;
}
static int32_t cv_free_hint(int32_t x, int32_t y, const char *s, uint16_t fg, uint16_t bg, int32_t maxw)
{
    uint32_t n = 0, p;
    int32_t id = -1, x0 = x;
    for (p = 0; s[p]; p++)
        if (s[p] == '[' && (id = kc_tag(s + p, &n)) >= 0)
            break;
    if (id >= 0 && p) {
        char w[48];
        uint32_t j, e = p;
        while (e && s[e - 1u] == ' ')
            e--;
        for (j = 0; j < e && j + 1u < sizeof w; j++)
            w[j] = s[j];
        w[j] = 0;
        GFX_HOOK_ALIGN(0, y + 3, 0, y + 3 + KC_H, AL_V | AL_PASS, "free hint words on the keycap's line");
        x = cv_text_on(x, y, &AF_S, w, fg, bg) + KH_GAP;
        s += p;
    }
    if (id >= 0 && kc_w((uint32_t)id) + KH_GAP < maxw - (x - x0)) {
        x = cv_keycap(x, y + 3, (uint32_t)id, T_KEY, T_KINK, bg);
        s += n;
        if (*s != ',' && *s != '.' && *s != ':' && *s != ';')
            x += KH_GAP;
        while (*s == ' ')
            s++;
        if (!*s)
            return x - KH_GAP;
        GFX_HOOK_ALIGN(0, y + 3, 0, y + 3 + KC_H, AL_V | AL_PASS, "free hint words on the keycap's line");
    }
    return cv_free_text(x, y, &AF_S, s, fg, bg, maxw - (x - x0));
}

static void draw_text_line(uint32_t x, uint32_t y, uint32_t w, const aafont_t *f, const char *s,
                           uint16_t c, uint16_t bg, int align)
{
    int32_t tw = text_w(f, s), tx = 0;
    cv_begin(w, f->h, bg);
    if (align == 1) {
        tx = ink_in(f, s, (int32_t)w);
        GFX_HOOK_ALIGN(0, 0, (int32_t)w, 0, AL_H, "one-shot line centred");
    }
    else if (align == 2)
        tx = (int32_t)w - tw;
    cv_text(tx, 0, f, s, c);
    cv_blit(x, y);
    lcd_sync();
}
static void draw_text_box(uint32_t x, uint32_t y, uint32_t w, const aafont_t *f, const char *s,
                          uint16_t c, int align)
{
    draw_text_line(x, y, w, f, s, c, T_BG, align);
}

/* SPDX-License-Identifier: GPL-3.0-only */
#define BOX_BIG NAME
#define BOX_SMALL M
#define BOX_KEYF S
#define BOX_AF(F) BOX_AF_(F)
#define BOX_AF_(F) (&AF_##F)
#define BOX_CAP_Y(F) BOX_CAP_Y_(F)
#define BOX_CAP_Y_(F) AF_##F##_CAP_Y
#define BOX_CAP_H(F) BOX_CAP_H_(F)
#define BOX_CAP_H_(F) AF_##F##_CAP_H
#define BOX_R 4
#define BOX_FILL_PCT 13
#define BOX_FIT_PAD 2
#define BOX_KEY_X 4
#define BOX_KEY_TOP 3
#define BOX_NAME_FOOT 6

typedef struct {
    const char *name;
    char key;
    uint8_t big;
    uint8_t state;
} box_t;

static uint16_t box_colours(uint32_t st, uint16_t *ink, uint16_t *keyc)
{
    if (st == LS_HELD) {
        *ink = *keyc = T_BG;
        return T_ACCENT;
    }
    if (st == LS_WAIT) {
        *ink = *keyc = T_INK;
        return T_THEME;
    }
    *ink = st == LS_DIM ? T_DIM : T_TEXT;
    *keyc = st == LS_DIM ? T_DIM : T_ACCENT;
    return ux_mix(T_BASE, T_THEME, BOX_FILL_PCT);
}

static void box_grid(int32_t y0, uint32_t rows, uint32_t cols, int32_t pitch, int32_t h, const box_t *b)
{
    int32_t ay, ah;
    uint32_t r, c;
    area_rect(&ay, &ah);
    (void)ah;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            const box_t *e = &b[r * cols + c];
            int32_t x = UT_BOX_X0 + UT_BOX_DX * (int32_t)c, y = y0 - ay + pitch * (int32_t)r, w = UT_BOX_W, ty;
            uint16_t ink, keyc, fill = box_colours(e->state, &ink, &keyc);
            int32_t ib[4];
            int big;
            { CV_HL(x, y, w, h); cv_rrect(x, y, w, h, BOX_R, fill, T_BG); }
            if (e->key) {
                char k[2] = {e->key, 0};
                cv_text_on(x + BOX_KEY_X, y + BOX_KEY_TOP - BOX_CAP_Y(BOX_KEYF), BOX_AF(BOX_KEYF), k, keyc, fill);
            }
            if (!e->name || !*e->name)
                continue;
            big = 0;
            if (e->big) {
                text_ink(BOX_AF(BOX_BIG), e->name, ib);
                big = ib[2] - ib[0] <= w - 2 * BOX_FIT_PAD;
            }
            if (e->key) {
                ty = big ? y + h - 1 - BOX_NAME_FOOT - BOX_CAP_H(BOX_BIG) + 1 - BOX_CAP_Y(BOX_BIG)
                         : y + h - 1 - BOX_NAME_FOOT - BOX_CAP_H(BOX_SMALL) + 1 - BOX_CAP_Y(BOX_SMALL);
                GFX_HOOK_ALIGN(x, 0, x + w, 0, AL_H, "box name centred across");
            } else {
                ty = big ? y + HALF_UP(h - BOX_CAP_H(BOX_BIG)) - BOX_CAP_Y(BOX_BIG)
                         : y + HALF_UP(h - BOX_CAP_H(BOX_SMALL)) - BOX_CAP_Y(BOX_SMALL);
                GFX_HOOK_ALIGN(x, y, x + w, y + h, AL_HV, "box name centred");
            }
            cv_text_in(x, ty, w, big ? BOX_AF(BOX_BIG) : BOX_AF(BOX_SMALL), e->name, ink, fill);
        }
}

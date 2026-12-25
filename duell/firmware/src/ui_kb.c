/* SPDX-License-Identifier: GPL-3.0-only */

#define KB_GAP 2
#define KB_BLACK_PCT 60
#define KB_RADIUS 3
#define KB_BLACK_W_NUM 2
#define KB_BLACK_W_DEN 3
#define KB_WHITE_OFF T_RAISE
#define KB_BLACK_OFF T_BASE
#define KB_ROOT T_TEXT

static void kb_ring(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t ul, uint16_t ur)
{
    int32_t i, j;
    cv_rrect(x, y, w, h, r, T_BG, T_BG);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = rr_cov(r, i, j);
            cv_pset(x + i, y + h - 1 - j, a >= 16u ? T_BG : a == 0u ? ul : ux_mix(ul, T_BG, (int32_t)(a * 100u / 16u)));
            cv_pset(x + w - 1 - i, y + h - 1 - j, a >= 16u ? T_BG : a == 0u ? ur : ux_mix(ur, T_BG, (int32_t)(a * 100u / 16u)));
        }
}
static void kb_draw(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t lit, uint32_t root, uint32_t octaves, uint16_t colour)
{
    static const uint8_t WHITE_SEMI[7] = {0, 2, 4, 5, 7, 9, 11};
    static const uint8_t BLACK_AFTER[5] = {0, 1, 3, 4, 5};
    static const uint8_t BLACK_SEMI[5] = {1, 3, 6, 8, 10};
    int32_t n, i, bh, bw, pitch_n;
    if (octaves < 1u) octaves = 1u;
    if (octaves > 2u) octaves = 2u;
    CV_HL(x, y - 1, w, h + 1);
    n = (int32_t)octaves * 7;
    pitch_n = w + KB_GAP;
    bh = h * KB_BLACK_PCT / 100;
    bw = (pitch_n / n - KB_GAP) * KB_BLACK_W_NUM / KB_BLACK_W_DEN;
    for (i = 0; i < n; i++) {
        uint32_t semi = (uint32_t)WHITE_SEMI[i % 7] + 12u * (uint32_t)(i / 7);
        int32_t x0 = x + i * pitch_n / n, x1 = x + (i + 1) * pitch_n / n - KB_GAP;
        uint16_t col = semi == root ? (uint16_t)KB_ROOT : ((lit >> semi) & 1u) ? colour : (uint16_t)KB_WHITE_OFF;
        cv_rrect(x0, y, x1 - x0, h, KB_RADIUS, col, T_BG);
    }
    for (i = 0; i < (int32_t)octaves * 5; i++) {
        uint32_t semi = (uint32_t)BLACK_SEMI[i % 5] + 12u * (uint32_t)(i / 5);
        int32_t wi = (int32_t)BLACK_AFTER[i % 5] + 7 * (i / 5);
        int32_t cx = x + (wi + 1) * pitch_n / n - KB_GAP / 2;
        int32_t bx = cx - bw / 2;
        uint16_t col = semi == root ? (uint16_t)KB_ROOT : ((lit >> semi) & 1u) ? colour : (uint16_t)KB_BLACK_OFF;
        {
            uint32_t sl = (uint32_t)WHITE_SEMI[wi % 7] + 12u * (uint32_t)(wi / 7), sr = (uint32_t)WHITE_SEMI[(wi + 1) % 7] + 12u * (uint32_t)((wi + 1) / 7);
            uint16_t cl = sl == root ? (uint16_t)KB_ROOT : ((lit >> sl) & 1u) ? colour : (uint16_t)KB_WHITE_OFF;
            uint16_t cr = sr == root ? (uint16_t)KB_ROOT : ((lit >> sr) & 1u) ? colour : (uint16_t)KB_WHITE_OFF;
            kb_ring(bx - 1, y - 1, bw + 2, bh + 2, KB_RADIUS + 1, cl, cr);
        }
        cv_rrect(bx, y, bw, bh, KB_RADIUS, col, T_BG);
    }
}

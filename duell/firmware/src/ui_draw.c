/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "ui_tokens.h"
static void draw_menu(void);
static int name_on(void);
static int32_t morph_pending(uint32_t g);
static void name_draw(void);
static int guide_seen(void);
static void guide_open(uint32_t from_menu);
static void guide_draw(void);
static int32_t guide_wrap(int32_t x, int32_t y, int32_t w, const aafont_t *f, const char *s, uint16_t fg, int32_t p);
#if DUELL_TEST_MODE
static uint32_t test_slot(void);
#endif

#define COL_W CARD_W
#define COL_H CARD_H

static int32_t batt_level(void)
{
    return song.batt_raw >= 591 ? 3 : song.batt_raw >= 561 ? 2 : song.batt_raw >= 531 ? 1 : 0;
}
static int32_t batt_shown(void)
{
    if (usb.config && !usb.suspended)
        return 4;
    return batt_level();
}

#define FT_GAP UT_FOOT_WORD_GAP
static int32_t foot_rec_dot(int32_t right16)
{
    if (!song.rec)
        return 0;
    return (right16 - UT_FOOT_REC_GAP * 16 - text_w16(&AF_S, "REC") - UT_REC_DOT_DX * 16) >> 4;
}
static void foot_rec_mark(int32_t right16)
{
    int32_t rx16, dx, dy = UT_FOOT_BASE - UT_REC_DOT_DY - Y_FOOT;
    if (!song.rec)
        return;
    rx16 = right16 - UT_FOOT_REC_GAP * 16 - text_w16(&AF_S, "REC");
    dx = foot_rec_dot(right16);
    GFX_HOOK_ALIGN(0, dy, 0, dy + UT_REC_DOT, AL_V, "footer REC mark on the names' line");
    cv_text_x16(rx16, UT_FOOT_BASE - Y_FOOT - AF_S_CAP_Y - AF_S_CAP_H + 1, &AF_S, "REC", T_REC, T_BG);
    cv_rrect(dx, dy, UT_REC_DOT, UT_REC_DOT, UT_REC_DOT / 2, T_REC, T_BG);
    if (!((song.rec >> song.sel) & 1u))
        cv_rrect(dx + 2, dy + 2, UT_REC_DOT - 4, UT_REC_DOT - 4, UT_REC_DOT / 2 - 2, T_BG, T_REC);
}

static const uint8_t BAT_OUT[68] = {175, 255, 255, 255, 255, 255, 160, 15, 0, 0, 0, 0, 0, 15, 0, 240, 0, 0, 0, 0, 0, 240, 15, 0, 0, 0, 0, 0, 15, 204, 240, 0, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0, 0, 15, 255, 240, 0, 0, 0, 0, 0, 252, 207, 0, 0, 0, 0, 0, 15, 0, 175, 255, 255, 255, 255, 255, 160, 0};
static const uint8_t BAT_BOLT[68] = {175, 255, 255, 255, 255, 255, 160, 15, 0, 0, 0, 255, 0, 15, 0, 240, 0, 0, 255, 0, 0, 240, 15, 0, 0, 255, 0, 0, 15, 204, 240, 0, 255, 255, 240, 0, 255, 255, 0, 0, 15, 240, 0, 15, 255, 240, 0, 15, 240, 0, 0, 252, 207, 0, 15, 240, 0, 0, 15, 0, 175, 255, 255, 255, 255, 255, 160, 0};
static void draw_battery(void)
{
    int32_t lvl = batt_shown(), x = UT_BAT_X, y = UT_BAT_Y - Y_FOOT;
    uint16_t rv[16];
    ramp_lin(rv, T_MID, T_BG);
    if (lvl >= 4) {
        cv_alpha(x, y, UT_BAT_W, UT_BAT_H, BAT_BOLT, rv);
        return;
    }
    cv_alpha(x, y, UT_BAT_W, UT_BAT_H, BAT_OUT, rv);
    if (lvl >= 1)
        cv_rect(x + UT_BAT_FX, y + UT_BAT_FY, lvl >= 3 ? UT_BAT_FW : lvl * (UT_BAT_FW / 3), UT_BAT_FH, lvl == 1 ? T_ACCENT : T_MID);
}

#define HEAD_CPU_X 215
#define HEAD_CPU_Y 33
#define HEAD_CPU_W 22
#define HEAD_CPU_H 5
#define CPU_BAR_WIN_MS 1000u
#define CPU_BAR_STALE_MS 4000u
#define CPU_BAR_WARN 70u
#define CPU_BAR_HOT 85u
#define CPU_BAR_STEPS 8u
static uint16_t cpu_col(uint32_t lvl, uint16_t bg);
static struct { uint32_t t, n0, sum0, miss0; uint8_t ok, step, lvl; } cpub;
static void cpu_bar_set(uint32_t pct, uint32_t flash)
{
    cpub.step = (uint8_t)(flash || pct >= 100u ? CPU_BAR_STEPS : (pct * CPU_BAR_STEPS + 99u) / 100u);
    cpub.lvl = (uint8_t)(flash || pct >= CPU_BAR_HOT ? 2u : pct >= CPU_BAR_WARN ? 1u : 0u);
}
static void cpu_bar_poll(void)
{
    uint32_t dt = fm1_ms - cpub.t, n, sum, miss;
    if (cpub.ok && dt < CPU_BAR_WIN_MS)
        return;
    do {
        n = cpu_n;
        sum = cpu_sum;
        miss = cpu_miss;
    } while (n != cpu_n);
    if (cpub.ok && dt < CPU_BAR_STALE_MS && n != cpub.n0)
        cpu_bar_set((sum - cpub.sum0) * 100u / ((n - cpub.n0) * CPU_BUDGET_US), miss != cpub.miss0);
    cpub.t = fm1_ms;
    cpub.n0 = n;
    cpub.sum0 = sum;
    cpub.miss0 = miss;
    cpub.ok = 1;
}

#define ROLL_FRAMES 9u
#define ROLL_SNAP 3u
#define ROLL_BPM 4u
#define ROLL_Y 18
#define ROLL_H 18
static const uint8_t ROLL_EASE[17] = {0, 45, 84, 118, 147, 172, 193, 210, 223, 234, 242, 247, 251, 253, 254, 255, 255};

static int roll_digit(char c) { return c >= '0' && c <= '9'; }
static int roll_dir(const char *a, const char *b)
{
    uint32_t i;
    int d = 0, neg = 0;
    for (i = 0; a[i] || b[i]; i++) {
        if (i + 1u >= sizeof ui.roll[0].from || roll_digit(a[i]) != roll_digit(b[i]))
            return 0;
        if (!roll_digit(a[i]) && (a[i] != b[i] || (a[i] != '-' && a[i] != '+' && a[i] != '.')))
            return 0;
        neg |= a[i] == '-';
        if (!d && a[i] != b[i])
            d = b[i] > a[i] ? 1 : -1;
    }
    return neg ? -d : d;
}
static void roll_note(uint32_t k, const char *a, const char *b, int snap)
{
    uint32_t el = (uint8_t)(ui.frame - ui.roll[k].t0);
    int d = roll_dir(a, b);
    ui.roll[k].t0 = (uint8_t)ui.frame;
    ui.roll[k].from[0] = 0;
    if (snap || !d || el < ROLL_SNAP || (ui_prefs & PREF_ANIM_OFF))
        return;
    str_cpy(ui.roll[k].from, a, sizeof ui.roll[k].from);
    ui.roll[k].dir = (int8_t)d;
}
static int32_t roll_text(uint32_t k, int32_t x, int32_t y, const char *s, uint16_t fg)
{
    const aafont_t *f = &AF_M;
    uint32_t e = (uint8_t)(ui.frame - ui.roll[k].t0) + 1u, i, p = 0;
    const char *a = ui.roll[k].from;
    int32_t cy = k < ROLL_BPM ? ROLL_Y : 0, h = k < ROLL_BPM ? ROLL_H : H_HEAD;
    uint16_t bg = T_BG;
    char t[8], ch[2] = {0, 0};
    if (e >= ROLL_FRAMES)
        ui.roll[k].from[0] = 0;
    if (!a[0])
        return cv_text_on(x, y, f, s, fg, bg);
    str_cpy(t, s, sizeof t);
    for (i = 0; s[i]; i++)
        p += (uint32_t)roll_digit(s[i]);
    cv_cy0 = (int16_t)(cy + CV_OY);
    cv_cy1 = (int16_t)(cy + CV_OY + h);
    cv_scroll = 1;
    for (i = 0; s[i]; i++) {
        int32_t px, ny = y;
        t[i] = 0;
        px = x + text_w(f, t);
        t[i] = s[i];
        p -= (uint32_t)roll_digit(s[i]);
        if (s[i] != a[i]) {
            int32_t o = 0, dir = ui.roll[k].dir;
            if (e > p)
                o = (int32_t)((ROLL_EASE[((e - p) * 32u / (ROLL_FRAMES - p) + 1u) >> 1] * (uint32_t)h + 128u) >> 8);
            ch[0] = a[i];
            cv_text_on(px, y - dir * o, f, ch, fg, bg);
            ny = y + dir * (h - o);
        }
        ch[0] = s[i];
        cv_text_on(px, ny, f, ch, fg, bg);
    }
    cv_cy0 = 0;
    cv_cy1 = (int16_t)cv_h;
    cv_scroll = 0;
    return x + text_w(f, s);
}

static uint32_t oct_show_t0;
static uint32_t oct_press_t0;
static uint8_t oct_pend, oct_mod;
static int oct_show_on(void)
{
    return oct_show_t0 && (uint32_t)(fm1_ms - oct_show_t0) < 1500u && !ui.menu && !ui.guide && !ui.uboot && !ui.confirm && !name_on() && !seq_counting();
}
#define HEAD_SY CAP_IN(S, H_HEAD)
#define HEAD_MY (CAP_IN(M, H_HEAD) - 2)
#define HEAD_TRK_X 3
#define HEAD_LEFT_R 32
#define HEAD_BAT_X 214
#define HEAD_GRP_R 208
#define HEAD_MSG_W 150
#define HEAD_ROOM_R 212
static int32_t head_hint_w(const char *s, int32_t maxw)
{
    uint32_t n, i;
    int32_t id = kc_tag(s, &n), w = 0;
    char b[48];
    for (i = 0; id < 0 && i < 7u && s[i] && s[i] != ' '; i++)
        ;
    if (id < 0 && i && s[i] == ' ' && (id = kc_tag(s + i + 1u, &n)) >= 0) {
        char wd[8] = {0};
        uint32_t j;
        for (j = 0; j < i; j++)
            wd[j] = s[j];
        w = text_w(&AF_S, wd) + KH_GAP;
        s += i + 1u;
    }
    if (id >= 0 && kc_w((uint32_t)id) + KH_GAP < maxw - w) {
        w += kc_w((uint32_t)id) + KH_GAP;
        s += n;
        while (*s == ' ')
            s++;
        if (!*s)
            return w - KH_GAP;
    }
    text_fit(b, sizeof b, s, &AF_S, maxw - w);
    return w + text_w(&AF_S, b);
}
static int head_is_hint(const char *s)
{
    uint32_t n, i;
    if (kc_tag(s, &n) >= 0)
        return 1;
    for (i = 0; i < 7u && s[i] && s[i] != ' '; i++)
        ;
    return i && s[i] == ' ' && kc_tag(s + i + 1u, &n) >= 0;
}
static void head_msg(int32_t x, int32_t maxw)
{
    const char *m = ui.msg_t ? ui.msg : layer_head();
    int lock = !ui.msg_t && layer_locked();
    int icon = m[0] == MSG_NOFILE[0], quick = !ui.msg_t && ui.layer;
    int32_t qb[4] = {0, 0, 0, 0};
    uint16_t ink = T_TEXT;
    int32_t lw = lock ? 15 : 0, iw = icon ? 16 + KH_GAP : 0;
    int big;
    (void)qb;
    big = !head_is_hint(m + icon) && text_w(&AF_M, m + icon) <= maxw - lw - iw;
    if (x < 0)
        x = 120 - HALF_UP(iw + (big ? text_w(&AF_M, m + icon) : head_hint_w(m + icon, maxw - lw - iw)) + lw);
    if (icon)
        (void)x;

    if (!big && !icon && !lock && !head_is_hint(m) && text_w(&AF_S, m) > maxw) {
        char l1[40], l2[40];
        uint32_t n = str_len(m), cut = 0, i;
        for (i = 1; i < n && i + 1u < sizeof l1; i++) {
            char t[40];
            uint32_t j;
            for (j = 0; j < i; j++)
                t[j] = m[j];
            t[i] = 0;
            if (text_w(&AF_S, t) > maxw)
                break;
            if (m[i] == ' ')
                cut = i;
        }
        if (!cut)
            cut = i - 1u;
        for (i = 0; i < cut; i++)
            l1[i] = m[i];
        l1[cut] = 0;
        str_cpy(l2, m + cut + (m[cut] == ' ' ? 1u : 0u), sizeof l2);
        {
            int32_t cx = 120 - HALF_UP(text_w(&AF_S, l1)), c2 = 120 - HALF_UP(text_w(&AF_S, l2));
            GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V | AL_N(2), "header message in two lines");
            cv_text(cx, -4, &AF_S, l1, ink);
            cv_free_text(c2, 8, &AF_S, l2, ink, T_BG, maxw);
        }
        return;
    }
    if (big) {
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_MY, &AF_M, m + icon, ink);
    } else if (quick) {
        x = cv_free_text(x, HEAD_SY, &AF_S, m, ink, T_BG, maxw - lw - iw);
    } else {
        x = cv_free_hint(x, HEAD_SY, m + icon, T_TEXT, T_BG, maxw - lw - iw);
    }
    if (lock)
        cv_icon_mid(x + 6, H_HEAD / 2, 16, ICON_X_LOCK, T_THEME, T_BG);
}
static void nm_title(char *b);
static void head_page_title(char *tb, uint32_t *pi)
{
    char nm[28], ct[8];
    *pi = ICON_NONE;
    if (oct_show_on()) {
        str_cpy(tb, "OCTAVE", 24);
    } else if (ui.uboot) {
        str_cpy(tb, "UPDATE MODE", 24);
    } else if (ui.guide) {
        uint32_t pg = ui.guide, ask = pg >= 1u && pg <= 3u;
        str_cpy(tb, ask && !ui.guide_menu ? "SETUP" : "GUIDE", 24);
    } else if (seq_counting() && !ui.confirm && !name_on()) {
        str_cpy(tb, "COUNT-IN", 24);
    } else if (ui.confirm) {
        str_cpy(tb, "CONFIRM", 24);
    } else if (name_on()) {
        nm_title(tb);
    } else {
        int roll = page_parts(nm, ct);
        str_cpy(tb, roll ? "SEQUENCER" : nm, 40);
#if SMK_SCREEN
        if (grid_on == SMK_GRID && cur_page()->scope == SC_ENGINE && cur_page()->graph != GR_ENGINE)
            str_cpy(tb, title_shown(cur_page()->title), 24);
#endif
        *pi = page_icon(cur_page());
    }
}
#define HEAD_AB_X (HEAD_TRK_X + (int32_t)NSHOWN * 15)
#define HEAD_AB_W 15
static int head_ab_on(void)
{
    const page_t *pg = cur_page();
#ifdef DUELL_TEST_NO_AB
    return 0;
#endif
    if (ui.menu || ui.confirm || ui.uboot || ui.guide || name_on() || seq_counting())
        return 0;
    if (ui.layer)
        return ui.layer == LAYER_EDIT || ui.layer == LAYER_LFO || ui.layer == LAYER_ENV || ui.layer == LAYER_ARP ? morph_view_on(song.sel) : 0;
    if (page_global(pg) || (pg->scope != SC_TRACK && pg->scope != SC_ENGINE) || PG_SAVE(pg) || pg->fam == FAM_HOME)
        return 0;
    if (pg->graph == GR_BROWSE || pg->graph == GR_PATS || pg->graph == GR_TOOLS || pg->graph == GR_EVENTS || pg->graph == GR_SLOTS)
        return 0;
    return morph_view_on(song.sel);
}
static uint32_t head_ab_b(void) { return morph_fader_of(song.sel) >= 127u; }
static void head_ab(int32_t x)
{
    uint32_t b = head_ab_b();
    cv_trk_r(x, H_HEAD / 2 - 7, 14, b ? 'B' - '1' : 'A' - '1', T_PEND(song.sel, b), T_BG, ux.bw && song.sel == 1u);
}
static uint32_t badge_lit(void)
{
    uint32_t lit = 1u << song.sel;
    const page_t *pg = cur_page();
#if SMK_SCREEN
    {
        uint32_t m = (1u << NSHOWN) - 1u;
#if BOARD_SMK37
        if (smk_kp)
            m = 1u << ((smk_kp - 1u) & 1u);
#endif
        (void)pg;
        return m;
    }
#endif
    if (ui.layer)
        return ui.layer == LAYER_GLO ? (1u << NSHOWN) - 1u : ui.layer == LAYER_MACRO ? lit | morph_mask(song.sel) : lit;    
    if (page_global(pg) || pg->scope == SC_MODE)
        return (1u << NSHOWN) - 1u;
    if ((pg->graph == GR_MORPH || pg->scope == SC_TEST || pg->scope == SC_PERF || pg->scope == SC_MACRO))
        lit |= morph_mask(song.sel);
    return lit;
}

#define HEAD_NOTES_GAP 6
#define HEAD_NOTES_RISE_MS 500u
static uint8_t hn_shown[2];
static uint32_t hn_low_t[2];
static uint32_t head_notes(uint8_t *n)
{
    uint32_t p, k, v[2];
    if (!notes_show_on())
        return 0;
    for (p = 0; p < 2u; p++) {
        uint32_t held = 0, lim = trk[p].p[P_MUTE] ? 0u : duell_mode_req == DM_LAYER ? trk_nkeys_both() : trk_nvoice(&trk[p]);
        for (k = 0; k < NVOICE; k++)
            held += trk[p].v[k].active && trk[p].v[k].gate && trk[p].v[k].stage != 4u;
        v[p] = lim > held ? lim - held : 0u;
        if (v[p] <= hn_shown[p]) {
            hn_shown[p] = (uint8_t)v[p];
            hn_low_t[p] = fm1_ms;
        } else if (fm1_ms - hn_low_t[p] >= HEAD_NOTES_RISE_MS)
            hn_shown[p] = (uint8_t)v[p];
        v[p] = hn_shown[p];
    }
    if (duell_mode_req == DM_SPLIT || UT_CAP_VOICES_OWN) {
        n[0] = (uint8_t)v[0];
        n[1] = (uint8_t)v[1];
        return 2;
    }
    n[0] = (uint8_t)v[song.sel & 1u];
    return 1;
}
static char head_mode_ch(uint32_t p)
{
    switch (trk[p & 1u].p[P_VOICE]) {
    case V_MONO: return 'M';
    case V_LEGATO: return 'L';
    default: return 0;
    }
}
static uint32_t head_notes_cpu(uint32_t p)
{
    return !trk[p].p[P_MUTE] && bnotes[p] && bnotes[p] < trk_nvoice_eng(&trk[p]) && part_notes_reason((int)p) != NR_NONE;
}
static uint32_t head_notes_sig(void)
{
    uint8_t n[2];
    uint32_t c = head_notes(n), s = c * 977u;
    if (c)
        s += n[0] * 31u + (c == 2u ? n[1] * 1009u : 0u) + (bnotes[0] < trk_nvoice_eng(&trk[0]) ? 5u : 0u) + (bnotes[1] < trk_nvoice_eng(&trk[1]) ? 7u : 0u);
    return s;
}
static int32_t head_notes_w(void)
{
    uint8_t n[2];
    uint32_t c = head_notes(n), i;
    int32_t w = 0;
    char b[8];
    for (i = 0; i < c; i++) {
        b[0] = 0;
        fmt_int(b, n[i]);
        w += text_w(&AF_S, b) + (i ? HEAD_NOTES_GAP : 0);
    }
    return w ? w + 1 : 0;
}
static void head_notes_draw(int32_t x)
{
    uint8_t n[2];
    uint32_t c = head_notes(n), i;
    for (i = 0; i < c; i++) {
        char b[8];
        uint32_t hot = n[i] == 0u || (c == 2u ? head_notes_cpu(i) : head_notes_cpu(song.sel & 1u));
        b[0] = 0;
        fmt_int(b, n[i]);
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_SY, &AF_S, b, hot ? T_ACCENT : T_THEME) + HEAD_NOTES_GAP;
    }
}

#define CAP_X UT_CAP_X
#define CAP_Y UT_CAP_Y
#define CAP_H UT_CAP_H
#define CAP_NUM_W UT_CAP_NUM
#define CAP_LET_W UT_CAP_LET
#define CAP_VOI_W (UT_CAP_DIV + UT_CAP_VOI + 1)
#define CAP_W UT_CAP_W
#define HEAD_TITLE_L (CAP_X + CAP_W + 4)
#define HEAD_TITLE_R (240 - CAP_X - CAP_W - 4)
static int screen_global(void)
{
    const page_t *pg = cur_page();
    if (ui.menu || ui.guide || ui.uboot)
        return 1;
    if (name_on())
        return 0;
    if (ui.layer || ui.perf)
        return 0;
    return page_global(pg) || pg->scope == SC_MODE;
}
static void head_cell_text(int32_t x16, int32_t cw, const char *s, uint16_t fg, uint16_t bg)
{
    int32_t y = UT_CAP_BASE - AF_S_CAP_Y - AF_S_CAP_H + 1 - Y_HEAD;
    GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
    if (s[0] >= '0' && s[0] <= '9' && s[1] >= '0' && s[1] <= '9' && !s[2]) {
        char d[2] = {0, 0};
        const aag_t g0 = aag(&AF_S, glyph(&AF_S, (uint32_t)(uint8_t)s[0])), g1 = aag(&AF_S, glyph(&AF_S, (uint32_t)(uint8_t)s[1]));
        int32_t a0, l16, r16, p16;
        d[0] = s[0];
        a0 = text_w16(&AF_S, d);
        l16 = g0.bx * 16;
        r16 = a0 - UT_CAP_TIGHT16 + (g1.bx + g1.bw) * 16;
        p16 = x16 + (cw * 16 - (r16 - l16)) / 2 - l16;
        cv_text_x16(p16, y, &AF_S, d, fg, bg);
        d[0] = s[1];
        cv_text_x16(p16 + a0 - UT_CAP_TIGHT16, y, &AF_S, d, fg, bg);
        return;
    }
    cv_text_x16(x16 + (cw * 16 - text_w16(&AF_S, s)) / 2, y, &AF_S, s, fg, bg);
}
static void head_capsule(int32_t x, uint32_t k, uint32_t lit, uint32_t b, int32_t voices, uint32_t hot)
{
    uint16_t pc = lit ? T_PTHEME(k) : T_DIM, cell = lit ? ux_mix(T_BG, pc, UT_CAP_DIM_PCT) : ux_mix(T_BG, T_TEXT, UT_CAP_OFF_PCT);
    char n[8];
    (void)hot;
    cv_rrect(x, UT_CAP_Y, UT_CAP_W, UT_CAP_H, UT_CAP_R, pc, T_BG);
    cv_rrect(x + UT_CAP_NUM, UT_CAP_Y + 1, UT_CAP_W - UT_CAP_NUM - 1, UT_CAP_H - 2, UT_CAP_R - 1, cell, pc);
    cv_rect(x + UT_CAP_NUM, UT_CAP_Y + 1, 4, UT_CAP_H - 2, cell);
    if (UT_CAP_DIV)
        cv_rect(x + UT_CAP_NUM + UT_CAP_LET, UT_CAP_Y + 1, 1, UT_CAP_H - 2, pc);
    n[0] = (char)('1' + k);
    n[1] = 0;
    head_cell_text(x * 16 + (k ? UT_CAP_P2_DX * 16 : 0), UT_CAP_NUM, n, ux_cr(T_TEXT, pc) >= 300u ? T_TEXT : ux_cr(T_BG, pc) >= ux_cr(T_TEXT, pc) ? T_BG : T_TEXT, pc);
    n[0] = b ? 'B' : 'A';
    head_cell_text((x + UT_CAP_NUM) * 16, UT_CAP_LET, n, ux_mix(T_BG, T_TEXT, UT_CAP_LETTER_PCT), cell);
    if (voices < -1) {
        n[0] = (char)(-voices);
        n[1] = 0;
        head_cell_text((x + UT_CAP_NUM + UT_CAP_LET + UT_CAP_DIV) * 16, UT_CAP_VOI, n, T_TEXT, cell);
    } else if (voices >= 0) {
        fmt_int(n, voices);
        head_cell_text((x + UT_CAP_NUM + UT_CAP_LET + UT_CAP_DIV + (voices < 10 ? 1 : 0)) * 16, UT_CAP_VOI, n, T_TEXT, cell);
    }
}
static int32_t head_title_ink(const char *tb, int glob, uint16_t ink, int32_t *pw);
#if SMK_SCREEN
static int smk_title_dot(const char *tb, int glob);
#endif
static void head_title_draw(const char *tb, int glob)
{
    int32_t w;
#if SMK_SCREEN
    if (smk_title_dot(tb, glob))
        return;
#endif
#if SMK_SCREEN
    if (!glob && !ui.menu && !ui.layer && !ui.perf && cur_page()->graph == GR_MOD) {
        (void)head_title_ink(tb, glob, vt(T_PTHEME(song.sel), T_BG), &w);
        return;
    }
#endif
    (void)head_title_ink(tb, glob, T_TEXT, &w);
}
static int32_t head_title_ink(const char *tb, int glob, uint16_t ink, int32_t *pw)
{
    int32_t tw, x16, lb = UT_TITLE_L, rb = UT_TITLE_R;
    const aafont_t *fo = &AF_T;
    if (glob) {
        lb = UT_TITLE_GL;
        rb = UT_TITLE_GR;
    }
    tw = text_w16(fo, tb);
    if ((tw + 8) >> 4 > rb - lb) {
        fo = &AF_S;
        tw = text_w16(fo, tb);
    }
    x16 = UT_TITLE_CX * 16 - tw / 2;
    if (x16 > (rb << 4) - tw)
        x16 = (rb << 4) - tw;
    if (x16 < (lb << 4))
        x16 = lb << 4;
    GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
    if (fo == &AF_T)
        cv_text_x16(x16, UT_TITLE_BASE - AF_T_CAP_Y - AF_T_CAP_H + 1 - Y_HEAD, &AF_T, tb, ink, T_BG);
    else
        cv_free_text(x16 >> 4, HEAD_SY, &AF_S, tb, ink, T_BG, rb - (x16 >> 4));
    *pw = tw;
    return x16;
}
#define HEAD_ARROW_W 10
#define HEAD_ARROW_HEAD 6
#define HEAD_ARROW_SP 3
static int32_t head_title_inkbox(const char *b, int32_t lb, int32_t rb, int32_t *bb)
{
    int32_t tw = text_w16(&AF_T, b), x16 = UT_TITLE_CX * 16 - tw / 2;
    if (x16 > (rb << 4) - tw)
        x16 = (rb << 4) - tw;
    if (x16 < (lb << 4))
        x16 = lb << 4;
    text_pen0 = x16 & 15;
    text_exact = 1;
    (void)text_run(x16 >> 4, 0, &AF_T, b, 0, bb);
    text_exact = 0;
    text_pen0 = 0;
    return x16;
}
static void head_title_msg(int glob)
{
    uint8_t c = (uint8_t)ui.msg[0];
    int arrow = c != (uint8_t)MSG_TITLE[0];
    int tri = c >= (uint8_t)MSG_AL1[0];
    uint32_t sides = c == (uint8_t)MSG_PC2[0] || c == (uint8_t)MSG_AL2[0] ? 2u : c == (uint8_t)MSG_ALB[0] ? 3u : 1u;
    uint16_t ink = !arrow || sides == 3u ? T_TEXT : T_PTHEME(sides >> 1);
    int32_t ah = AF_T_CAP_H, aw = tri ? HEAD_ARROW_HEAD : HEAD_ARROW_W, need = aw + 2 * HEAD_ARROW_SP;
    int32_t top = UT_TITLE_BASE - AF_T_CAP_H + 1 - Y_HEAD, tw, ax, i, s, fl, fr, w, bb[4];
    int32_t lb = glob ? UT_TITLE_GL : UT_TITLE_L, rb = glob ? UT_TITLE_GR : UT_TITLE_R;
    int32_t lo = glob ? 0 : CAP_X + CAP_W, hi = glob ? 239 : 240 - CAP_X - CAP_W - 1;
    char b[48];
    if (!arrow) {
        (void)head_title_ink(ui.msg + 1, glob, ink, &tw);
        return;
    }
    str_cpy(b, ui.msg + 1, sizeof b);
    w = text_w(&AF_T, b);
    if (w > rb - lb)
        text_fit(b, sizeof b, ui.msg + 1, &AF_T, rb - lb);
    w = text_w(&AF_T, b);
    for (;;) {
        (void)head_title_inkbox(b, lb, rb, bb);
        fl = bb[2] <= bb[0] ? need : bb[0] - lo;
        fr = bb[2] <= bb[0] ? need : hi - bb[2] + 1;
        if (((!(sides & 1u) || fl >= need) && (!(sides & 2u) || fr >= need)) || w <= 0)
            break;
        text_fit(b, sizeof b, ui.msg + 1, &AF_T, --w);
    }
    (void)head_title_ink(b, glob, ink, &tw);
    for (s = 0; s < 2; s++) {
        if (!((sides >> s) & 1u))
            continue;
        ax = s ? bb[2] + (fr - aw + 1) / 2
               : lo + (fl - aw) / 2;
        for (i = 0; i < aw; i++) {
            int32_t h = i < HEAD_ARROW_HEAD ? 2 * i + 1 : 3;
            if (h > ah)
                h = ah;
            cv_rect(s ? ax + aw - 1 - i : ax + i, top + (ah - h) / 2, 1, h, arrow && sides == 3u ? T_PTHEME(s) : ink);
        }
    }
}
static void draw_head(void)
{
    char tb[40];
    uint32_t pi;
    int msg = ui.msg_t || ui.layer, glob = screen_global();
    uint32_t sig, mut = 0;
    uint8_t vn[2];
    uint32_t nv = 0;
    head_page_title(tb, &pi);
    if (!glob)
        nv = head_notes(vn);
    sig = song.sel * 13131u + (uint32_t)glob * 7u + (ui.msg_t ? str_hash(7u, ui.msg) : ui.layer * 7919u + (uint32_t)layer_locked() * 3u) +
          head_notes_sig() * 6007u + (uint32_t)head_mode_ch(0) * 53u + (uint32_t)head_mode_ch(1) * 59u + (uint32_t)(song.sel & 1u) * 61u + badge_lit() * 4093u + (uint32_t)duell_mode_req * 331u +
          (msg ? 0u : str_hash(13u, tb) + pi * 31u) + (head_ab_b() ? 811u : 0u) + (morph_fader_of(1 - song.sel) >= 127u ? 1301u : 0u) + (uint32_t)(notes_show_on() ? 17u : 0u) + (uint32_t)nv * 41u;
    (void)mut;
    if (!ui.force && sig == ui.head_sig)
        return;
    ui.head_sig = sig;
    cv_begin(240, H_HEAD, T_BG);
    if (!glob) {
        uint32_t lit = badge_lit(), p;
#if SMK_SCREEN
#endif
        int32_t v0 = -1, v1 = -1;
        if (nv == 2u) {
            v0 = vn[0];
            v1 = vn[1];
        } else if (nv == 1u) {
            v0 = v1 = vn[0];
        }
        if (nv) {
            char m0 = head_mode_ch(nv == 2u ? 0u : song.sel), m1 = head_mode_ch(nv == 2u ? 1u : song.sel);
            if (m0)
                v0 = -(int32_t)m0;
            if (m1)
                v1 = -(int32_t)m1;
        }
        head_capsule(CAP_X, 0, lit & 1u, morph_fader_of(0) >= 127u, v0, v0 == 0 || (nv == 2u && head_notes_cpu(0)) || (nv == 1u && (head_notes_cpu(0) || head_notes_cpu(1))));
        head_capsule(240 - CAP_X - CAP_W, 1, (lit >> 1) & 1u, morph_fader_of(1) >= 127u, v1, v1 == 0 || (nv == 2u && head_notes_cpu(1)) || (nv == 1u && (head_notes_cpu(0) || head_notes_cpu(1))));
    }
    if (ui.msg_t && (uint8_t)ui.msg[0] >= (uint8_t)MSG_PC1[0] && (uint8_t)ui.msg[0] <= (uint8_t)MSG_ALB[0]) {    
        head_title_msg(glob);
    } else if (msg) {
        head_msg(-1, HEAD_TITLE_R - HEAD_TITLE_L);
    } else {
        head_title_draw(tb, glob);
    }
    cv_blit(0, Y_HEAD);
}
static void gap_rows(uint32_t y0, uint32_t y1)
{
    lcd_fill(0, y0, 240, y1 - y0, T_BG);
}
static void draw_gaps(uint32_t y, uint32_t h)
{
    uint32_t i;
    lcd_fill(0, y, (uint32_t)CARD_X(0), h, T_BG);
    for (i = 0; i < 4u; i++) {
        uint32_t x = (uint32_t)(CARD_X(i) + CARD_W), w = i < 3u ? (uint32_t)CARD_X(i + 1u) - x : 240u - x;
        lcd_fill(x, y, w, h, T_BG);
    }
}
#if SMK_SCREEN
static uint8_t smk_nofill;
static uint8_t smk_fill_once;
#endif
static void draw_frame(void)
{
    const uint32_t ch = CARD_H, gy = Y_GRAPH, gh = H_GRAPH;
    if (ui.force == 2)
        return;
#if SMK_SCREEN
    if (smk_nofill || (!smk_fill_once && !ui.menu && !ui.layer && !ui.guide && !ui.confirm && !ui.uboot && !name_on()))
        return;
#endif
    if (grid_on) {
        gap_rows(H_HEAD, Y_FOOT + 15);
        return;
    }
    gap_rows(H_HEAD, Y_LABEL);
    gap_rows(Y_LABEL + ch, gy);
    gap_rows(gy + gh, Y_FOOT);
    draw_gaps(Y_LABEL, ch);
}

#ifndef CARD_HOOK
#define CARD_HOOK(v, u) ((void)0)
#endif
static uint32_t card_mot_mask[(P_COUNT + 31u) / 32u];
static uint8_t card_mot_next, card_mot;
static const char *card_why_next;
static uint8_t card_hide_next;
static const char *quick_label(const page_t *pg, uint32_t s);
static uint8_t card_ctr_next;
static int32_t card_vv(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;
    int32_t v = *vp;
    if ((id < P_COUNT || (id >= XW_BASE && id < EXT_P_LEN)) && morph_view_on(song.sel)) {
        v = morph_view(song.sel, (uint32_t)id);
        card_mk_next = (uint8_t)(v != *vp);
    }
    return v;
}
static void card_mot_of(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;
    card_mot_next = (uint8_t)(id < P_COUNT && ((card_mot_mask[id / 32u] >> (id % 32u)) & 1u));
}

#define LBL_W (COL_W - 19)
static const char *label_split(const char *label, char *l1)
{
    uint32_t i, cut = 0;
    for (i = 0; label[i] && i < 15u; i++)
        if (label[i] == '\n') {
            str_cpy(l1, label, i + 1u);
            return label + i + 1;
        }
    if (!label[0] || text_w(&AF_S, label) <= LBL_W)
        return 0;
    for (i = 0; label[i] && i < 15u; i++)
        if (label[i] == ' ') {
            str_cpy(l1, label, i + 1u);
            if (text_w(&AF_S, l1) <= LBL_W)
                cut = i;
        }
    if (!cut)
        return 0;
    str_cpy(l1, label, cut + 1u);
    return label + cut + 1;
}
#ifndef CARD_TRACK_HOOK
#define CARD_TRACK_HOOK(l, trk) ((void)0)
#endif
#define LBL_TRK_MAX 16
static int32_t lbl_card;
static int32_t lbl_trk(int32_t lx, const aafont_t *f, const char *s)
{
    int32_t b[4], t, end = (lbl_card ? lbl_card : (int32_t)cv_w) - 1, last = lbl_card ? (int32_t)cv_w : end;
    for (; end <= last; end++)
        for (t = 0; t >= -LBL_TRK_MAX; t--) {
            text_trk = t;
            (void)text_run(lx, 0, f, s, 0, b);
            text_trk = 0;
            if (b[2] <= end || b[2] <= b[0]) {
                if (t)
                    CARD_TRACK_HOOK(s, t);
                return t;
            }
        }
    return 0;
}
static void card_label_line(uint32_t c, int32_t lx, int32_t ly, const char *txt, int hot, uint16_t lc)
{
    const aafont_t *lf = &AF_S;
    int32_t cy = ly + AF_S_CAP_Y;
    if (text_w(lf, txt) > COL_W - 2 - lx)
        CARD_LABEL_HOOK(c, txt, text_w(lf, txt), COL_W - 2 - lx);
    text_trk = lbl_trk(lx, lf, txt);
    if (hot && T_ACCENT == T_MID) {
        int32_t b[4], w;
        text_ink(lf, txt, b);
        w = b[2] - b[0] + 4;
        if (w > COL_W + 1 - lx - b[0]) w = COL_W + 1 - lx - b[0];
        cv_rrect(lx + b[0] - 2, cy - 3, w, 15, 3, T_ACCENT, T_BG);
        GFX_HOOK_ALIGN(lx + b[0] - 2, cy - 3, lx + b[0] - 2 + w, cy + 12, AL_HV,
                       "card label chip (MONO hot)");
        cv_text_on(lx, ly, lf, txt, T_INK, T_ACCENT);
    } else
        cv_text_on(lx, ly, lf, txt, lc, T_BG);
    text_trk = 0;
}
static uint8_t grid_big;
static const char *grid_d;
static uint8_t grid_wide;
static uint8_t grid_mot;
static uint8_t cell_n, cell_at[4] = {0xFFu, 0xFFu, 0xFFu, 0xFFu}, cell_seg_n, cell_seg_i;
#define CELLS_ON (grid_on == 14 || grid_on == 15)
#define ENG_LIST_ON (grid_on == 15 && ui.hot_t && ui.hot_col == 0u)
#define AREA_ON (grid_on == 16)
#define AREA_ROW_ON (grid_on == 16 || grid_on == 5)
static uint8_t area_cols = 3u, area_two;
#define AREA_TWO (area_two || grid_on == 5)
static const char *k1_after_next;
static uint16_t k1_after_col;
static uint8_t k1_after_r;
static void area_rect(int32_t *y, int32_t *h)
{
    *y = UT_A_GR_Y;
    *h = UT_A_GR_H - (area_two ? UT_A_LBL2_PITCH : 0);
}
static void area_geo(uint32_t c, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    uint32_t cols = grid_on == 5 ? 3u : area_cols;
    int32_t top = UT_A_CARD_Y - (AREA_TWO ? UT_A_LBL2_PITCH : 0);
    *x = *y = *w = *h = 0;
    if (c < 1u || c > cols)
        return;
    *x = UT_A_X0 + (cols == 2u ? UT_A_DX2 : UT_A_DX3) * (int32_t)(c - 1u);
    *w = cols == 2u ? UT_A_W2 : UT_A_W3;
    *y = top;
    *h = UT_A_CARD_Y + UT_A_CARD_H - top;
}
static void grid_geo(uint32_t c, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *x = UT_CARD_X0 + UT_CARD_DX * (int32_t)(c & 1u);
    *w = UT_CARD_W;
    if (AREA_ON && c == 0u) {
        *x = 0;
        *y = UT_A_K1_Y;
        *w = 240;
        *h = UT_A_K1_H;
        return;
    }
    if (AREA_ROW_ON) {
        area_geo(c, x, y, w, h);
        return;
    }
    if (CELLS_ON) {
        uint32_t k = cell_at[c & 3u];
        int32_t y0 = grid_on == 15 ? UT_T8E_Y0 : UT_T8_Y0, dy = grid_on == 15 ? UT_T8E_DY : UT_T8_DY;
        *x = UT_T8_X0;
        *y = y0;
        *w = UT_T8_WIDE;
        *h = grid_on == 15 ? UT_T8E_H : UT_T8_H;
        if (k >= cell_n) {
            *w = *h = 0;
        } else if (cell_n >= 4u) {
            *x = UT_T8_X0 + UT_T8_DX * (int32_t)(k & 1u);
            *y = y0 + dy * (int32_t)(k >> 1);
            *w = UT_T8_W;
        } else if (cell_n == 3u && k) {
            *x = UT_T8_X0 + UT_T8_DX * (int32_t)(k - 1u);
            *y = y0 + dy;
            *w = UT_T8_W;
        } else if (cell_n == 2u) {
            *y = y0 + dy * (int32_t)k;
        }
        return;
    }
    if (grid_on == 6) {
        *x = 4 + 117 * (int32_t)(c & 1u);
        *w = 115;
        *y = 28;
        *h = 52;
        return;
    }
    if (grid_on == 7) {
        *x = UT_T4_X0 + UT_T4_DX * (int32_t)(c & 1u);
        *w = UT_T4_W;
        *y = (c >> 1) ? UT_T4_PAN_Y : UT_T4_LEV_Y;
        *h = UT_T4_H;
        return;
    }
    if (grid_on == 10) {
        static const int16_t W7[3] = {UT_T7_CARD_W0, UT_T7_CARD_W1, UT_T7_CARD_W2};
        uint32_t i;
        *x = UT_T7_X;
        for (i = 0; i < c; i++)
            *x += W7[i] + UT_T7_CARD_GAP;
        *w = c == 3u ? UT_T7_CARD_R - *x : W7[c];
        *y = UT_T7_CARD_Y;
        *h = UT_T7_CARD_H;
        return;
    }
    if (grid_on == 3) {
        *x = 4 + 78 * (int32_t)(c - 1u);
        *w = 76;
        *y = 150;
        *h = UT_CARD_H;
        return;
    }
    if (grid_on == 2) {
        *y = 28 + 88 * (int32_t)(c >> 1);
        *h = 84;
        if (grid_wide && c == 2u) {
            *x = 4;
            *w = 232;
        }
    } else {
        *y = UT_CARD_Y0 + UT_CARD_DY * (int32_t)(c >> 1);
        *h = UT_CARD_H;
    }
}
#ifndef CARD_VALUE_HOOK
#define CARD_VALUE_HOOK(c, v, need, room) ((void)0)
#endif
#ifndef CARD_LABEL_HOOK
#define CARD_LABEL_HOOK(c, l, need, room) ((void)0)
#endif
static void dot_label(uint32_t c, int32_t dx, int32_t lx, int32_t base, const char *label, uint16_t dc, uint16_t lc, int32_t room, uint16_t under)
{
    char dg[2] = {(char)('1' + c), 0};
    int32_t dy = base - AF_S_CAP_H + 1;
    cv_rrect(dx, dy, AF_S_CAP_H, AF_S_CAP_H, AF_S_CAP_H / 2, dc, under);
    cv_text_in(dx, dy + HALF_UP(AF_S_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_S_CAP_H, &AF_DOT, dg, under, dc);
    if (text_w(&AF_S, label) > room)
        CARD_LABEL_HOOK(c, label, text_w(&AF_S, label), room);
    text_trk = lbl_trk(lx, &AF_S, label);
    cv_text_on(lx, UT_TY(S, base), &AF_S, label, lc, under);
    text_trk = 0;
}
static void card_label(uint32_t c, int32_t dx, int32_t lx, int32_t base, const char *label, uint16_t lc, int32_t room)
{
    dot_label(c, dx, lx, base, label, lc, lc, room, T_BG);
}
static int32_t card_ty(const aafont_t *f, int32_t base)
{
    return f == &AF_N ? UT_TY(N, base) + 1 : f == &AF_L ? UT_TY(L, base) : f == &AF_M ? UT_TY(M, base) : f == &AF_T ? UT_TY(T, base) : UT_TY(S, base);
}
static int card_figure(const char *s)
{
    int32_t i;
    for (i = 0; s[i]; i++)
        if (!((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == '-' || s[i] == '+' || s[i] == '%'))
            return 0;
    return i > 0;
}
typedef struct { int16_t pad, lbl_base, lbl_dx, lbl_pad_r, val_base, val2_b1, val2_b2, unit_gap, bar_y, pill_base; uint8_t num, cut, seg, bold, area; } card_geo_t;
static const card_geo_t CG1 = {UT_CARD_PAD, UT_CARD_LBL_BASE, UT_CARD_LBL_DX, UT_CARD_LBL_PAD_R, UT_CARD_VAL_BASE, UT_CARD_VAL2_BASE1, UT_CARD_VAL2_BASE2, UT_CARD_UNIT_GAP, UT_CARD_BAR_Y, 0, 0, 0, 1, 0, 0};
static const card_geo_t CG3 = {UT_CARD_PAD, UT_CARD_LBL_BASE, UT_CARD_LBL_DX, UT_CARD_LBL_PAD_R, UT_CARD_VAL_BASE, UT_CARD_VAL2_BASE1, UT_CARD_VAL2_BASE2, UT_CARD_UNIT_GAP, UT_CARD_BAR_Y, 0, 0, 1, 1, 0, 0};
static const card_geo_t CG6 = {UT_CARD_PAD, UT_CARD_LBL_BASE, UT_CARD_LBL_DX, UT_CARD_LBL_PAD_R, UT_CARD_VAL_BASE, UT_CARD_VAL2_BASE1, UT_CARD_VAL2_BASE2, UT_CARD_UNIT_GAP, UT_CARD_BAR_Y, UT_CARD_VAL_BASE, 0, 1, 1, 0, 0};
static const card_geo_t CG8 = {UT_T8_PAD, UT_T8_LBL_BASE, UT_T8_LBL_DX, UT_T8_LBL_PAD_R, UT_T8_VAL_BASE, UT_T8_VAL2_BASE1, UT_T8_VAL2_BASE2, UT_T8_UNIT_GAP, UT_T8_BAR_Y, 0, 1, 1, 1, 1, 0};
static const card_geo_t CGA = {UT_A_PAD, UT_A_LBL_BASE, UT_A_LBL_DX, UT_A_LBL_PAD_R, UT_A_VAL_BASE, UT_A_VAL2_BASE1, UT_A_VAL2_BASE2, UT_A_UNIT_GAP_W, UT_A_BAR_Y, UT_A_PILL_BASE, 1, 1, 1, 1, 1};
static const card_geo_t CGE = {UT_A_PAD, UT_E_LBL_BASE, UT_A_LBL_DX, UT_A_LBL_PAD_R, UT_A_VAL_BASE, UT_E_VAL2_BASE1, UT_E_VAL2_BASE2, UT_A_UNIT_GAP_W, UT_A_BAR_Y, UT_A_PILL_BASE, 1, 1, 1, 0, 1};
static const card_geo_t *grid_cg(void)
{
    return grid_on == 1 ? &CG1 : grid_on == 3 ? &CG3 : grid_on == 5 ? &CGE : CELLS_ON ? &CG8 : AREA_ON ? &CGA : 0;
}
#define CARD_SEG_ON (grid_cg() && grid_cg()->seg)
static const char *area_label_lines(const char *label, char *one, char *l1, int32_t room)
{
    uint32_t i, j = 0, brk = 0xFFu, cut = 0;
    for (i = 0; label[i] && j + 1u < 24u; i++) {
        if (label[i] == '\n') {
            brk = i;
            if (j && one[j - 1u] != '-')
                one[j++] = ' ';
            continue;
        }
        one[j++] = label[i];
    }
    one[j] = 0;
    if (!one[0] || text_w(&AF_S, one) <= room)
        return 0;
    if (brk != 0xFFu) {
        str_cpy(l1, label, brk + 1u < 24u ? brk + 1u : 24u);
        return label + brk + 1;
    }
    for (i = 0; one[i]; i++)
        if (one[i] == ' ') {
            str_cpy(l1, one, i + 1u);
            if (text_w(&AF_S, l1) <= room)
                cut = i;
        }
    if (!cut)
        return 0;
    str_cpy(l1, one, cut + 1u);
    return label + cut + 1;
}
static const aafont_t *card_unit(const card_geo_t *g, const aafont_t *vf, const char *unit, int32_t *gap, uint16_t *col)
{
    *gap = g->unit_gap;
    *col = T_MID;
    if (!g->area)
        return &AF_M;
    *col = T_TEXT;
    if (unit[0] == '%' || unit[0] == '/')
        *gap = UT_A_UNIT_GAP;
    return unit[0] == '/' ? vf : &AF_M;
}
static int32_t card_uw(const card_geo_t *g, const aafont_t *vf, const char *unit)
{
    int32_t gap;
    uint16_t col;
    const aafont_t *uf = card_unit(g, vf, unit, &gap, &col);
    return unit[0] ? text_w(uf, unit) + gap : 0;
}
static void card_paint(const card_geo_t *g, uint32_t c, int32_t gx, int32_t gw, int32_t gh, const char *label, const char *vb, const char *val, const char *unit,
                       uint16_t vc, int32_t ratio, int hot, int ctr, int big)
{
    const aafont_t *vf = g->num && card_figure(vb) ? &AF_N : &AF_L;
    int32_t pad = g->pad, room = gw - 2 * pad, uw, x, i, two = 0, kn = -1;
    uint32_t kl;
    uint16_t col;
    if (ux.glob && !ux.bw && vc == T_THEME)
        vc = grad_col(gx + gw / 2);
    col = vt(vc, T_BG);
    if (big) {
        int ok = vb[0] != 0;
        for (i = 0; vb[i]; i++)
            ok &= (vb[i] >= '0' && vb[i] <= '9') || vb[i] == 'A' || vb[i] == 'B';
        if (ok) {
            cv_text_fit(pad, UT_TY(X, g->val_base), &AF_X, vb, col, T_BG, room);
            if (!UT_CARD_BIG_BAR)
                ratio = -1;
        } else
            big = 0;
    }
    if (!big) {
        uint16_t lc = hot ? T_ACCENT : grid_mot ? T_THEME : T_MID;
        int32_t lroom = gw - pad - g->lbl_dx - g->lbl_pad_r;
        if (label[0] && g->area) {
            char one[24], l1[24];
            const char *l2 = area_label_lines(label, one, l1, lroom);
            if (l2) {
                card_label(c, pad, pad + g->lbl_dx, g->lbl_base - UT_A_LBL2_PITCH, l1, lc, lroom);
                text_trk = lbl_trk(pad + g->lbl_dx, &AF_S, l2);
                cv_text_on(pad + g->lbl_dx, UT_TY(S, g->lbl_base), &AF_S, l2, lc, T_BG);
                text_trk = 0;
            } else
                card_label(c, pad, pad + g->lbl_dx, g->lbl_base, one, lc, lroom);
        } else if (label[0])
            card_label(c, pad, pad + g->lbl_dx, g->lbl_base, label, lc, lroom);
        if (g->pill_base)
            kn = kc_tag(vb, &kl);
        if (unit[0] == '/' && vf == &AF_N)
            vf = &AF_L;
        uw = card_uw(g, vf, unit);
        if (vf == &AF_N && text_w(vf, vb) + uw > room)
            vf = &AF_L;
        uw = card_uw(g, vf, unit);
        if (g->bold) {
            if (vf == &AF_L && text_w(vf, vb) + uw > room)
                vf = &AF_T;
        } else {
            if (vf == &AF_L && text_w(vf, vb) + uw > room)
                vf = &AF_T;
        }
        uw = card_uw(g, vf, unit);
        for (i = 0; val[i] && val[i] != '\n'; i++)
            ;
        if (kn >= 0) {
            cv_keycap(pad, g->pill_base - KC_H + 1, (uint32_t)kn, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_KINK, T_BG);
            ratio = -1;
        } else if (vf == &AF_T && text_w(vf, vb) + uw > room && val[i]) {
            char v1[PV_LEN];
            str_cpy(v1, val, (uint32_t)i + 1u);
            if (g->cut) {
                cv_text_on(pad, UT_TY(T, g->val2_b1), &AF_T, v1, col, T_BG);
                cv_text_on(pad, UT_TY(T, g->val2_b2), &AF_T, val + i + 1, col, T_BG);
            } else {
                cv_text_fit(pad, UT_TY(T, g->val2_b1), &AF_T, v1, col, T_BG, room);
                cv_text_fit(pad, UT_TY(T, g->val2_b2), &AF_T, val + i + 1, col, T_BG, room);
            }
            two = 1;
        } else if (vb[0]) {
            int32_t ty = card_ty(vf, g->val_base), ug;
            int32_t dx = g->cut && vf == &AF_N ? UT_T2_NUM_DX : 0;
            uint16_t ucol;
            const aafont_t *uf = card_unit(g, vf, unit, &ug, &ucol);
            x = (g->cut ? cv_text_on(pad + dx, ty, vf, vb, col, T_BG) : cv_text_fit(pad, ty, vf, vb, col, T_BG, room - uw)) - dx;
            if (unit[0])
                cv_text_on(x + ug, card_ty(uf, g->val_base), uf, unit, ucol, T_BG);
        }
    }
    if (ratio >= 0 || (g->seg && cell_seg_n > 1u && !big) || (!big && (vb[0] || two))) {
        int32_t bw = gw - 2 * pad, fx = (ratio * bw + 500) / 1000;
        uint16_t gc = hot ? T_ACCENT : vc == T_DIM ? T_DIM : ux.glob && !ux.bw ? grad_col(gx + gw / 2) : T_THEME;
        uint16_t rest = ux_mix(T_BASE, T_THEME, UT_CARD_BAR_REST_PCT);
        cv_rrect(pad, g->bar_y, bw, UT_CARD_BAR_H, UT_CARD_BAR_R, rest, T_BG);
        if (g->seg && cell_seg_n > 1u) {
            int32_t sx = pad + (int32_t)cell_seg_i * bw / (int32_t)cell_seg_n, ex = pad + ((int32_t)cell_seg_i + 1) * bw / (int32_t)cell_seg_n;
            cv_rrect(sx, g->bar_y, ex - sx, UT_CARD_BAR_H, UT_CARD_BAR_R, gc, rest);
        } else if (ratio < 0) {
        } else if (ctr) {
            int32_t half = bw / 2, ext = (ratio - 500) * half / 500, x0 = pad + half;
            cv_rrect(ext < 0 ? x0 + ext : x0 - (ext ? 0 : 1), g->bar_y, ext < 0 ? -ext : ext < 2 ? 2 : ext, UT_CARD_BAR_H, UT_CARD_BAR_R, gc, rest);
        } else
            cv_rrect(pad, g->bar_y, fx < UT_CARD_BAR_MIN ? UT_CARD_BAR_MIN : fx, UT_CARD_BAR_H, UT_CARD_BAR_R, gc, rest);
    }
    (void)gh;
    (void)two;
}
static void card_t4_paint(uint32_t c, int32_t gw, int32_t gh, const char *label, const char *vb, const char *unit, uint16_t vc, int32_t ratio, int hot, int ctr)
{
    const aafont_t *vf = &AF_L;
    int32_t pad = UT_T4_PAD, room = gw - 2 * pad, uw = unit[0] ? text_w(&AF_M, unit) + UT_T4_UNIT_GAP : 0, x;
    uint16_t grey = ux_mix(T_BASE_P1, T_TEXT, UT_GREY_PCT), col = vt(vc, T_BG);
    if (label[0])
        dot_label(c, pad, pad + UT_T4_LBL_DX, UT_T4_LBL_BASE, label, hot ? T_ACCENT : T_TEXT, hot ? T_ACCENT : grey, gw - pad - UT_T4_LBL_DX - 4, T_BG);
    if (text_w(vf, vb) + uw > room)
        vf = &AF_T;
    if (vb[0]) {
        x = cv_text_on(pad, card_ty(vf, UT_T4_VAL_BASE), vf, vb, col, T_BG);
        if (unit[0])
            cv_text_on(x + UT_T4_UNIT_GAP, UT_TY(M, UT_T4_VAL_BASE), &AF_M, unit, grey, T_BG);
    }
    if (ratio >= 0) {
        int32_t bw = gw - 2 * pad, fx = (ratio * bw + 500) / 1000;
        uint16_t gc = hot ? T_ACCENT : vc, rest = ux_mix(T_BASE_P1, T_TEXT, UT_T4_TRACK_PCT);
        cv_rrect(pad, UT_T4_BAR_Y, bw, UT_T4_BAR_H, UT_T4_BAR_R, rest, T_BG);
        if (ctr) {
            int32_t half = bw / 2, ext = (ratio - 500) * half / 500, x0 = pad + half;
            cv_rect(x0, UT_T4_BAR_Y - UT_T4_TICK_DY, 1, UT_T4_BAR_H + 2 * UT_T4_TICK_DY, grey);
            if (ext)
                cv_rrect(ext < 0 ? x0 + ext : x0, UT_T4_BAR_Y, ext < 0 ? -ext : ext, UT_T4_BAR_H, UT_T4_BAR_R, gc, rest);
        } else
            cv_rrect(pad, UT_T4_BAR_Y, fx < UT_T4_BAR_MIN ? UT_T4_BAR_MIN : fx, UT_T4_BAR_H, UT_T4_BAR_R, gc, rest);
    }
}
static void card_t7_paint(uint32_t c, int32_t gw, int32_t gh, const char *label, const char *vb, const char *unit, uint16_t vc, int hot)
{
    const aafont_t *vf = &AF_L;
    int32_t room = gw - UT_T7_VAL_X - UT_T7_VAL_PAD_R, uw = unit[0] ? text_w(&AF_M, unit) + UT_CARD_UNIT_GAP : 0, x;
    if (label[0])
        card_label(c, UT_T7_DOT_X, UT_T7_LBL_DX, UT_T7_LBL_BASE, label, hot ? T_ACCENT : T_MID, gw - UT_T7_LBL_DX - 3);
    if (text_w(vf, vb) + uw > room)
        vf = &AF_T;
    if (vb[0]) {
        x = cv_text_on(UT_T7_VAL_X, card_ty(vf, UT_T7_VAL_BASE), vf, vb, vt(vc, T_BG), T_BG);
        if (unit[0])
            cv_text_on(x + UT_CARD_UNIT_GAP, UT_TY(M, UT_T7_VAL_BASE), &AF_M, unit, T_MID, T_BG);
    }
}
static void k1_line(const char *label, const char *value, const char *unit, const char *after, uint16_t vc, uint16_t ac, int after_r, int hot)
{
    int32_t base = UT_A_K1_BASE - UT_A_K1_Y, ty = UT_TY(S, base), x = UT_A_K1_LBL_X;
    uint16_t lc = hot ? T_ACCENT : grid_mot ? T_THEME : T_MID;
    if (label[0]) {
        dot_label(0, UT_A_K1_DOT_X, UT_A_K1_LBL_X, base, label, lc, lc, 240 - UT_A_K1_LBL_X, T_BG);
        x += text_w(&AF_S, label) + UT_A_K1_VAL_GAP;
    }
    if (ux.glob && !ux.bw && vc == T_THEME)
        vc = grad_col(x);
    if (value[0])
        x = cv_text_on(x, ty, &AF_S, value, vt(vc, T_BG), T_BG);
    if (unit[0])
        x = cv_text_on(x + (unit[0] == '/' ? 0 : text_w(&AF_S, " ")), ty, &AF_S, unit, T_TEXT, T_BG);
    if (after && after[0]) {
        if (!after_r) {
            int32_t xs = x + UT_A_K1_AFTER_GAP, w = text_w(&AF_S, after);
            if (xs + w > UT_A_K1_R + 1)
                xs = UT_A_K1_R + 1 - w;
            if (xs >= x + 4)
                cv_text_on(xs, ty, &AF_S, after, ac, T_BG);
        }
        else if (x + UT_A_K1_AFTER_GAP <= UT_A_K1_R - text_w(&AF_S, after))
            cv_text_r(UT_A_K1_R, ty, &AF_S, after, ac, T_BG);
    }
}
static const char *k1_after_of(char *b, uint16_t *ac, int *right)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    *ac = T_TEXT;
    *right = 0;
    if (k1_after_next) {
        *ac = k1_after_col;
        *right = k1_after_r;
        str_cpy(b, k1_after_next, 24);
        return b;
    }
    if (pg->graph == GR_CHORD && t->p[P_CHRD]) {
        uint8_t nn[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        uint32_t k = trk_index(t);
        if (chord_last[k].n) {
            r = chord_last[k].root;
            mask = chord_last[k].mask;
        } else
            (void)chord_make(t, (uint32_t)(60 + root_of(t)), nn, &r, &mask);
        chord_name(b, (uint32_t)r, mask);
        return b;
    }
    if (pg->graph == GR_ARP && arp_drawn(t) && !t->nheld) {
        *right = 1;
        str_cpy(b, "EXAMPLE: C E G", 24);
        return b;
    }
    return 0;
}
#define room_scale_card (COL_W - 8)
static void draw_card_grid(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio, int hot, int ctr)
{
    char lb[24], vb[PV_LEN], dg[2], key[16];
    uint32_t i, h;
    const aafont_t *vf = &AF_L;
    int32_t x, uw = unit[0] ? text_w(&AF_S, unit) : 0, vy, gx, gy, gw, gh, vcy = grid_on == 2 ? 36 : grid_on == 5 ? 38 : 30;
    const char *desc = grid_d;
    int big1 = grid_on == 1 && grid_big;
    grid_d = 0;
    if (grid_on == 1)
        grid_big = 0;
    if (grid_on == 2 && grid_wide && c == 3u)
        return;
    char ab[24];
    const char *after = 0;
    uint16_t acol = T_TEXT;
    int aright = 0;
    if (AREA_ON && c == 0u)
        after = k1_after_of(ab, &acol, &aright);
    k1_after_next = 0;
    grid_geo(c, &gx, &gy, &gw, &gh);
    if (!gw)
        return;
    if (ENG_LIST_ON && cell_at[c & 3u] == 0u)
        return;
    for (i = 0; label[i] && i + 1u < sizeof lb; i++)
        lb[i] = label[i] == '\n' ? ' ' : label[i];
    lb[i] = 0;
    for (i = 0; val[i] && i + 1u < sizeof vb; i++)
        vb[i] = val[i] == '\n' ? ' ' : val[i];
    vb[i] = 0;
    h = str_hash(str_hash(str_hash(str_hash(0x51u + c, lb), vb), unit), desc ? desc : "") + (uint32_t)vc * 7u + (uint32_t)(ratio + 2) * 131u + (uint32_t)hot * 17u + (uint32_t)ctr * 5u + (uint32_t)grid_mot * 29u + ux.gen * 3u + (uint32_t)gw;
    if (CELLS_ON || AREA_ROW_ON)
        h += (uint32_t)gx * 101u + (uint32_t)gy * 7919u + (uint32_t)cell_seg_n * 977u + (uint32_t)cell_seg_i * 31u + (uint32_t)AREA_TWO * 3331u;
    if (after)
        h = str_hash(h + (uint32_t)acol * 13u + (uint32_t)aright * 7u, after);
    for (i = 0; i < 8u; i++)
        key[i] = (char)('A' + ((h >> (4u * i)) & 15u));
    key[8] = 0;
    if (!ui.force && str_eq(ui.col[c], key))
        return;
    str_cpy(ui.col[c], key, sizeof ui.col[c]);
    x = AREA_ROW_ON && c && (grid_on == 5 || area_cols == 3u) ? UT_A_DX3 : gw;
    cv_begin((uint32_t)x, (uint32_t)gh, T_BG);
    if (!label[0] && !vb[0]) {
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (AREA_ON && c == 0u) {
        k1_line(lb, vb, unit, after, vc, acol, aright, hot);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (AREA_ROW_ON) {
        card_geo_t ga = grid_on == 5 ? CGE : CGA;
        if (AREA_TWO) {
            ga.lbl_base = (int16_t)(ga.lbl_base + UT_A_LBL2_PITCH);
            ga.val_base = (int16_t)(ga.val_base + UT_A_LBL2_PITCH);
            ga.val2_b1 = (int16_t)(ga.val2_b1 + UT_A_LBL2_PITCH);
            ga.val2_b2 = (int16_t)(ga.val2_b2 + UT_A_LBL2_PITCH);
            ga.bar_y = (int16_t)(ga.bar_y + UT_A_LBL2_PITCH);
            ga.pill_base = (int16_t)(ga.pill_base + UT_A_LBL2_PITCH);
        }
        lbl_card = gw;
        card_paint(&ga, c, gx, gw, gh, label[0] ? label : "", vb, val, unit, vc, ratio, hot, ctr, 0);
        lbl_card = 0;
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_on == 1 || grid_on == 3 || grid_on == 6) {
        card_paint(grid_on == 1 ? &CG1 : grid_on == 6 ? &CG6 : &CG3, c, gx, gw, gh, label[0] ? lb : "", vb, val, unit, vc, ratio, hot, ctr, big1);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (CELLS_ON) {
        card_paint(&CG8, c, gx, gw, gh, label[0] ? lb : "", vb, val, unit, vc, ratio, hot, ctr, 0);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_on == 7) {
        card_t4_paint(c, gw, gh, lb, vb, unit, vc, ratio, hot, ctr);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_on == 10) {
        card_t7_paint(c, gw, gh, lb, vb, unit, vc, hot);
        cv_blit((uint32_t)gx, (uint32_t)gy);
        return;
    }
    if (grid_big) {
        int ok = 1;
        grid_big = 0;
        for (i = 0; vb[i]; i++)
            ok &= (vb[i] >= '0' && vb[i] <= '9') || vb[i] == 'A' || vb[i] == 'B';
        if (ok && vb[0]) {
            cv_text_fit(4, gh / 2 + 13 - AF_X.asc, &AF_X, vb, vt(vc, T_BG), T_BG, gw - 14);
            cv_blit((uint32_t)gx, (uint32_t)gy);
            return;
        }
    }
    if (label[0]) {
        uint16_t mk = hot ? T_ACCENT : T_TEXT;
        dg[0] = (char)('1' + c);
        dg[1] = 0;
        cv_rrect(4, 6, 11, 11, 5, mk, T_BG);
        cv_text_in(4, 6 + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, dg, T_BG, mk);
        {
            uint16_t lcol = hot ? T_ACCENT : ux_mix(T_BASE, T_TEXT, 44);
            int32_t cut = -1, ly = 11 - AF_S_CAP_Y - AF_S_CAP_H / 2;
            for (i = 0; lb[i]; i++)
                if (lb[i] == ' ')
                    cut = (int32_t)i;
            if (text_w(&AF_S, lb) > gw - 26 && cut > 0) {
                lb[cut] = 0;
                cv_text_fit(19, ly - 6, &AF_S, lb, lcol, T_BG, gw - 26);
                cv_text_fit(19, ly + 7, &AF_S, lb + cut + 1, lcol, T_BG, gw - 26);
            } else if (text_w(&AF_S, lb) > gw - 26)
                cv_text_fit(4, ly + 13, &AF_S, lb, lcol, T_BG, gw - 12);
            else
                cv_text_fit(19, ly, &AF_S, lb, lcol, T_BG, gw - 26);
        }
    }
    if (text_w(vf, vb) + uw > gw - 14)
        vf = &AF_T;
    for (i = 0; val[i] && val[i] != '\n'; i++)
        ;
    if (vf == &AF_T && text_w(vf, vb) + uw > gw - 14 && val[i]) {
        char v1[PV_LEN];
        const char *v2 = val + i + 1;
        str_cpy(v1, val, i + 1u);
        cv_text_fit(4, vcy - AF_T_CAP_Y - AF_T_CAP_H / 2 - 7, &AF_T, v1, vt(vc, T_BG), T_BG, gw - 8);
        cv_text_fit(4, vcy - AF_T_CAP_Y - AF_T_CAP_H / 2 + 6, &AF_T, v2, vt(vc, T_BG), T_BG, gw - 8);
        vb[0] = 0;
    }
    vy = vf == &AF_L ? vcy - AF_L_CAP_Y - AF_L_CAP_H / 2 : vcy - AF_T_CAP_Y - AF_T_CAP_H / 2;
    if (ux.glob && !ux.bw && vc == T_THEME)
        vc = grad_col(gx + gw / 2);
    x = cv_text_fit(4, vy, vf, vb, vt(vc, T_BG), T_BG, vf == &AF_T && text_w(vf, vb) + uw <= gw - 8 ? gw - 8 - uw : gw - 14 - uw);
    if (unit[0])
        cv_text_on(x, vy + vf->asc - AF_S.asc, &AF_S, unit, T_MID, T_BG);
    if (desc && desc[0])
        guide_wrap(4, vcy + 10, gw - 14, &AF_M, desc, T_TEXT, 14);
    if (ratio >= 0) {
        int32_t bw = gw - 8, fx = ratio * bw / 1000, by = grid_on == 2 ? gh - 4 : grid_on == 5 ? gh - 12 : gh - 10;
        uint16_t gc = hot ? T_ACCENT : vc == T_DIM ? T_DIM : ux.glob && !ux.bw ? grad_col(gx + gw / 2) : T_THEME;
        if (ctr) {
            int32_t half = bw / 2, ext = (ratio - 500) * half / 500, x0 = 4 + half;
            cv_rrect(ext < 0 ? x0 + ext : x0 - (ext ? 0 : 1), by, ext < 0 ? -ext : ext < 2 ? 2 : ext, 3, 1, gc, T_BG);
        } else
            cv_rrect(4, by, fx < 3 ? 3 : fx, 3, 1, gc, T_BG);
    }
    cv_blit((uint32_t)gx, (uint32_t)gy);
}
static void seg_next(uint32_t n, int i)
{
    cell_seg_n = (uint8_t)(CARD_SEG_ON ? n : 0u);
    cell_seg_i = (uint8_t)(n ? i : 0);
}
static void sp_card_set(uint32_t c, const char *label, const char *val, const char *unit);
#if SMK_SCREEN
static uint8_t smk_cap_on;
static struct {
    char lb[12], v[24], u[6];
    uint16_t vc;
    uint8_t on;
} smk_cap[4] SMK_POOL;
#endif
static void draw_column(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon)
{
#if SMK_SCREEN
    if (smk_cap_on) {
        uint32_t q = c & 3u;
        smk_cap[q].on = !card_hide_next && (label[0] || val[0]);
        str_cpy(smk_cap[q].lb, smk_cap[q].on ? label : "", sizeof smk_cap[q].lb);
        str_cpy(smk_cap[q].v, smk_cap[q].on ? val : "", sizeof smk_cap[q].v);
        str_cpy(smk_cap[q].u, smk_cap[q].on && unit ? unit : "", sizeof smk_cap[q].u);
        smk_cap[q].vc = vc;
        (void)ratio, (void)icon;
        card_hide_next = 0;
        card_mk_next = card_mot_next = card_ctr_next = 0;
        card_why_next = 0;
        return;
    }
#endif
    if (grid_on == 4 || (grid_on == 3 && c == 0u) || (grid_on == 6 && c >= 2u)) {
        card_hide_next = 0;
        card_mk_next = card_mot_next = card_ctr_next = 0;
        return;
    }
    sp_card_set(c, card_hide_next ? "" : label, card_hide_next ? "" : val, unit);
    char key[64], l1[16];
    const char *l2 = label_split(label, l1);
    char v1[PV_LEN];
    const char *v2 = 0;
    int hot = c == ui.hot_col && ui.hot_t, named = fmt_named, mot = card_mot_next && label[0], strip, snap;
    uint8_t sig;
    uint16_t lc = hot ? T_ACCENT : T_MID;
    int32_t x, lx = 5, uw, room = COL_W - 8;
    const aafont_t *vf = &AF_M;
    uint32_t n, kn;
    int32_t kid = kc_tag(val, &kn);
    int mk = card_mk_next;
    int ctr = card_ctr_next && ratio >= 0;
    uint16_t gcol = T_THEME;
    if (ux.glob && !ux.bw) {
        gcol = grad_col(CARD_X(c) + COL_W / 2);
        if (vc == T_THEME)
            vc = gcol;
    }
    card_ctr_next = 0;
    const char *why = card_why_next;
    card_why_next = 0;
    if (card_hide_next) {
        card_hide_next = 0;
        card_mk_next = 0;
        card_mot_next = 0;
        fmt_named = 0;
        card_mot = (uint8_t)(card_mot & ~(1u << c));
        if (!ui.force && str_eq(ui.col[c], "\x7f"))
            return;
        str_cpy(ui.col[c], "\x7f", sizeof ui.col[c]);
        ui.roll[c].from[0] = 0;
        if (grid_on) {
            int32_t hx, hy, hw, hh;
            if (grid_on == 2 && grid_wide && c == 3u)
                return;
            grid_geo(c, &hx, &hy, &hw, &hh);
            if (!hw)
                return;
            cv_begin((uint32_t)hw, (uint32_t)hh, T_BG);
            cv_blit((uint32_t)hx, (uint32_t)hy);
            return;
        }
        cv_begin(COL_W, COL_H, T_BG);
        cv_blit((uint32_t)CARD_X(c), Y_LABEL);
        return;
    }
    if (grid_on) {
        int hot_g = c == ui.hot_col && ui.hot_t, ctr_g = ctr;
        if (named && ((grid_on == 1 && !UT_CARD_ENUM_BAR) || (grid_on == 5 && !UT_T2_ENUM_BAR)))
            ratio = -1;
        if (named && CARD_SEG_ON)
            ratio = -1;
        fmt_named = 0;
        card_mk_next = 0;
        card_mot_next = 0;
        card_ctr_next = 0;
        card_why_next = 0;
        card_mot = (uint8_t)((card_mot & ~(1u << c)) | (uint32_t)mot << c);
        grid_mot = (uint8_t)mot;
        if (str_eq(unit, label))
            unit = "";
        draw_card_grid(c, label, val, unit, vc, ratio, hot_g, ctr_g);
        grid_mot = 0;
        return;
    }
    fmt_named = 0;
    card_mk_next = 0;
    card_mot_next = 0;
    card_mot = (uint8_t)((card_mot & ~(1u << c)) | (uint32_t)mot << c);
    if (str_eq(unit, label))
        unit = "";
    icon = ICON_NONE;
    if (l2) {
        icon = ICON_NONE;
        ratio = -1;
        why = 0;
    }
    if (!l2) {
        uint32_t i;
        for (i = 0; val[i] && i < PV_LEN - 1u; i++)
            if (val[i] == '\n') {
                str_cpy(v1, val, i + 1u);
                v2 = val + i + 1;
                ratio = -1;
                why = 0;
                break;
            }
    }
    str_cpy(key, label, 12);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), val, PV_LEN);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), unit, 8);
    n = str_len(key);
    key[n] = (char)('A' + (vc & 15u));
    key[n + 1] = (char)('A' + ((vc >> 4) & 15u));
    key[n + 2] = (char)('A' + ((vc >> 8) & 15u));
    key[n + 3] = (char)('A' + (vc >> 12));
    key[n + 4] = (char)(' ' + (ratio < 0 ? 0 : 1 + ratio * (COL_W - 10) / 1000));
    key[n + 5] = (char)(icon == ICON_NONE ? '~' : '!' + icon % 90u);
    key[n + 6] = (char)('0' + hot + 2 * mot + 16 * mk + 32 * ctr);
    key[n + 7] = (char)(why ? '#' + (int)(str_hash(5u, why) & 31u) : '-');
    key[n + 8] = (char)(why ? '#' + (int)((str_hash(5u, why) >> 5) & 31u) : '-');
    key[n + 9] = 0;
    uw = unit[0] ? text_w(&AF_S, unit) : 0;
    if (!v2 && !l2 && kid < 0 && !why && text_w(&AF_S, val) + uw > room) {
        uint32_t i;
        for (i = 0; val[i] && i + 1u < PV_LEN; i++)
            if (val[i] == ' ') {
                str_cpy(v1, val, i + 1u);
                if (text_w(&AF_S, v1) <= room && text_w(&AF_S, val + i + 1) + uw <= room) {
                    v2 = val + i + 1;
                    ratio = -1;
                    break;
                }
            }
    }
    if (why)
        vf = &AF_S;
    if (v2 || text_w(vf, val) + uw > room || l2) {
        vf = &AF_S;
        if (!l2)
            CARD_HOOK(val, unit);
    }
    sig = (uint8_t)str_hash(str_hash(song.sel + TSEL->eng_req * 4u + ux.gen * 64u, label), unit);
    snap = ui.force || sig != ui.roll[c].sig;
    strip = !snap && str_eq(key, ui.col[c]);
    if (strip && !ui.roll[c].from[0])
        return;
    if (strip) {
        cv_begin(COL_W, ROLL_H, T_BG);
        cv_oy = -ROLL_Y;
    } else {
        char ov[PV_LEN];
        const char *k = ui.col[c];
        uint32_t i = 0;
        while (*k && *k != '|')
            k++;
        while (*k && k[1] && k[1] != '|' && i + 1u < sizeof ov)
            ov[i++] = *++k;
        ov[i] = 0;
        ui.roll[c].sig = sig;
        if (!str_eq(ov, val))
            roll_note(c, ov, val, snap || named || vf != &AF_M || kid >= 0);
        else if (snap)
            ui.roll[c].from[0] = 0;
        str_cpy(ui.col[c], key, sizeof ui.col[c]);
        cv_begin(COL_W, COL_H, T_BG);
    }
    if (label[0] || val[0]) {
        if (!strip && label[0]) {
            char dg[2] = {(char)('1' + c), 0};
            int wide = text_w(&AF_S, l2 ? (text_w(&AF_S, l1) > text_w(&AF_S, l2) ? l1 : l2) : label) > COL_W - 19;
            if (!wide) {
                cv_rrect(4, 4, 11, 11, 5, hot ? T_ACCENT : T_TEXT, T_BG);
                cv_text_in(4, 4 + HALF_UP(11 - AF_D_CAP_H) - AF_D_CAP_Y, 11, &AF_DOT, dg, T_BG, hot ? T_ACCENT : T_TEXT);
                lx = 17;
            } else
                lx = 5;
        }
        if (!strip && l2) {
            if (mot)
                lc = hot ? T_ACCENT : T_THEME;
            card_label_line(c, lx, 2, l1, hot, lc);
            card_label_line(c, lx, 15, l2, hot, lc);
        } else if (!strip && label[0]) {
            const aafont_t *lf = &AF_S;
            int32_t lw = text_w(lf, label), ix = lx, ly = v2 ? 2 : 3;
            if (lw > COL_W - 2 - lx)
                CARD_LABEL_HOOK(c, label, lw, COL_W - 2 - lx);
            int32_t cy = ly + AF_S_CAP_Y, chh = AF_S_CAP_H;
            uint32_t ic = ICON_NONE;
            if (mot && ix + ICON_CELL + ICON_GAP + lw > COL_W - 2)
                ix = COL_W - 2 - lw - ICON_GAP - ICON_CELL;
            if (FELUCCA_ICONS && ic != ICON_NONE && ix >= 1 && ix + ICON_CELL + ICON_GAP + lw <= COL_W - 2) {
                GFX_HOOK_ALIGN(ix, cy, ix, cy + chh, AL_V, "card icon on its label's line");
                lx = ix + cv_icon_in(ix, cy, 0, chh, ICON_CELL, ic,
                                     mot ? (hot ? T_ACCENT : T_THEME) : lc, T_BG) + ICON_GAP;
            }
            else if (mot)
                lc = hot ? T_ACCENT : T_THEME;
            text_trk = lbl_trk(lx, lf, label);
            if (hot && T_ACCENT == T_MID) {
                int32_t b[4], w;
                text_ink(lf, label, b);
                w = b[2] - b[0] + 4;
                if (w > COL_W + 1 - lx - b[0]) w = COL_W + 1 - lx - b[0];
                cv_rrect(lx + b[0] - 2, cy - 3, w, 15, 3, T_ACCENT, T_BG);
                GFX_HOOK_ALIGN(lx + b[0] - 2, cy - 3, lx + b[0] - 2 + w, 18, AL_HV,
                               "card label chip (MONO hot)");
                cv_text_on(lx, ly, lf, label, T_INK, T_ACCENT);
            } else
                cv_text_on(lx, ly, lf, label, lc, T_BG);
            text_trk = 0;
        }
        if (v2) {
            if (text_w(vf, v1) > room)
                CARD_VALUE_HOOK(c, v1, text_w(vf, v1), room);
            if (text_w(vf, v2) + uw > room)
                CARD_VALUE_HOOK(c, v2, text_w(vf, v2) + uw, room);
            cv_text_on(5, 15, vf, v1, vt(vc, T_BG), T_BG);
            x = cv_text_on(5, 28, vf, v2, vt(vc, T_BG), T_BG);
        } else if (kid >= 0)
            x = cv_keycap(5, 20, (uint32_t)kid, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_KINK, T_BG);
        else if (vf == &AF_M) {
            if (!ui.roll[c].from[0] && val[0])
                GFX_HOOK_ALIGN(0, ROLL_Y, COL_W, ROLL_Y + ROLL_H, AL_V, "card value in its roll window");
            x = roll_text(c, 5, 17, val, vt(vc, T_BG));
        } else {
            if (text_w(vf, val) + uw > room)
                CARD_VALUE_HOOK(c, val, text_w(vf, val) + uw, room);
            x = cv_text_on(5, l2 ? 28 : why ? 17 : 20, vf, val, vt(vc, T_BG), T_BG);
        }
        if (unit[0]) {
            GFX_HOOK_ALIGN(0, 0, 0, vf == &AF_M ? 17 + AF_M.asc : (l2 || v2 ? 28 : 20) + AF_S.asc, AL_B, "card unit on its value's baseline");
            cv_text_on(x, l2 || v2 ? 28 : 20, &AF_S, unit, T_MID, T_BG);
        }
        if (!strip && why) {
            GFX_HOOK_ALIGN(0, 28, 0, 28 + AF_S.asc, AL_B, "card reason under its value");
            cv_text_fit(5, 28, &AF_S, why, T_MID, T_BG, room + 1);
        }
        if (!strip && ratio >= 0 && !why) {
            int32_t gw = COL_W - 10, fx = ratio * gw / 1000;
            if (ctr) {
                int32_t half = gw / 2, ext = (ratio - 500) * half / 500, x0 = 5 + half;
                cv_rrect(ext < 0 ? x0 + ext : x0 - (ext ? 0 : 1), 38, ext < 0 ? -ext : ext < 2 ? 2 : ext, 3, 1, hot ? T_ACCENT : vc == T_DIM ? T_DIM : gcol, T_BG);
            } else
            cv_rrect(5, 38, fx < 3 ? 3 : fx, 3, 1, hot ? T_ACCENT : vc == T_DIM ? T_DIM : gcol, T_BG);
        }
        if (!strip && mk)
            cv_rrect(5, 42, 7, 2, 1, T_ACCENT, T_BG);
    }
    cv_oy = 0;
    cv_blit((uint32_t)CARD_X(c), Y_LABEL + (strip ? ROLL_Y : 0));
}

static const char *clock_why(int clk_card)
{
    uint32_t st = clock_state(), s = clock_src();
    if (song.g[G_CLOCK] == CLK_AUTO && clk_card)
        return val_shown(&GP[G_CLOCK], GP[G_CLOCK].names[s]);
    return !st ? 0 : st == 2u ? "NO CLK" : s == 1u ? "USB" : "TRS MIDI";
}

static void draw_column_hide(uint32_t c)
{
    card_hide_next = 1;
    draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
}
static int twin_card_hidden(const track_t *t, const int16_t *vp)
{
    if (vp == &t->p[P_CUT2] || vp == &t->p[P_RES2] || vp == &t->p[P_DRV2] || vp == &t->p[P_BLEND])
        return !twin_on(t);
    if (vp == &XV(t, X_E2BLD) || vp == &XV(t, X_E2DRV) || vp == &XV(t, X_CYCUT2) || vp == &XV(t, X_L2RES2) || vp == &XV(t, X_L2BLD))
        return !twin_on(t);
    if (vp == &XV(t, X_BGUARD))
        return t->p[P_TWTYPE] != TT_LADDER && t->p[P_TWTYPE] != TT_COMB;
    if (vp >= &XV(t, X_ROUTE) && vp <= &XV(t, X_LFO2))
        return !twin_on(t) || (t->p[P_TWTYPE] == TT_COMB && (vp == &XV(t, X_LINK) || vp == &XV(t, X_KTRK2)));
    return 0;
}
static int32_t twin_card(const track_t *t, const int16_t *vp, const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    int comb = t->p[P_TWTYPE] == TT_COMB;
    if (d->fmt == F_ENUM && d->names && (vp == &t->p[P_TWTYPE] || (vp >= &XV(t, 0) && vp <= &XV(t, NX - 1)))) {
        str_cpy(val, d->names[clamp(v, d->min, d->max)], PV_LEN);
        if (d->unit)
            *unit = d->unit;
        if (vp == &t->p[P_TWTYPE])
            return -1;
        return d->max < 2 ? -1 : RATIO(d, enum_rank(d, v));
    }
    if (vp == &t->p[P_DRV2])
        return v * 1000 / 127;
    if (vp == &t->p[P_BLEND]) {
        if (v <= -64) {
            str_cpy(val, "MULTI", 12);
        } else if (v >= 63) {
            str_cpy(val, "TWIN", 12);
        } else if (!v) {
            str_cpy(val, "BOTH", 12);
        } else {
            char b[8];
            fmt_int(b, v < 0 ? -v * 100 / 64 : v * 100 / 63);
            str_cpy(val, v < 0 ? "MULTI\n" : "TWIN\n", 12);
            str_cpy(val + str_len(val), b, 5);
            str_cpy(val + str_len(val), "%", 2);
        }
        *unit = "";
        card_ctr_next = 1;
        return 500 + v * 500 / (v < 0 ? 64 : 63);
    }
    if (vp == &t->p[P_CUT2] && (comb || XV(t, X_LINK))) {
        card_ctr_next = 1;
        return 500 + clamp(v, d->min, d->max) * 500 / (comb ? 24 : TW_OFF_MAX);
    }
    if (vp == &t->p[P_RES2] && comb) {
        card_ctr_next = 1;
        return 500 + clamp(v, -64, 63) * 500 / (v < 0 ? 64 : 63);
    }
    return -2;
}
static int card_hidden_vp(const int16_t *vp)
{
    const track_t *t = TSEL;
    if (!vp)
        return 0;
    if (mods_fade_vp(vp))
        return 1;
    if (twin_card_hidden(t, vp))
        return 1;
    if (vp == &song.g[G_BPM] && clock_src())
        return 1;
    if (vp == &song.bm && duell_mode == DM_SPLIT)
        return 1;
    if (vp >= song.cp && vp < song.cp + 4 && (duell_mode == DM_SPLIT || (vp != &song.cp[1] && !song.cp[1])))
        return 1;
    if (vp == &song.ms[0] && duell_mode == DM_SPLIT)
        return 1;
    if (duell_mode_req == DM_SPLIT && (vp == &t->p[P_PAN] || vp == &t->p[P_SPRD] || vp == &XV(t, X_CYPAN)))
        return 1;
    if (vp >= song.g && vp < song.g + G_COUNT && dly_mode_why((uint32_t)(vp - song.g)))
        return 1;
    if (vp >= &t->p[P_IA] && vp <= &t->p[P_IMIX] && vp != &t->p[P_ITYPE] && !t->p[P_ITYPE])
        return 1;
    if (duck_forced(t) && vp == &t->p[P_DKSRC])
        return 1;
    if (duck_off(t) && (vp == &t->p[P_DKRATE] || vp == &t->p[P_DKTHR] || vp == &t->p[P_DKDEP] || vp == &t->p[P_DKATK] || vp == &t->p[P_DKRLS] || vp == &t->p[P_DKCRV]))
        return 1;
    if (vp == &XV(t, X_STRUM) && !strum_acts(t))
        return 1;
    if (vp == &t->p[P_PRIO] && t->p[P_VOICE] == V_POLY)
        return 1;
    if (vp == &XV(t, X_UNI) && t->p[P_VOICE] == V_POLY && !stk_eng(eng_idx(t->eng_req)))
        return 1;
    if (vp == &t->p[P_DETUNE] && !uni_of(t->p, eng_idx(t->eng_req)))
        return 1;
    if (vp == &t->p[P_SPRD] && t->p[P_VOICE] != V_POLY && !UNI_STACKED(t->p))
        return 1;
    if ((vp == &t->p[P_ED_SHP] || vp == &t->p[P_LD_SHP] || vp == &t->p[P_E2SHP] || vp == &t->p[P_L2SHP]) && mod_shp_inert(t))
        return 1;
    if (ENGINES[t->eng_req % NENGINES] == &ENG_ANALOG && ((vp == &t->p[P_E7] && !an_pw(t->p)) || (vp == &t->p[P_E5] && !an_has(t->p, AW_FOLD))))
        return 1;
    if (ENGINES[t->eng_req % NENGINES] == &ENG_LOFI && vp == &t->p[P_E2] && t->p[P_E1] != RW_PLS)
        return 1;
#if SMK_SCREEN
    if ((vp == &song.g[G_SHPITCH] || vp == &song.g[G_SHMOD]) && song.g[G_RTYPE] != 3)
        return 1;
    if (vp == &t->p[P_ATGT] && ENGINES[eng_idx(t->eng_req)]->atgt == ATG_NONE)
        return 1;
#endif
    return (vp == &t->p[P_LRATE] && t->p[P_LSYNC]) || (vp == &t->p[P_L2RATE] && t->p[P_L2SYNC]);
}

static int byp_card(const page_t *pg, const int16_t *vp)
{
    static const struct { const char *title; uint16_t part; uint8_t sh; } B[] = {
        {"MULTI FILTER 1/2", BY_MULTI, 0}, {"MULTI FILTER 2/2", BY_MULTI, 0}, {"TWIN FILTER", BY_TWIN, 0}, {"TWIN MOD", BY_TWIN, 0},
        {"LFO 1", BY_LFO1, 0}, {"LFO 1 TRIG", BY_LFO1, 0}, {"LFO 1 DEST", BY_LFO1, 0},
        {"LFO 2", BY_LFO2, 0}, {"LFO 2 TRIG", BY_LFO2, 0}, {"LFO 2 DEST", BY_LFO2, 0},
        {"ENV 2", BY_ENV2, 0}, {"ENV 2 DEST", BY_ENV2, 0}, {"CYCLE ENV 1/2", BY_CYC, 0}, {"CYCLE ENV 2/2", BY_CYC, 0},
        {"INSERT 1/2", BY_INS, 0}, {"INSERT 2/2", BY_INS, 0}, {"EQ 1/2", BY_EQ, 0}, {"EQ 2/2", BY_EQ, 0},
        {"DUCK 1/2", BY_DUCK, 0}, {"DUCK 2/2", BY_DUCK, 0}, {"SEND FX", BY_SEND, 0},
        {"CHORUS", 0, BYS_CHO}, {"DELAY 1/2", 0, BYS_DLY}, {"DELAY 2/2", 0, BYS_DLY}, {"REVERB", 0, BYS_REV}, {"SHIMMER", 0, BYS_REV},
        {MASTER_PAGE_TITLE, 0, BYS_MST}, {"COMPRESSOR", 0, BYS_CMP}};
    uint32_t i;
    const track_t *t = TSEL;
    if (!(byp_m[0] | byp_m[1] | byp_sh))
        return 0;
    if (str_eq(pg->title, "FX"))
        return vp == &t->p[P_DIST] ? (byp_m[song.sel & 1u] & BY_SAT) != 0u : (byp_m[song.sel & 1u] & BY_SEND) != 0u;
    for (i = 0; i < sizeof B / sizeof B[0]; i++)
        if (str_eq(pg->title, B[i].title))
            return (byp_m[song.sel & 1u] & B[i].part) != 0u || (byp_sh & B[i].sh) != 0u;
    return 0;
}

static void draw_act_column(uint32_t c, const char *label, uint16_t vc, uint32_t icon)
{
    int picked = act_col() == c + 1u;
    draw_column(c, label, picked || AREA_ON ? "[OCT+]" : "--", "", picked ? (act_ready() ? T_ACCENT : T_DIM) : vc, -1, icon);
}

static void sound_name(const track_t *t, char *b)
{
    b[0] = 0;
    if (t->user)
        sl_name((uint32_t)t->user - 1u, b);
    else
        str_cpy(b, ds_name(t->eng_req % NENGINES, t->preset), 16);
}

static void sound_label(const track_t *t, char *b)
{
    uint32_t sl = slot_of(t);
    b[0] = 0;
    if (sl < UP_SLOTS) {
        up_slot_label(b, sl);
        str_cpy(b + str_len(b), " ", 2);
    }
    sound_name(t, b + str_len(b));
}

#define FT_R 232
static int foot_arp_page(void)
{
    return !ui.layer && !ui.perf && !page_over && cur_page()->fam == FAM_ARP;
}
static uint32_t off_screen(void)
{
    if (ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || (ui.perf && !ui.layer))
        return 0;
    return ui.layer ? off_layer(ui.layer) : off_module(cur_page());
}
static int foot_steps(void)
{
    if (off_screen())
        return 0;
    if (ui.layer)
        return ui.layer == LAYER_SEQ;
    if (ui.perf || page_over || ui.guide)
        return 0;
    if (cur_page()->graph == GR_ROLL || cur_page()->graph == GR_SEQHELP)
        return 0;
    return cur_page()->fam == FAM_SEQ || (cur_page()->fam == FAM_ARP && arp_mode(TSEL) == AM_SEQ);
}
static uint32_t foot_playhead(const track_t *t)
{
    uint32_t k;
    if (foot_arp_page()) {
        uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
        if (!t->nheld || t->arp_idx == 0xFFFFFFFFu)
            return 0xFFu;
        k = arp_seq_pos(t, len, &k);
    } else {
        if (!song.playing)
            return 0xFFu;
        k = t->seq_idx;
    }
    return k / 16u == ui.bank ? k : 0xFFu;
}
#define FOOT_CT_R UT_FOOT_CT_R
static uint32_t foot_names(void)
{
    const page_t *pg = cur_page();
    if (ui.guide)
        return 0u;
    if (ui.uboot || name_on())
        return 3u;
    if (screen_global() || badge_lit() == (1u << NSHOWN) - 1u)
        return 0u;
    if (ui.layer)
        return 3u;
    return pg->graph == GR_ENGINE ? 2u : pg->graph == GR_BROWSE ? 1u : 3u;
}
static int32_t foot_scroll(const char *s, int32_t w)
{
    int32_t over = text_w(&AF_S, s) - w, cyc, t;
    if (over <= 0 || w <= 0 || (ui_prefs & PREF_ANIM_OFF))
        return 0;
    cyc = 1200 + over * 40 + 1200;
    t = (int32_t)(fm1_ms % (uint32_t)cyc);
    return t < 1200 ? 0 : t < 1200 + over * 40 ? (t - 1200) / 40 : over;
}
static uint8_t foot_ed;
static uint32_t foot_ed_t;
static uint32_t snd_differs(const track_t *t, uint32_t ext)
{
    int16_t v[EXT_P_LEN];
    uint32_t sl, i;
    if ((sl = slot_of(t)) >= UP_SLOTS)
        return 2u;
    sl_values(sl, v);
    (void)mod_legacy_move_p(v);
    mod_preselect_p(v);
    (void)mod_compact_p(v);
    if (!up_used(sl) && sl_engine(sl) == ENGI_FM6)
        (void)fm6_env_of_slot(v);
    for (i = 0; i < (ext ? EXT_P_LEN : P_COUNT); i++)
        if (i < P_COUNT ? !param_kept(i) && t->p[i] != v[i] : i >= XW_BASE && t->p[i] != v[i])
            return 1u;
    return 0u;
}
static void foot_edited(const track_t *t)
{
    if (fm1_ms - foot_ed_t >= 200u) {
        foot_ed_t = fm1_ms;
        foot_ed = snd_differs(t, 1u) == 1u;
    }
}
static void draw_foot(void)
{
    char s[48], pn[20], ti[28], ct[8], ln[56], pfl[24], pfr[24];
    const track_t *t = TSEL;
    uint32_t sig;
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    const char *ename = e->name, *save_hint;
#if SMK_SCREEN
    if (!ui.menu && !ui.layer && !ui.perf && cur_page()->graph == GR_MOD)
        ename = song.sel ? "PART 2" : "PART 1";
#endif
    int32_t ctp, rdot;
    uint32_t fnm;
    int foot_short;
#if SMK_SCREEN
    if (SMK_OWN_GRID(grid_on))
        return;
#endif
    pfl[0] = pfr[0] = 0;
    if (!ui.ml.on && !ui.layer && !ui.guide && grid_on != 16)
        (void)perf_foot(pfl, pfr);
    sound_label(t, pn);
    if ((foot_mu >> song.sel) & 1u) {
        char mn[16];
        project_cur_name(mn);
        if (mn[0])
            str_cpy(pn, mn, sizeof pn);
    }
    else {
        foot_edited(t);
        if (foot_ed && pn[0])
            str_cpy(pn + str_len(pn), " *", (uint32_t)sizeof pn - str_len(pn));
    }
    if (ui.layer) {
        layer_foot_title(ti, ct);
    } else if (ui.guide) {
        ti[0] = 0;
        fmt_int(ct, ui.guide_menu ? (int32_t)ui.guide - 3 : (int32_t)ui.guide);
        str_cpy(ct + str_len(ct), "/", (uint32_t)sizeof ct - str_len(ct));
        fmt_int(ct + str_len(ct), ui.guide_menu ? (int32_t)GUIDE_N - 3 : (int32_t)GUIDE_N);
    } else {
        page_parts(ti, ct);
    }
    str_cpy(s, eng_shown(ename), sizeof s);
    s[str_len(s) + 1u] = 0;
    s[str_len(s)] = (char)('1' + song.sel);
    str_cpy(s + str_len(s), pn, 20);
    str_cpy(s + str_len(s), ct, sizeof ct);
    sig = str_hash(0x9E3779B9u, s) + (uint32_t)ui.layer * 4177u + (song.rec ? ((song.rec >> song.sel) & 1u ? 0x2B1Fu : 0x3C27u) : 0u);
    if (foot_steps()) {
        uint32_t ph = foot_playhead(t);
        sig += 0x57E9u + ph * 97u + (song.seq_mode && !foot_arp_page() ? ui.cursor : 0xFFu) * 3001u + steps_hash(t) + ui.bank * 7u + (uint32_t)t->p[P_SLEN] * 13u;
    }
    save_hint = !ui.ml.on && !ui.layer && !off_screen() && !ui.guide && (grid_on != 16 || UT_T3_HINT) && (cur_page()->graph == GR_PATS || cur_page()->graph == GR_SLOTS || cur_page()->graph == GR_BROWSE)
                    ? (cur_page()->graph == GR_PATS ? "Hold SAVE = save pattern" : cur_page()->graph == GR_BROWSE ? "Hold SAVE = save patch" : "Hold SAVE = save multi") : 0;
    if (save_hint)
        sig = str_hash(sig + 0x5A7Eu, save_hint);
    if (ui.ml.on) {
        ml_line(ln);
        sig += str_hash(0x1EA2u, ln);
    }
    if (pfl[0])
        sig = str_hash(str_hash(sig + 0x9E2Fu, pfl), pfr);
    sig += (uint32_t)batt_shown() * 7777u;
    fnm = foot_names();
    sig += fnm * 3571u;
    ctp = FOOT_CT_R * 16 - (ct[0] ? text_w16(&AF_S, ct) : 0);
    rdot = foot_rec_dot(ctp);
    {
        int32_t pen = UT_FOOT_X * 16 + ((fnm & 1u) ? text_w16(&AF_S, eng_shown(ename)) + UT_FOOT_WORD_GAP * 16 : 0);
        int32_t nw = (rdot ? rdot : (ctp >> 4)) - UT_FOOT_WORD_GAP - (pen >> 4);
        sig += (uint32_t)foot_scroll(pn, nw) * 131u;
    }
    if (!ui.force && sig == ui.foot_sig)
        return;
    ui.foot_sig = sig;
    foot_short = (grid_on == 1 || grid_on == 3 || grid_on == 4 || grid_on == 5 || grid_on == 7 || grid_on == 9 || grid_on == 10 || grid_on == 11 || grid_on == 12 || grid_on == 13 || grid_on == 14 || grid_on == 15 || grid_on == 16 || grid_on == 17 || ui.guide) && !ui.ml.on && !pfl[0] && !save_hint && !foot_steps();
    if (ui.ml.on && ui.menu != 4)
        foot_short = 0;
    cv_begin(240, foot_short ? H_FOOT - 15 : pfl[0] ? H_FOOT + 15 : H_FOOT, T_BG);
    cv_oy = foot_short ? -15 : pfl[0] ? 15 : 0;
    if (ui.ml.on && ui.menu != 4) {
        khint_t kh = {KC_OCTUP, "DONE"};
        int32_t kw = kh_w(KC_OCTUP, "DONE");
        cv_free_text(8, 2, &AF_S, ln, T_ACCENT, T_BG, 232 - kw - 8 - 8);
        cv_key_row(232 - kw, 232, 2, &kh, 1, 1u, T_BG);
    } else if (pfl[0]) {
        cv_oy = 0;
        cv_text(8, 0, &AF_S, pfl, T_MID);
        cv_text(8, 13, &AF_S, pfr, T_MID);
        cv_oy = 15;
    } else if (save_hint) {
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "footer save hint centred");
        cv_text_in(0, 2, 240, &AF_S, save_hint, T_DIM, T_BG);
    } else if (foot_steps()) {
        uint32_t i, ph = foot_playhead(t);
        if ((ui.bank + 1u) * 16u <= (uint32_t)t->p[P_SLEN])
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_CELLS | AL_N(16), "footer step bars centred");
        for (i = 0; i < 16u; i++) {
            uint32_t si = ui.bank * 16u + i;
            int32_t sx = bar_x(i);
            const step_t *st = &seq_steps(t)[si];
            if (si >= (uint32_t)t->p[P_SLEN])
                continue;
            if (step_on(st))
                cv_rrect(sx, 1, 9, 11, 2, (st->flags & SF_ACCENT) ? T_ACCENT : T_THEME, T_BG);
            else
                cv_rrect(sx, 9, 9, 3, 1, st->time == ST_TIE ? T_MID : T_DIM, T_BG);
            if (song.seq_mode && !foot_arp_page() && si == ui.cursor)
                cv_rect(sx, 14, 9, 2, T_ACCENT);
            else if (si == ph)
                cv_rect(sx, 14, 9, 2, T_TEXT);
        }
    }
    {
        int32_t fy = UT_FOOT_BASE - Y_FOOT - AF_S_CAP_Y - AF_S_CAP_H + 1, pen = UT_FOOT_X * 16, nr = rdot ? rdot : (ctp >> 4), nx, nw;
        nr -= UT_FOOT_WORD_GAP;
        if (fnm & 1u)
            pen += text_w16(&AF_S, eng_shown(ename)) + UT_FOOT_WORD_GAP * 16;
        nx = pen >> 4;
        nw = nr - nx;
        if (fnm & 2u) {
            cv_scroll = 1;
            cv_text_x16(pen - foot_scroll(pn, nw) * 16, fy, &AF_S, pn, T_TEXT, T_BG);
            cv_scroll = 0;
            cv_rect(0, fy, nx, 20, T_BG);
            cv_rect(nr, fy, 240 - nr, 20, T_BG);
        }
        if (fnm & 1u)
            cv_text_x16(UT_FOOT_X * 16, fy, &AF_S, eng_shown(ename), vt(T_PTHEME(song.sel), T_BG), T_BG);
        foot_rec_mark(ctp);
        if (ct[0])
            cv_text_x16(ctp, fy, &AF_S, ct, T_MID, T_BG);
        draw_battery();
    }
    cv_oy = 0;
    cv_blit(0, foot_short ? Y_FOOT + 15 : pfl[0] ? Y_FOOT - 15 : Y_FOOT);
}
static void engine_card(uint32_t c)
{
    uint32_t e = TSEL->eng_req % NENGINES;
    if (grid_on == 5 || grid_on == 15) {
        char key[16];
        uint32_t h, i, hot = c == ui.hot_col && ui.hot_t;
        const char *nm = eng_shown(ENGINES[e]->name);
        uint16_t lc = hot ? T_ACCENT : T_MID;
        int32_t base = UT_T2_ROW_BASE - UT_T2_ROW_Y, dy = base - AF_M_CAP_H + 1;
        h = str_hash(0x7Eu, nm) + hot * 31u + ux.gen * 3u;
        for (i = 0; i < 8u; i++)
            key[i] = (char)('A' + ((h >> (4u * i)) & 15u));
        key[8] = 0;
        if (!ui.force && str_eq(ui.col[0], key))
            return;
        str_cpy(ui.col[0], key, sizeof ui.col[0]);
        cv_begin(240, UT_T2_ROW_H, T_BG);
        cv_rrect(UT_T2_ROW_DOT_X, dy, AF_M_CAP_H, AF_M_CAP_H, AF_M_CAP_H / 2, lc, T_BG);
        cv_text_in(UT_T2_ROW_DOT_X, dy + HALF_UP(AF_M_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_M_CAP_H, &AF_DOT, "1", T_BG, lc);
        cv_text_on(UT_T2_ROW_NAME_X, UT_TY(M, base), &AF_M, nm, lc, T_BG);
        cv_blit(0, UT_T2_ROW_Y);
        return;
    }
    draw_column(c, "ENGINE", eng_shown(ENGINES[e]->name), "", VAL(c), (int32_t)eng_rank(e) * 1000 / (NENG_SHOWN > 1 ? NENG_SHOWN - 1 : 1), engine_icon(ENGINES[e]->name));
}
#if SMK_SCREEN
static int smk_twin_page(const page_t *pg);
static int smk_stack_page(const page_t *pg);
static void smk_stack_draw(void);
#endif
static int page_compacts(const page_t *pg)
{
    uint32_t g = pg->graph;
#if SMK_SCREEN
    if (smk_twin_page(pg) || pg->g8)
        return 0;
#endif
    if (ui.layer || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL && pg->scope != SC_ENGINE))
        return 0;
    if (g == GR_EVENTS || g == GR_TOOLS || g == GR_ENGINE || g == GR_BROWSE || g == GR_PATS || g == GR_SLOTS || g == GR_MOD || g == GR_ROLL || g == GR_GLO || fop_page(g))
        return 0;
    return !act_cols();
}
static int slot_hidden(const page_t *pg, uint32_t s)
{
    int16_t *vp;
    if (pg->scope == SC_MODS)
        return 0;
    if (pg->scope == SC_MACRO)
        return pg->graph == GR_MAC2 && s == 2u && (mods_off & MODS_SENDS);
    if (pg->graph == GR_TEMPO && s == TEMPO_TAP_SLOT)
        return clock_src() != 0;
#if SMK_SCREEN
    if (s == DUCK_LINK_SLOT && duck_midi_page(pg))
        return 0;
#endif
    if (pg->id[s] == P_DKRATE && duck_ctx_id(TSEL) == 0xFFu)
        return 1;
    if (s == DUCK_LINK_SLOT && duck_midi_page(pg))
        return 0;
    (void)page_desc(pg, s, &vp);
    return vp && card_hidden_vp(vp);
}
static int slot_blank(const page_t *pg, uint32_t s)
{
    int16_t *vp;
    const param_desc_t *d;
    if (pg->scope == SC_MODS || pg->scope == SC_MACRO)
        return 0;
    if ((pg->graph == GR_TEMPO && s == TEMPO_TAP_SLOT) || (s == DUCK_LINK_SLOT && duck_midi_page(pg)))
        return 0;
    d = page_desc(pg, s, &vp);
    return !d || !d->label || d->label[0] == '-';
}
static uint32_t page_cards(const page_t *pg, uint8_t vis[4])
{
    uint32_t s, n = 0, hid = 0;
    for (s = 0; s < 4u; s++)
        vis[s] = (uint8_t)s;
    if (!page_compacts(pg))
        return 4u;
    for (s = 0; s < 4u; s++)
        hid |= (uint32_t)slot_hidden(pg, s) << s;
    if (!hid)
        return 4u;
    for (s = 0; s < 4u; s++)
        if (!((hid >> s) & 1u) && !slot_blank(pg, s))
            vis[n++] = (uint8_t)s;
    for (s = n; s < 4u; s++)
        vis[s] = 0xFFu;
    return n;
}
static uint32_t knob_slot(const page_t *pg, uint32_t k)
{
    uint8_t vis[4];
    uint32_t n = page_cards(pg, vis);
    return k < n ? vis[k] : 0xFFu;
}
static int cells_page(const page_t *pg)
{
    uint32_t e = TSEL->eng_req % NENGINES;
    if (pg->scope == SC_MODS || pg->scope == SC_MACRO)
        return 1;
    if ((pg->graph != GR_NONE && pg->graph != GR_TEMPO) || (pg->scope != SC_TRACK && pg->scope != SC_ENGINE && pg->scope != SC_GLOBAL))
        return 0;
    return !(pg->scope == SC_ENGINE && (ENGINES[e] == &ENG_WHEEL || e == ENGI_FM6));
}
static int page_empty(const page_t *pg)
{
    uint32_t s, g = pg->graph;
#if SMK_SCREEN
    if (pg->g8)
        return 0;
#endif
    if (off_module(pg) || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL && pg->scope != SC_ENGINE))
        return 0;
    if (g == GR_EVENTS || g == GR_TOOLS || g == GR_ENGINE || g == GR_BROWSE || g == GR_PATS || g == GR_SLOTS || g == GR_MOD || g == GR_ROLL || g == GR_GLO || g == GR_SEQHELP || fop_page(g))
        return 0;
    for (s = 0; s < 4u; s++)
        if (!slot_blank(pg, s) && !slot_hidden(pg, s))
            return 0;
    return 1;
}
static int cells_plan(const page_t *pg)
{
    uint8_t vis[4], at[4];
    uint32_t c, n = page_cards(pg, vis), k = 0;
    int moved;
    for (c = 0; c < 4u; c++) {
        uint32_t s = c < n ? vis[c] : 0xFFu;
        at[c] = 0xFFu;
        if (s < 4u && !slot_blank(pg, s) && !slot_hidden(pg, s))
            at[c] = (uint8_t)k++;
    }
    moved = k != cell_n || at[0] != cell_at[0] || at[1] != cell_at[1] || at[2] != cell_at[2] || at[3] != cell_at[3];
    cell_n = (uint8_t)k;
    for (c = 0; c < 4u; c++)
        cell_at[c] = at[c];
    return moved;
}
static int area_page(const page_t *pg)
{
    uint32_t g = pg->graph;
    return g == GR_ARP || g == GR_EVENTS || g == GR_ROLL || pg->scope == SC_SCALE || g == GR_CHORD || g == GR_BROWSE || g == GR_PATS || g == GR_SLOTS;
}
static int area_plan(const page_t *pg, uint32_t g)
{
    uint8_t vis[4];
    uint32_t cols = 3u, s, c, n, slots = 0;
    int two = 0, moved;
    if (g == 16u && (pg->scope == SC_SCALE || pg->graph == GR_PATS || pg->graph == GR_SLOTS))
        cols = 2u;
    else if (g == 16u && (pg->graph == GR_EVENTS || pg->graph == GR_ROLL || pg->graph == GR_BROWSE || pg->scope == SC_PERF))
        cols = 3u;
    else {
        for (s = 1; s < 4u; s++)
            slots += !slot_blank(pg, s);
        cols = g == 5u || slots >= 3u ? 3u : 2u;
        n = page_cards(pg, vis);
        for (c = 1; c < 4u && c < n; c++) {
            int16_t *vp;
            const param_desc_t *d;
            const char *lb;
            char one[24], l1[24];
            s = vis[c];
            if (s >= 4u || slot_blank(pg, s) || slot_hidden(pg, s))
                continue;
            d = page_desc(pg, s, &vp);
            if (!d)
                continue;
            lb = quick_label(pg, s) ? quick_label(pg, s) : desc_shown(d);
            two |= area_label_lines(lb, one, l1, (cols == 2u ? UT_A_W2 : UT_A_W3) - UT_A_PAD - UT_A_LBL_DX - UT_A_LBL_PAD_R) != 0;
        }
    }
    if (g == 5u)
        two = 0;
    moved = cols != area_cols || (uint8_t)two != area_two;
    area_cols = (uint8_t)cols;
    area_two = (uint8_t)two;
    return moved;
}
static int eng_cells(const page_t *pg)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    return pg->graph == GR_ENGINE && (e == &ENG_LOFI || e == &ENG_NOISE);
}
static void eng_gaps(void)
{
    lcd_fill(0, UT_T2_ROW_Y + UT_T2_ROW_H, 240, UT_T2_GR_Y - UT_T2_ROW_Y - UT_T2_ROW_H, T_BG);
    if (grid_on == 15) {
        uint32_t y1 = UT_T8E_Y0 + UT_T8E_H, y2 = UT_T8E_Y0 + UT_T8E_DY;
        lcd_fill(0, UT_T8E_Y0, UT_T8_X0, UT_T2_CELL_Y + UT_T2_CELL_H - UT_T8E_Y0, T_BG);
        lcd_fill(UT_T8_X0 + UT_T8_WIDE, UT_T8E_Y0, 240 - UT_T8_X0 - UT_T8_WIDE, UT_T2_CELL_Y + UT_T2_CELL_H - UT_T8E_Y0, T_BG);
        if (cell_n < 2u)
            lcd_fill(UT_T8_X0, y1, UT_T8_WIDE, UT_T2_CELL_Y + UT_T2_CELL_H - y1, T_BG);
        else
            lcd_fill(UT_T8_X0, y1, UT_T8_WIDE, y2 - y1, T_BG);
        if (cell_n == 3u)
            lcd_fill(UT_T8_X0 + UT_T8_W, y2, UT_T8_DX - UT_T8_W, UT_T8E_H, T_BG);
    } else {
        uint32_t i, top = (uint32_t)(UT_A_CARD_Y - UT_A_LBL2_PITCH), bot = UT_A_CARD_Y + UT_A_CARD_H, end = UT_T2_CELL_Y + UT_T2_CELL_H;
        lcd_fill(0, UT_T2_GR_Y + UT_T2_GR_H, 240, top - UT_T2_GR_Y - UT_T2_GR_H, T_BG);
        lcd_fill(0, top, UT_A_X0, bot - top, T_BG);
        for (i = 0; i < 3u; i++) {
            uint32_t x = UT_A_X0 + UT_A_DX3 * i + UT_A_W3;
            lcd_fill(x, top, i < 2u ? UT_A_DX3 - UT_A_W3 : 240u - x, bot - top, T_BG);
        }
        if (end > bot)
            lcd_fill(0, bot, 240, end - bot, T_BG);
    }
}
#if SMK_SCREEN
#include "smk_screen.c"
#endif
static void draw_columns(void)
{
    uint32_t c, nvis;
    uint8_t vis[4];
    char val[PV_LEN];
    const char *unit;
    int32_t twin_rt;
#if SMK_SCREEN
    if (grid_on == SMK_GRID) {
        smk_twin_draw();
        return;
    }
    if (grid_on == SMK_G1GRID) {
        smk_g1_draw();
        return;
    }
    if (grid_on == SMK_PFGRID) {
        smk_perf_draw();
        return;
    }
    if (grid_on == SMK_STGRID && !smk_cap_on) {
        smk_stack_draw();
        return;
    }
#endif
    grid_wide = 0;
    (void)motion_mask(song.sel, card_mot_mask);
    if (off_module(cur_page()))
        return;
    if (cur_page()->graph == GR_SEQHELP)
        return;
    if (cur_page()->graph == GR_EVENTS) {
        const track_t *t = TSEL;
        uint16_t rw[EV_ROWS];
        uint32_t n, c = ev_cur(rw, &n), r = ev_row(n), k = c >> 8, step, id;
        int16_t v;
        char nm[32];
        const param_desc_t *d;
        if (k == EVK_TOP) {
            draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
            fmt_int(val, (int32_t)(motion_count(t) - motion_lock_count(t)));
            draw_column(1, "EVENT", val, "", T_MID, -1, ICON_NONE);
            fmt_int(val, (int32_t)motion_lock_count(t));
            draw_column(2, "LOCK", val, "", T_MID, -1, ICON_NONE);
            if (mods_off & MODS_SEQ)
                draw_column_hide(3);
            else {
                if (CARD_SEG_ON) {
                    cell_seg_n = 2;
                    cell_seg_i = (uint8_t)(motion_enabled(t) != 0);
                }
                draw_column(3, "PLAY", motion_enabled(t) ? "ON" : "OFF", "", VAL(3u), -1, motion_icon());
                cell_seg_n = cell_seg_i = 0;
            }
            return;
        }
        if (k == EVK_QNT) {
            draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
            fmt_int(val, (int32_t)ev_nudged(t));
            draw_column(1, "NUDGED", val, "", T_MID, -1, ICON_NONE);
            draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
            seg_next(2u, t->p[P_SQNT] != 0);
            draw_column(3, "QUANTIZE", t->p[P_SQNT] ? "ON" : "OFF", "", VAL(3u), -1, ICON_QUANTIZE);
            seg_next(0u, 0u);
            return;
        }
        if (k == EVK_ADD) {
            ev_fix();
            str_cpy(val, "ADD", sizeof val);
        } else {
            fmt_int(val, (int32_t)r - 1);
            str_cpy(val + str_len(val), "/", 4);
            fmt_int(val + str_len(val), (int32_t)n - 3);
        }
        step = ev_step_of(c);
        id = k == EVK_REC ? MOTION_TID(&motion.event[c & 0xFFu]) : k == EVK_ADD ? ui.ev_id :
             k == EVK_CHANCE ? EV_CHANCE : k == EVK_RATCH ? EV_RATCH : k == EVK_VEL ? EV_VEL : EV_NUDGE;
        draw_column(0, "ROW", val, "", VAL(0u), -1, ICON_AUTO);
        fmt_int(val, (int32_t)step + 1);
        draw_column(1, "STEP", val, "", k != EVK_ADD || step < (uint32_t)t->p[P_SLEN] ? VAL(1u) : T_DIM, -1, ICON_AUTO);
        if (!ev_id_ok(t, id)) {
            draw_column(2, "PARAM", "--", "", T_DIM, -1, ICON_AUTO);
            draw_column(3, "VALUE", "--", "", T_DIM, -1, ICON_AUTO);
            return;
        }
        ev_dest_name(t, id, nm, 1);
        draw_column(2, "PARAM", nm, "", k == EVK_REC || k == EVK_ADD ? VAL(2u) : T_MID, -1, ICON_AUTO);
        if (id == EV_NUDGE) {
            const step_t *cs = &t->step[step % NSTEP];
            int32_t sv = k == EVK_ADD ? ev_sadd(EVK_NUDGE) : step_nudge(cs);
            ev_nudge_fmt(val, sv);
            draw_column(3, "VALUE", val, "/16", k != EVK_ADD && ev_nudge_plays(t, cs) ? VAL(3u) : T_DIM, (sv + 8) * 66,
                        ICON_AUTO);
            return;
        }
        if (id == EV_VEL) {
            const step_t *cs = &t->step[step % NSTEP];
            int32_t sv = ev_sval(cs, EVK_VEL);
            if (k == EVK_ADD) {
                seg_next(2u, ui.ev_vel != 0);
                draw_column(3, "ROWS", ui.ev_vel ? "SHOWN" : "HIDDEN", "", T_DIM, -1, ICON_AUTO);
                seg_next(0u, 0u);
                return;
            }
            fmt_int(val, sv);
            draw_column(3, "VALUE", val, "", ev_vel_plays(cs) ? VAL(3u) : T_DIM, sv * 1000 / 127, ICON_LEVEL);
            return;
        }
        if (id == EV_CHANCE || id == EV_RATCH) {
            const step_t *cs = &t->step[step % NSTEP];
            uint32_t sk = ev_skind(id), sv = (uint32_t)(k == EVK_ADD ? ev_sadd(sk) : ev_sval(cs, sk));
            int plays = sk == EVK_CHANCE || (cs->time == ST_NOTE && cs->n);
            if (sk == EVK_CHANCE) {
                fmt_int(val, (int32_t)sv);
            } else {
                val[0] = 'x';
                val[1] = (char)('0' + sv);
                val[2] = 0;
            }
            draw_column(3, "VALUE", val, sk == EVK_CHANCE ? "%" : "", k != EVK_ADD && plays ? VAL(3u) : T_DIM,
                        sk == EVK_CHANCE ? (int32_t)sv * 10 : ((int32_t)sv - 1) * 333, sk == EVK_CHANCE ? ICON_PROB : ICON_X_REPEAT);
            return;
        }
        v = k == EVK_REC ? motion.event[c & 0xFFu].value : motion_base_value(t, id);
        d = lock_desc(t, id);
        param_format(d, v, val, &unit);
        draw_column(3, k == EVK_ADD ? "VALUE" : (motion.event[c & 0xFFu].param & MOTION_LOCK) ? "LOCK" : "AUTO", val, unit,
                    k != EVK_ADD ? VAL(3u) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        char part[8] = "PART 1";
        part[5] = (char)('1' + song.sel % NTRK);
        sp_card_set(0, "CLEAR PATTERN", part, "");
        sp_card_set(1, "INITIALIZE SOUND", part, "");
        sp_card_set(2, "RESTORE ALL PATCHES", up_count() ? "Every slot replaced" : "NOTHING TO RESTORE", "");
        sp_card_set(3, "", "", "");
        return;
    }
    if (cur_page()->scope == SC_PERF) {
        if (AREA_ON) {
            k1_after_next = "SELECT = BALANCE";
            k1_after_col = ux_mix(T_BASE_P1, T_TEXT, UT_GREY_PCT);
            k1_after_r = 0;
        }
        perf_cards();
        k1_after_next = 0;
        return;
    }
    if (cur_page()->scope == SC_MORPH) {
        uint32_t pi = song.sel, f = morph_fader_of(pi);
        int32_t g;
        if (cur_page()->graph == GR_MORPHSET) {
            seg_next(2u, (morph.cfg & MC_WILD) != 0u);
            draw_column(0, "SMART", morph.cfg & MC_WILD ? "WILD" : "ON", "", VAL(0u), -1, ICON_NONE);
            seg_next(2u, (morph.cfg & MC_ARP) != 0u);
            draw_column(1, "ARP", morph.cfg & MC_ARP ? "ON" : "OFF", "", VAL(1u), -1, ICON_NONE);
            seg_next(2u, (morph.cfg & MC_PIT) != 0u);
            draw_column(2, "PITCH", morph.cfg & MC_PIT ? "ON" : "OFF", "", VAL(2u), -1, ICON_NONE);
            seg_next(0u, 0u);
            draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
            return;
        }
        if (f == 0u || f == 127u)
            str_cpy(val, f ? "B" : "A", sizeof val);
        else
            fmt_int(val, (int32_t)f);
#if SMK_SCREEN
        {
            static uint32_t pn_sig;
            char nb[PV_LEN];
            int32_t gx, gy, gw, gh;
            uint32_t sig;
            sound_name(&trk[0], val);
            sound_name(&trk[1], nb);
            grid_geo(0, &gx, &gy, &gw, &gh);
            sig = str_hash(str_hash(ux.gen * 31u + (uint32_t)gw * 7u + (uint32_t)gy, val), nb);
            if (gw && (ui.force || sig != pn_sig)) {
                pn_sig = sig;
                cv_begin((uint32_t)gw, (uint32_t)gh, T_BG);
                cv_text_fit(4, UT_TY(T, gh / 2 - 3), &AF_T, val, vt(T_PTHEME(0), T_BG), T_BG, gw - 8);
                cv_text_fit(4, UT_TY(T, gh / 2 + 15), &AF_T, nb, vt(T_PTHEME(1), T_BG), T_BG, gw - 8);
                cv_blit((uint32_t)gx, (uint32_t)gy);
            }
        }
#else
        grid_big = (uint8_t)(grid_on != 0);
        draw_column(0, "MORPH", val, "", VAL(0u), (int32_t)f * 1000 / 127, ICON_MIX);
        grid_big = 0;
#endif
        g = morph_pending(0);
        seg_next(g ? 2u : 0u, g > 0);
        draw_column(1, "ROLL", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(1u), -1, ICON_NONE);
        g = morph_pending(1);
        seg_next(g ? 2u : 0u, g > 0);
        draw_column(2, "UNDO", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(2u), -1, ICON_NONE);
        seg_next(0u, 0u);
        fmt_int(val, (int32_t)morph_amount_of(pi));
        draw_column(3, "AMOUNT", val, "%", VAL(3u), (int32_t)morph_amount_of(pi) * 10, ICON_PROB);
        return;
    }
#if DUELL_TEST_MODE
    if (cur_page()->scope == SC_TEST) {
        uint32_t pi = song.sel, f = morph_fader_of(pi), mk = test_slot();
        int32_t g;
        if (f == 0u || f == 127u)
            str_cpy(val, f ? "B" : "A", sizeof val);
        else
            fmt_int(val, (int32_t)f);
        draw_column(0, "MORPH", val, "", VAL(0u), (int32_t)f * 1000 / 127, ICON_MIX);
        g = morph_pending(0);
        draw_column(1, "ROLL", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(1u), -1, ICON_NONE);
        if (mk < MU_SLOTS)
            mu_label(val, mk);
        else
            str_cpy(val, "--", sizeof val);
        draw_column(2, "LOAD", val, "", mk < MU_SLOTS ? VAL(2u) : T_DIM, -1, ICON_AUTO);
        draw_column(3, "RESET", "--", "", VAL(3u), -1, ICON_AUTO);
        return;
    }
#endif
    if (cur_page()->scope == SC_MACRO) {
        for (c = 0; c < 4u; c++)
            mac_card(c, (cur_page()->graph == GR_MAC2 ? 4u : 0u) + c);
        return;
    }
    if (cur_page()->scope == SC_FXSUM)
        return;
    if (cur_page()->scope == SC_MIDI) {
        {
            draw_column(0, ui.ml.on ? "DONE" : "LEARN", "[OCT+]", "", ui.ml.on || ml_act == 1u ? T_ACCENT : VAL(0u), -1, ICON_MIDI);
            draw_column(1, "CLEAR ALL", "[OCT+]", "", !ml_count() ? T_DIM : ml_act == 2u ? T_ACCENT : VAL(1u), -1, ICON_MIDI);
            for (c = 2; c < 4u; c++)
                draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
            return;
        }
    }
    if (cur_page()->scope == SC_SCALE) {
        const param_desc_t *ds = &SCALE_D, *dr = &ROOT_D;
        int16_t sv = (int16_t)clamp(scale_g, 0, ds->max), rv = (int16_t)clamp(root_g, 0, dr->max);
        param_format(ds, sv, val, &unit);
        if ((page_over || ui.layer) && text_w(&AF_S, val) > room_scale_card) {
            fmt_int(val, sv + 1);
            str_cpy(val + str_len(val), "/", 8u);
            fmt_int(val + str_len(val), (int32_t)ds->max + 1);
        }
        draw_column(0, "SCALE", val, unit, VAL(0u), RATIO(ds, enum_rank(ds, sv)), param_icon(ds, sv));
        param_format(dr, rv, val, &unit);
        if (CARD_SEG_ON && dr->fmt == F_ENUM && dr->max > dr->min) {
            cell_seg_n = (uint8_t)(dr->max - dr->min + 1);
            cell_seg_i = (uint8_t)clamp(enum_rank(dr, rv) - dr->min, 0, dr->max - dr->min);
        }
        draw_column(1, "ROOT", val, unit, VAL(1u), RATIO(dr, enum_rank(dr, rv)), param_icon(dr, rv));
        cell_seg_n = cell_seg_i = 0;
        if (!sv)
            draw_column_hide(2);
        else {
            if (CARD_SEG_ON) {
                cell_seg_n = OS_N;
                cell_seg_i = (uint8_t)(offscale_g % OS_N);
            }
            draw_column(2, "OFF-\nSCALE", N_OFFSCALE[offscale_g % OS_N], "", VAL(2u), -1, ICON_AUTO);
            cell_seg_n = cell_seg_i = 0;
        }
        draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
        return;
    }
    if (cur_page()->scope == SC_MODE) {
        uint32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
        draw_column(0, "MODE", DM_NAME[m], "", VAL(0u), (int32_t)m * 500, ICON_MIX);
        fmt_int(val, mix_xf);
        if (duell_mode_req == DM_LAYER)
            draw_column(1, "XFADE", val, "%", VAL(1u), (int32_t)mix_xf * 10, ICON_MIX);
        else
            draw_column_hide(1);
        if (mix_split)
            note_name(val, (uint32_t)mix_split - 1u);
        else
            str_cpy(val, "OFF", sizeof val);
        if (duell_mode_req == DM_LAYER)
            draw_column(2, "SPLIT", val, "", VAL(2u), mix_split ? ((int32_t)mix_split - 1) * 1000 / 127 : -1, ICON_MIX);
        else
            draw_column_hide(2);
        draw_column_hide(3);
        return;
    }
    if (cur_page()->graph == GR_BROWSE) {
        uint32_t total, cur = pl_cursor(&total), k = pl_cursor_slot();
        char sl[6];
        up_slot_label(sl, k < UP_SLOTS ? k : 0u);
        draw_column(0, "PATCH", k < UP_SLOTS ? sl : "--", "", VAL(0u), cur < total && total > 1u ? (int32_t)(cur * 1000u / (total - 1u)) : -1, ICON_NONE);
        if (CARD_SEG_ON) {
            cell_seg_n = (uint8_t)LIST_N;
            cell_seg_i = (uint8_t)list_mode();
        }
        draw_column(1, "TYPE", list_name(list_mode()), "", VAL(1u), -1, ICON_X_FOLDER);
        cell_seg_n = cell_seg_i = 0;
        draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);
        if (k < UP_SLOTS) {
            if (CARD_SEG_ON) {
                cell_seg_n = 2;
                cell_seg_i = (uint8_t)(list_fav(k) != 0);
            }
            draw_column(3, "FAV", list_fav(k) ? "ON" : "OFF", "", VAL(3u), -1, ICON_X_STAR);
            cell_seg_n = cell_seg_i = 0;
        } else
            draw_column_hide(3);
        return;
    }
    if (cur_page()->graph == GR_PATS) {
        uint32_t n = pat_count(), k = pat_pick();
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        draw_column(0, "SLOT", tag, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(n > 1u ? n - 1u : 1u), ICON_X_PATTERN);
        str_cpy(val, tag, sizeof val);
        str_cpy(val + str_len(val), " ", 2);
        str_cpy(val + str_len(val), nm, sizeof val - str_len(val));
        sp_card_set(0, "SLOT", val, "");
        draw_act_column(1, "LOAD", T_THEME, ICON_AUTO);
        draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);
        draw_column_hide(3);
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {
        uint32_t k = (uint32_t)(song.g[G_SLOT] - 1) % MU_SLOTS;
        int used = project_used(k);
        mu_label(val, k);
        draw_column(0, "SLOT", val, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(MU_SLOTS - 1u), ICON_AUTO);
        if (used) {
            char nm[13];
            project_name(k, nm);
            str_cpy(val + str_len(val), " ", 2);
            str_cpy(val + str_len(val), nm[0] ? nm : "USED", sizeof val - str_len(val));
            sp_card_set(0, "SLOT", val, "");
        }
        draw_act_column(1, "LOAD", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);
        draw_column_hide(3);
        return;
    }
    if (fop_page(cur_page()->graph)) {
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            uint32_t ic;
            int on;
            if (!fop_ok()) {
                draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
                continue;
            }
            on = fop_card(c, &lb, val, &u, &r, &ic);
            draw_column(c, label_shown(lb), val, u, on ? VAL(c) : T_DIM, r, ic);
        }
        return;
    }
    if (cur_page()->graph == GR_MOD) {
        const track_t *t = TSEL;
        uint32_t base = mod_page_base(cur_page()), id = MSLOT_ID(base + mod_ui_slot);
        int32_t s = morph_view(song.sel, id), d = morph_view(song.sel, id + 1u), a = morph_view(song.sel, id + 2u);
        uint8_t mks = s != t->p[id], mkd = d != t->p[id + 1u], mka = a != t->p[id + 2u];
        fmt_int(val, (int32_t)(base + mod_ui_slot) + 1);
        draw_column(0, "SLOT", val, "/12", VAL(0u), (int32_t)(base + mod_ui_slot) * 1000 / (NMSLOT - 1u),
                    mod_src_icon(MS_OFF));
        card_mk_next = mks;
        draw_column(1, "SOURCE", msrc_shown(s), "", s ? VAL(1u) : T_DIM, -1, mod_src_icon(s));
        card_mk_next = mkd;
        draw_column(2, "DEST", mod_dst_name(t, d), "", d && !mod_dst_why(t, d) ? VAL(2u) : T_DIM, -1, mod_dst_icon(t, d));
        param_format(mx_amt_desc(t, base + mod_ui_slot, s, d), a, val, &unit);
        card_mk_next = mka;
        draw_column(3, "AMOUNT", val, unit, a ? VAL(3u) : T_DIM, RATIO(&TP[id + 2u], a), mod_src_icon(MS_OFF));
        return;
    }
    if (cur_page()->scope == SC_STEP) {
        static const char *const TIME_N[3] = {"NOTE", "TIE", "REST"};
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        char u[8];
        uint32_t cnt = st->n, first = st->note[0];
        if (cnt) {
            note_name(val, first);
            u[0] = 0;
            if (cnt > 1) {
                str_cpy(u, "+", 8);
                fmt_int(u + 1, (int32_t)cnt - 1);
            }
        } else {
            str_cpy(val, "--", 12);
            u[0] = 0;
        }
        {
            static const char *const FLAG_N[4] = {"-", "ACCENT", "SLIDE", "ACCENT\nSLIDE"};
            char sn[8], sl[8];
            fmt_int(sn, (int32_t)ui.cursor + 1);
            str_cpy(sl, "/", 8);
            fmt_int(sl + 1, TSEL->p[P_SLEN]);
            draw_column(0, "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
            draw_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM, -1, ICON_AUTO);
            if (step_on(st)) {
                fmt_int(sn, (int32_t)note_len(TSEL, ui.cursor));
                draw_column(2, "LENGTH", sn, "", VAL(2u), -1, icon_for_label("LEN"));
            } else {
                if (CARD_SEG_ON) {
                    cell_seg_n = 3;
                    cell_seg_i = (uint8_t)(st->time % 3u);
                }
                draw_column(2, "TIME", TIME_N[st->time % 3u], "", VAL(2u), -1, ICON_AUTO);
                cell_seg_n = cell_seg_i = 0;
            }
            if (CARD_SEG_ON) {
                cell_seg_n = 4;
                cell_seg_i = (uint8_t)((st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u));
            }
            draw_column(3, "FLAG", FLAG_N[(st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u)], "",
                        VAL(3u), -1, ICON_AUTO);
            cell_seg_n = cell_seg_i = 0;
        }
        return;
    }
    nvis = page_cards(cur_page(), vis);
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        int32_t vv;
        uint32_t s = c < nvis ? vis[c] : 0xFFu;
        const param_desc_t *d;
        if (s == 0xFFu) {
            draw_column_hide(c);
            continue;
        }
        d = page_desc(cur_page(), s, &vp);
        if (cur_page()->graph == GR_ENGINE && s == 0u) {
            engine_card(c);
            continue;
        }
        if (cur_page()->graph == GR_TEMPO && s == TEMPO_TAP_SLOT) {
            uint32_t n = tempo_tapping();
            if (clock_src()) {
                draw_column_hide(c);
                continue;
            }
            if (n >= 2u)
                fmt_int(val, song.g[G_BPM]);
            else
                str_cpy(val, n ? "1" : "TAP", sizeof val);
            draw_column(c, "TAP", val, n >= 2u ? "BPM" : "", n ? T_ACCENT : VAL(c), -1, ICON_TEMPO);
            continue;
        }
        if (cur_page()->id[s] == P_DKRATE && duck_ctx_id(TSEL) == 0xFFu) {
            draw_column_hide(c);
            continue;
        }
        if (s == DUCK_LINK_SLOT && duck_midi_page(cur_page())) {
            draw_column(c, "SETUP", "SETTINGS", "", VAL(c), -1, ICON_MIDI);
            continue;
        }
        if (vp && card_hidden_vp(vp)) {
            draw_column_hide(c);
            continue;
        }
        if (!d || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
            continue;
        }
        if (cur_page()->graph == GR_TEMPO && s == 0u)
            card_why_next = clock_why(1);
        if ((act_cols() >> s) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        if (vp && byp_card(cur_page(), vp)) {
            draw_column(c, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d), "BYPASS", "", T_DIM, -1, param_icon(d, *vp));
            continue;
        }
        vv = card_vv(vp);
        param_format(d, (int16_t)vv, val, &unit);
        if (vp && vp == &XV(TSEL, X_STRUM) && vv <= 0) {
            str_cpy(val, "OFF", PV_LEN);
            unit = "";
        }
        card_mot_of(vp);
        if (CARD_SEG_ON && d->fmt == F_ENUM && d->max > d->min) {
            cell_seg_n = (uint8_t)enum_count(d);
            cell_seg_i = (uint8_t)enum_place(d, vv);
        }
        if (cur_page()->scope == SC_TRACK && cur_page()->graph != GR_MOD && (twin_rt = twin_card(TSEL, vp, d, vv, val, &unit)) != -2) {
            draw_column(c, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d), val, unit, VAL(c), twin_rt, param_icon(d, (int16_t)vv));
            cell_seg_n = cell_seg_i = 0;
            continue;
        }
        if (CARD_SEG_ON && d->fmt == F_ENUM && d->max > d->min) {    
            cell_seg_n = (uint8_t)enum_count(d);
            cell_seg_i = (uint8_t)enum_place(d, vv);
        }
        draw_column(c, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d), val, unit, VAL(c), d->fmt == F_ENUM && (d->max < 2 || d->names == N_ORDER) ? -1 : RATIO(d, enum_rank(d, (int16_t)vv)),
                    param_icon(d, (int16_t)vv));
        cell_seg_n = cell_seg_i = 0;
    }
}

#define SPLASH_MS 1200u
#define GUIDE_SPLASH_MS 500u
#define SPL_STEP_MS 66u
#define SPL_N 15
static uint8_t splash_on;
static uint8_t splash_guide;
static uint32_t splash_t0, splash_fr;
static void splash_logo_draw(int32_t y0, int32_t h)
{
#if BENCH_TRIM
    (void)y0, (void)h;
#else
    uint16_t tx = T_TEXT;
    uint32_t i, p = 0;
    uint8_t gray = (tx >> 11) == (tx & 31u);
    for (i = 0; i < (uint32_t)sizeof SPL_LOGO; i++) {
        uint32_t v = SPL_LOGO[i] >> 4, n = (SPL_LOGO[i] & 15u) + 1u, e = p + n;
        for (; v && p < e; p++) {
            int32_t py = SPL_LOGO_Y0 + (int32_t)(p / SPL_LOGO_W) - y0, px = SPL_LOGO_X0 + (int32_t)(p % SPL_LOGO_W), a = (int32_t)(v * 100u / 15u);
            uint16_t c;
            if (py < 0 || py >= h)
                continue;
            c = swap16(cv_px[py * 240 + px]);
            if (gray && (c >> 11) == (c & 31u)) {
                int32_t r = c >> 11, t = tx >> 11;
                cv_px[py * 240 + px] = swap16(ux_gray((uint32_t)(r + ((t - r) * a + 50) / 100)));
            } else
                cv_px[py * 240 + px] = swap16(ux_mix(c, tx, a));
        }
        p = e;
    }
#endif
}
static const khint_t ABOUT_KEYS[2] = {{KC_K1, "SCROLL"}, {KC_SELECT, "HEADINGS"}};   /* (DUELL 1.1: SELECT jumps to the next heading: the logo, ABOUT, CREDITS, LICENSES) */
#define ABOUT_KY 206
#define ABOUT_KDY 17
static void about_keys(int32_t y)
{
    cv_key_row(8, 232, y, ABOUT_KEYS, 2u, 3u, T_BG);
    cv_key_hint(8, y + ABOUT_KDY, KC_OCTDN, "BACK", 1, T_BG);
}
static void splash_frame(uint32_t st, int32_t hint_y)
{
    static const int32_t EDGE[4] = {0, 96, 192, 240};
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    uint16_t col[SPL_N];
    uint32_t band, x, j, m = st * 0x00800000u;
    int32_t j2;
    for (j = 0; j < (uint32_t)SPL_N; j++)
        col[j] = pl->hc ? pl->c[j >= (uint32_t)SPL_N / 2u ? 2 : 0]
                        : ux_mix(ux_mix(pl->c[0], pl->c[2], (int32_t)j * 100 / (SPL_N - 1)), T_BG, 18);
    for (band = 0; band < 3u; band++) {
        int32_t y0 = EDGE[band], h = EDGE[band + 1] - y0;
        cv_begin(240, (uint32_t)h, T_BG);
        cv_oy = -y0;
        for (j = 0; j < (uint32_t)SPL_N; j++) {
            int32_t px = 0, py = 0, pen = 0;
            j2 = (int32_t)j * 2 - (SPL_N - 1);
            for (x = 0; x < 240u; x += 2u) {
                uint32_t xt = x * 17895697u / 100u;
                int32_t mc = 120 + (sine_i(xt * 90u + m) * 22 >> 15);
                int32_t w = 170 + (sine_i(xt * 130u + m * 2u + 0x40000000u) * 40 >> 15);
                int32_t mo = clamp(((int32_t)x - 120) * 256 / 240 + 128 + (sine_i(m) >> 8), 0, 256);
                int32_t calm = sine_i(xt * 100u + j * 0x05000000u + m);
                int32_t rip = (sine_i(xt * 370u + j * 0x0C000000u + m * 3u) * 3 + sine_i(xt * 710u - j * 0x1B000000u + m * 5u) * 2) / 5;
                int32_t y = mc + j2 * w / (2 * (SPL_N - 1)) + (int32_t)(((int64_t)calm * 5 + (int64_t)rip * mo / 256 * 4) >> 15);
                if (pen)
                    cv_line(px, py, (int32_t)x, y, col[j]);
                px = (int32_t)x;
                py = y;
                pen = 1;
            }
        }
        cv_oy = -y0;
        splash_logo_draw(y0, h);
        if (hint_y)
            about_keys(hint_y);
        if (!hint_y && splash_guide && band == 2u) {       
            static const khint_t FIRST[2] = {{KC_OCTUP, "NEXT"}, {KC_HOME, "SKIP"}};
            cv_text(8, 199, &AF_S, "Guide for your first start", T_MID);
            cv_key_row(8, 232, 217, FIRST, 2u, 3u, T_BG);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
    lcd_sync();
}
static void draw_splash(void) { splash_frame(0, 0); }
static void splash_begin(void)
{
    splash_on = 1;
    splash_guide = (uint8_t)!guide_seen();
    splash_t0 = fm1_ms;
    splash_fr = 0;
}
#define NOTICE_MS 8000u
static uint8_t notice_on, notice_drawn;
static uint32_t notice_t0;
static const char *notice_l1, *notice_l2;
static void notice_show(const char *l1, const char *l2)
{
    notice_on = 1;
    notice_drawn = 0;
    notice_l1 = l1;
    notice_l2 = l2;
}
static void notice_end(void)
{
    notice_on = 0;
    ui.force = 1;
}
static void notice_draw(void)
{
    const aafont_t *f;
    if (notice_drawn) {
        if (fm1_ms - notice_t0 >= NOTICE_MS)
            notice_end();
        return;
    }
    notice_drawn = 1;
    notice_t0 = fm1_ms;
    f = text_w(&AF_L, notice_l1) <= 224 ? &AF_L : &AF_T;
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_line(0, 92, 240, f, notice_l1, T_TEXT, T_BG, 1);
    draw_text_line(0, 132, 240, &AF_M, notice_l2, T_MID, T_BG, 1);
    lcd_sync();
}
static void splash_end(void)
{
    splash_on = 0;
    kb_boot_hold = 0;
    ui.force = 1;
    if (splash_guide) {
        splash_guide = 0;
        guide_open(0);
    }
}
static void splash_draw(void)
{
    uint32_t st;
    if (kb_boot_hold && fm1_ms - splash_t0 >= 100u)
        kb_boot_hold = 0;
    if (fm1_ms - splash_t0 >= (splash_guide ? 60000u : SPLASH_MS)) {
        splash_end();
        return;
    }
    st = (ui_prefs & PREF_ANIM_OFF) ? 0u : (fm1_ms - splash_t0) / SPL_STEP_MS;
    if (st == splash_fr)
        return;
    splash_fr = st;
    splash_frame(st, 0);
}

static void draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    draw_text_box(0, 76, 240, &AF_M, "STARTS IN", T_TEXT, 1);
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    {
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), x = HALF_UP(240 - w);
        cv_begin(240, KC_H + 6, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(3), "update-mode keys centred");
        x = cv_keycap(x, 3, KC_OCTDN, T_KEY, T_KINK, T_BG) + 3;
        cv_key_hint(x, 3, KC_OCTUP, "LET GO TO CANCEL", 1, T_BG);
        cv_blit(0, 147);
        lcd_sync();
    }
    ui.force = 0;
}

#define CI_Y 88
#define CI_H 72
static void draw_countin(void)
{
    static uint32_t shown;
    uint32_t total = cin_total, e = total - cin_left, j, sig = total * 64u + e + 1u;
    char sub[16];
    if (!ui.force && shown == sig)
        return;
    shown = sig;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    if (total > 4u) {
        str_cpy(sub, "BAR 1 OF 2", sizeof sub);
        sub[4] = (char)('1' + e / 4u % 9u);
        sub[9] = (char)('0' + total / 4u % 10u);
    } else
        str_cpy(sub, "1 BAR", sizeof sub);
    draw_text_box(0, 56, 240, &AF_S, sub, T_MID, 1);
    cv_begin(216, CI_H, T_BG);
    for (j = 0; j < 4u; j++) {
        int32_t x = (int32_t)j * 56;
        char d[2] = {(char)('4' - j), 0};
        int now = j == e % 4u, gone = j < e % 4u;
        uint16_t fill = now ? T_THEME : T_BG;
        { CV_HL(x, 0, 48, CI_H); cv_rrect(x, 0, 48, CI_H, 8, fill, T_BG); }
        GFX_HOOK_ALIGN(x, 0, x + 48, CI_H, AL_HV, "count-in beat centred in its cell");
        cv_text_in(x, CAP_IN(L, CI_H), 48, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);
    }
    cv_blit(12, CI_Y);
    draw_text_box(0, CI_Y + CI_H + 14, 240, &AF_S, "RECORDING STARTS AFTER 1", T_MID, 1);
    {
        int32_t x = HALF_UP(240 - kh_ink(KC_PLAY, "STOP"));
        cv_begin(240, KC_H + 6, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "count-in key centred");
        cv_key_hint(x, 3, KC_PLAY, "STOP", 1, T_BG);
        cv_blit(0, 204);
        lcd_sync();
    }
    ui.force = 0;
}

#define DLG_X 16
#define DLG_Y 62
#define DLG_W 208
#define DLG_H 116
static void confirm_text(char *a, char *b)
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_CLEAR_TRK:
        str_cpy(a, "CLEAR TRACK 1?", 24);
        a[12] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_PROJ:
        str_cpy(a, "OVERWRITE ", 24);
        mu_label(a + str_len(a), k % MU_SLOTS);
        str_cpy(a + str_len(a), "?", 2);
        project_name(k % MU_SLOTS, b);
        break;
    case CF_OVR_PSLOT:
        str_cpy(a, "OVERWRITE ", 24);
        ps_label(a + str_len(a), k % PS_SLOTS);
        str_cpy(a + str_len(a), "?", 2);
        {
            char tag[4];
            pat_label(k % PS_SLOTS, tag, b);
        }
        break;
    case CF_HOLD_PSLOT:
    case CF_HOLD_MULTI: {
        char tag[4];
        str_cpy(a, "SAVE OVER ", 24);
        if (ui.confirm == CF_HOLD_PSLOT) {
            pat_label(k % PS_SLOTS, tag, b);
        } else {
            mu_label(tag, k % MU_SLOTS);
            project_name(k % MU_SLOTS, b);
        }
        str_cpy(a + str_len(a), b[0] ? b : tag, 13);
        str_cpy(a + str_len(a), "?", 2);
        str_cpy(b, tag, 24);
        break;
    }
    case CF_INIT_SOUND:
        str_cpy(a, "INITIALIZE SOUND?", 24);
        break;
    case CF_ML_CLEAR:
        str_cpy(a, "CLEAR ALL LEARNED CC?", 24);
        fmt_int(b, (int32_t)ml_count());
        str_cpy(b + str_len(b), " CC", 4);
        break;
    case CF_SAVE_OVER: {
        char n[2][13], l[6], src[13];
        if (k >= 2u) {
            uint32_t i;
            str_cpy(a, "OVERWRITE BOTH PATCHES?", 32);
            b[0] = 0;
            for (i = 0; i < 2u; i++) {
                up_slot_label(l, slot_home(&trk[i]));
                str_cpy(b + str_len(b), i ? " + " : "", 4);
                str_cpy(b + str_len(b), l, 6);
            }
            break;
        }
        sl_name(ui.svs % UP_SLOTS, n[0]);
        up_slot_label(l, ui.svs % UP_SLOTS);
        if (save_nm[0])
            str_cpy(src, save_nm, sizeof src);
        else
            sound_name(&trk[k], src);
        str_cpy(a, "OVERWRITE ", 32);
        str_cpy(a + str_len(a), l, 6);
        str_cpy(a + str_len(a), " ", 2);
        str_cpy(a + str_len(a), n[0], 14);
        str_cpy(a + str_len(a), "?", 2);
        str_cpy(b, "WITH ", 32);
        str_cpy(b + str_len(b), src, 14);
        break;
    }
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR T1 PARAMETER LOCKS?", 32); a[7] = (char)('1' + k % NTRK);
        break;
    case CF_RESTORE_ALL:
        str_cpy(a, "RESTORE ALL PATCHES?", 32);
        str_cpy(b, "Saved sounds are lost", 32);
        break;
    case CF_LOAD_PAT: {
        char tag[4];
        str_cpy(a, "REPLACE T1 SEQUENCE?", 24);
        a[9] = (char)('1' + k % NTRK);
        pat_label(pat_pick(), tag, b);
        {
            char nm[13];
            str_cpy(nm, b, sizeof nm);
            str_cpy(b, tag, 24);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), nm, 24 - str_len(b));
        }
        break;
    }
    default:
        str_cpy(a, "CLEAR T1 SEQUENCE?", 24);
        a[7] = (char)('1' + k % NTRK);
        break;
    }
}
static const char *const ERASE_LINES[5] = {"SETTINGS, favourites,", "autosave, saved patches,", "multis, patterns.",
                                           "Default sounds come back.", "This cannot be undone."};
#define ERASE_X 8
#define ERASE_W 224
#define ERASE_H 188
#define ERASE_BY 150
#define ERASE_STRIP 100
static void draw_confirm_erase(void)
{
    const char *const *L = ERASE_LINES;
    const int32_t H = ERASE_H, BY = ERASE_BY, W = ERASE_W;
    uint32_t i, strip;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    for (strip = 0; strip < 2u; strip++) {
        const int32_t y0 = strip ? ERASE_STRIP : 0;
        cv_begin((uint32_t)W, strip ? (uint32_t)(H - ERASE_STRIP) : (uint32_t)ERASE_STRIP, T_BG);
        cv_oy = -y0;
        GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog icon centred");
        GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog question centred");
        cv_text_in(0, 20, W, &AF_M, "ERASE ALL MY DATA?", T_TEXT, T_BG);
        for (i = 0; i < 5u; i++) {
            GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog detail centred");
            cv_text_in(0, 46 + (int32_t)i * 17, W, &AF_S, L[i], i == 4u ? T_ACCENT : T_MID, T_BG);
        }
        GFX_HOOK_ALIGN(16, BY, 106, BY + 26, AL_HV | AL_N(2), "dialog button NO");
        cv_key_hint(16 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), BY + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_BG);
        { CV_HL(118, BY, 90, 26); cv_rrect(118, BY, 90, 26, 6, T_THEME, T_BG);      }
        {
            int32_t x = 118 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
            GFX_HOOK_ALIGN(118, BY, 208, BY + 26, AL_HV | AL_N(2), "dialog button YES");
            x = cv_keycap(x, BY + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
            cv_text_on(x + KH_GAP, BY + HALF_UP(26 - KC_H) - 3, &AF_S, "YES", T_INK, T_THEME);
        }
        cv_oy = 0;
        cv_blit(ERASE_X, (uint32_t)(H_HEAD + 6 + y0));
    }
}
static void draw_confirm(void)
{
    char a[32], b[32];
    const aafont_t *tf = &AF_M;
    int hint = ui.confirm == CF_SAVE_OVER && ui.confirm_trk < 2u;
    int32_t dh = hint ? 22 : 0, by = 80 + dh;
    b[0] = 0;
    if (ui.confirm == CF_ERASE_ALL) {
        draw_confirm_erase();
        return;
    }
    confirm_text(a, b);
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    CV_BANDS(DLG_W, DLG_H + dh, T_BG) {
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog icon centred");
        if (text_w(tf, a) > DLG_W - 16)
            tf = &AF_S;
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog question centred");
        cv_text_in(0, 34, DLG_W, tf, a, T_TEXT, T_BG);
        if (b[0]) {
            char f[32];
            text_fit(f, sizeof f, b, &AF_M, DLG_W - 16);
            GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog detail centred");
            cv_text_flags(ink_in(&AF_M, f, DLG_W), 55, &AF_M, f, T_MID, T_BG, 8u | (f[str_len(f) - 1u] == ELLIPSIS));
        }
        if (hint) {
            GFX_HOOK_ALIGN(0, 78, DLG_W, 78 + KC_H, AL_H | AL_N(4), "dialog hint centred");
            int32_t w1 = kh_ink(KC_K1, "OTHER SLOT"), w2 = kh_ink(KC_K2, "RENAME"), x0 = HALF_UP(DLG_W - (w1 + 14 + w2));
            cv_key_hint(x0, 78, KC_K1, "OTHER SLOT", 1, T_BG);
            cv_key_hint(x0 + w1 + 14, 78, KC_K2, "RENAME", 1, T_BG);
        }
        GFX_HOOK_ALIGN(10, by, 100, by + 26, AL_HV | AL_N(2), "dialog button NO");
        cv_key_hint(10 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), by + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_BG);
        { CV_HL(108, by, 90, 26); cv_rrect(108, by, 90, 26, 6, T_THEME, T_BG);      }
        {
            int32_t x = 108 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
            GFX_HOOK_ALIGN(108, by, 198, by + 26, AL_HV | AL_N(2), "dialog button YES");
            x = cv_keycap(x, by + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
            cv_text_on(x + KH_GAP, by + HALF_UP(26 - KC_H) - 3, &AF_S, "YES", T_INK, T_THEME);
        }
        cv_blit(DLG_X, DLG_Y + (uint32_t)cv_by);
    }
}

static void ui_draw_page(uint32_t counting);
static void draw_foot(void);
static void draw_oct_page(void)
{
    static int32_t shown = 99;
    int32_t o = song.octave, i;
    if (ui.force || o != shown) {
        char b[4];
        shown = o;
        b[0] = o > 0 ? '+' : o < 0 ? '-' : '0';
        b[1] = o ? (char)('0' + (o < 0 ? -o : o)) : 0;
        b[2] = 0;
        CV_BANDS(240, 124, T_BG) {
            cv_text_in(0, 16, 240, &AF_B, b, T_TEXT, T_BG);
            cv_blit(0, H_HEAD + (uint32_t)cv_by);
        }
        cv_begin(240, (uint32_t)(Y_FOOT - H_HEAD - 124), T_BG);
        for (i = -4; i <= 4; i++) {
            int32_t cx = 120 + i * 18, cy = 28;
            if (i == o)
                cv_rrect(cx - 5, cy - 5, 10, 10, 5, T_TEXT, T_BG);
            else
                cv_rrect(cx - 4, cy - 4, 8, 8, 4, T_DIM, T_BG);
        }
        cv_blit(0, H_HEAD + 124);
    }
    draw_head();
    draw_foot();
    ui.force = 0;
}
#if SMK_SCREEN
#define PERF_GRID SMK_PFGRID
#else
#define PERF_GRID 16u
#endif
static void ui_draw(void)
{
    static uint8_t counting;
    {
        uint8_t keep = (uint8_t)(ux.part == (song.sel & 1u) && ux.layer == (uint8_t)(duell_mode_req == DM_LAYER) && ux.glob == (uint8_t)(screen_global() != 0));
        uint16_t bg0 = ux.bg;
#if SMK_SCREEN
        if (!smk_fd_busy() &&
            theme_follow(song.sel, morph_fader_of(0), morph_fader_of(1), duell_mode_req == DM_LAYER, screen_global())) {
#else
        if (theme_follow(song.sel, morph_fader_of(0), morph_fader_of(1), duell_mode_req == DM_LAYER, screen_global())) {
#endif
            if (keep && bg0 == ux.bg)
                ui_refresh();
            else
                ui.force = 1;
        }
    }
    ui.frame++;
    {
        static uint8_t oct_was;
        uint8_t on = (uint8_t)oct_show_on();
        if (on != oct_was) {
            oct_was = on;
            ui.force = 1;
        }
    }
    if (counting != (uint8_t)seq_counting()) {
        counting = (uint8_t)seq_counting();
        ui.force = 1;
    }
    if (!scr_frame())
        return;
    if (splash_on) {
        splash_draw();
        if (splash_on)
            return;
    }
    if (notice_on) {
        notice_draw();
        if (notice_on)
            return;
    }
#if SMK_SCREEN
    smk_view_page(counting);
#else
    ui_draw_page(counting);
#endif
    scr_shown();
}
static void ui_draw_page(uint32_t counting)
{
#if SMK_SCREEN
    {
        static uint8_t ovl_was;
        uint8_t ovl = (uint8_t)(ui.menu || ui.layer || ui.guide || ui.uboot || ui.confirm || name_on() || counting || oct_show_on());
        smk_fill_once = 0;
        if (ovl_was && !ovl) {
            ui.force = 1;
            smk_fill_once = 1;
        }
        ovl_was = ovl;
    }
#endif
    {
        uint8_t pp = (uint8_t)(ui.perf && cur_page()->scope == SC_PERF && !(ui.layer || ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || counting || oct_show_on() || glo_pg()));
        if (pp != perf_pg) {
            perf_pg = pp;
            ui.force = 1;
        }
    }
    {
        uint8_t quiet = !(ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || counting || oct_show_on());
        uint8_t want = ui.menu == 4u && !ui.guide ? 6u
                     : perf_pg ? PERF_GRID
                     : (ui.layer == LAYER_GLO || (!ui.layer && glo_pg())) && quiet ? 7u
                     : off_layer(ui.layer) && quiet ? 13u
                     : ui.layer == LAYER_SEQ && quiet ? 16u
                     : (ui.layer == LAYER_REC || ui.layer == LAYER_MACRO) && quiet ? 14u
                     : (ui.layer == LAYER_EDIT || ui.layer == LAYER_LFO || ui.layer == LAYER_ENV || ui.layer == LAYER_ARP) && quiet ? 1u : 0u;
        if (want == 16u && (area_cols != 3u || area_two)) {
            area_cols = 3u;
            area_two = 0;
            ui.force = 1;
        }
        if (want == 14u && (ui.layer == LAYER_REC || ui.layer == LAYER_MACRO) && cell_n != 4u) {
            uint32_t c;
            cell_n = 4u;
            for (c = 0; c < 4u; c++)
                cell_at[c] = (uint8_t)c;
            ui.force = 1;
        }
        if (grid_on && grid_on != want && (ui.layer || ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || counting || ui.perf || oct_show_on() || glo_pg())) {
            grid_on = 0;
            ui.force = 1;
        }
        if (want && grid_on != want) {
            grid_on = want;
            ui.force = 1;
        }
    }
    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (ui.guide) {
        guide_draw();
        return;
    }
    if (oct_show_on()) {
        draw_oct_page();
        return;
    }
    if (ui.menu && ui.confirm != CF_ERASE_ALL && ui.confirm != CF_ML_CLEAR) {
        draw_menu();
        ui.force = 0;
        return;
    }
    if (counting && !ui.confirm && !name_on()) {
        draw_countin();
        draw_head();
        return;
    }
    if (ui.confirm) {
        if (ui.force) {
            draw_confirm();
            ui.force = 0;
        }
        draw_head();
        return;
    }
    if (name_on()) {
        name_draw();
        return;
    }
    if (ui.layer || glo_pg()) {
        if (ui.force)
            draw_frame();
        draw_head();
        draw_layer();
        draw_foot();
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        if (ui.hot_t)
            ui.hot_t--;
        if (ui.bpm_t)
            ui.bpm_t--;
        ui.force = 0;
        return;
    }
    if (!page_visible(ui.page)) {
        ui.page = (uint8_t)(PAGES[ui.page].fam == FAM_EDIT && !page_twin_sub(ui.page) ? page_first(FAM_EDIT) : page_next(-1));
        if (!ui.perf)
            page_entered();
    }
    cursor_fix();
    {
        const page_t *gp = cur_page();
        uint8_t g = 0;
        if (!ui.perf && !page_over) {
            uint32_t gk = gp->graph;
            if ((gp->scope == SC_TRACK || gp->scope == SC_ENGINE || gp->scope == SC_STEP) && gk != GR_MOD && gk != GR_ENGINE && gk != GR_USER &&
                gk != GR_TRK && gk != GR_SLCR)
                g = 1;
            if (gp->scope == SC_SCALE)
                g = 1;
            if (gp->scope == SC_FXSUM)
                g = 9;
            if (PG_SAVE(gp) || gp->fam == FAM_ARP || gk == GR_ROLL || gk == GR_EVENTS || gk == GR_BROWSE || gk == GR_PATS || gk == GR_SLOTS || gk == GR_TOOLS)
                g = 0;
            if (gk == GR_TOOLS)
                g = 17;
            if (gp->scope == SC_GLOBAL && gp->fam == FAM_GLO && gk != GR_GLO)
                g = 1;
        }
        if (!ui.perf && !page_over && gp->scope == SC_MORPH && gp->graph == GR_MORPH)
            g = 1;
        if (!ui.perf && !page_over && gp->scope == SC_MORPH && gp->graph == GR_MORPHSET)
            g = 1;
        if (!ui.perf && !page_over && gp->graph == GR_ROLL)
            g = 10;
        if (!ui.perf && !page_over && gp->graph == GR_SEQHELP)
            g = 11;
        if (!ui.perf && !page_over && gp->scope == SC_MODE)
            g = 3;
        if (!ui.perf && !page_over && gp->scope == SC_TRACK && gp->graph == GR_MOD)
            g = 4;
        if (!ui.perf && !page_over && gp->graph == GR_ENGINE)
            g = eng_cells(gp) ? 15 : 5;
        if (!ui.perf && !page_over && area_page(gp))
            g = 16;
        if (perf_pg)
            g = 16;
        if (!ui.perf && !page_over && gp->scope == SC_MIDI && gp->graph == GR_MLEARN)
            g = 6;
        if (!ui.perf && !page_over && cells_page(gp))
            g = 14;
        if (!ui.perf && !page_over && gp->scope == SC_MACRO)
            g = 1;
        if (!ui.perf && !page_over && off_module(gp))
            g = 13;
#if SMK_SCREEN
        if (smk_twin_page(gp))
            g = SMK_GRID;
        if (!ui.perf && !page_over && gp->g8)
            g = SMK_G1GRID;
        if (perf_pg)
            g = SMK_PFGRID;
        if (smk_stack_page(gp))
            g = SMK_STGRID;
#endif
        {
            static uint8_t list_was;
            int sw = (g == 15 && grid_on == 5) || (g == 5 && grid_on == 15);
            int moved = (g == 14 || g == 15) && cells_plan(gp);
            if ((g == 16 || g == 5) && area_plan(gp, g))
                moved = 1;
            int lst = g == 15 && ui.hot_t && ui.hot_col == 0u;
            if (g != grid_on) {
                grid_on = g;
                if (sw) {
                    eng_gaps();
                    ui_refresh();
                } else
                    ui.force = 1;
            } else if (moved)
                ui.force = 1;
            if (g == 15 && !lst && list_was)
                ui_refresh();
            list_was = (uint8_t)lst;
        }
    }
    if (ui.force)
        draw_frame();
    felucca_dbg.stage = 3;
    draw_head();
    felucca_dbg.stage = 4;
    draw_columns();
    felucca_dbg.stage = 5;
    draw_graph();
#if FM1_BIG_SCREEN
    fm1bs_quiet = 0;
#endif
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    felucca_dbg.stage = 6;
    draw_foot();
    ui.force = 0;
}

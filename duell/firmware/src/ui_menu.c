/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

#define CPU_WIN_MS 1000u
#define CPU_HOLD_MS 4000u
#define CPU_RECENT_MS 5000u
#define CPU_WARN 80u
#define CPU_HOT 95u
static struct {
    uint16_t avg, peak, hold;
    uint32_t miss, miss_t, t, hold_t, n0, sum0;
    uint32_t base;
    uint8_t seen;
} cpum;
static void cpu_meter_open(void)
{
    cpum.n0 = cpu_n;
    cpum.sum0 = cpu_sum;
    cpu_pk = 0;
    cpum.t = fm1_ms;
    cpum.avg = cpum.peak = cpum.hold = (uint16_t)(song.cpu_q8 * 100u / 256u);
    cpum.hold_t = fm1_ms;
    cpum.miss = cpu_miss;
    cpum.seen = 0;
}
static void cpu_meter_poll(void)
{
    uint32_t n, sum, pk;
    if (fm1_ms - cpum.t < CPU_WIN_MS)
        return;
    do {
        n = cpu_n;
        sum = cpu_sum;
    } while (n != cpu_n);
    pk = cpu_pk;
    cpu_pk = 0;
    cpum.t = fm1_ms;
    if (n != cpum.n0)
        cpum.avg = (uint16_t)clamp((int32_t)((uint64_t)(sum - cpum.sum0) * 100u / ((uint64_t)(n - cpum.n0) * CPU_BUDGET_US)), 0, 999);
    cpum.n0 = n;
    cpum.sum0 = sum;
    cpum.peak = (uint16_t)clamp((int32_t)((uint64_t)pk * 100u / CPU_BUDGET_US), 0, 999);
    if (cpum.peak >= cpum.hold || fm1_ms - cpum.hold_t >= CPU_HOLD_MS) {
        cpum.hold = cpum.peak;
        cpum.hold_t = fm1_ms;
    }
    if (cpu_miss != cpum.miss) {
        cpum.miss = cpu_miss;
        cpum.miss_t = fm1_ms;
        cpum.seen = 1;
    }
}
static uint32_t cpu_recent(void) { return cpum.seen && fm1_ms - cpum.miss_t < CPU_RECENT_MS; }
static uint32_t cpu_level(void)
{
    return cpu_recent() || cpum.avg >= CPU_HOT ? 2u : cpum.avg >= CPU_WARN ? 1u : 0u;
}
static const char *cpu_word(void)
{
    return cpu_recent() ? "BLOCKS MISSED JUST NOW" : cpum.avg >= CPU_HOT ? "AT THE LIMIT" : cpum.avg >= CPU_WARN ? "NEAR THE LIMIT" : "OK";
}
static uint16_t cpu_col(uint32_t lvl, uint16_t bg)
{
    if (lvl == 0u)
        return UI_PALETTES[ux.pal % NPALETTES].hc ? T_TEXT : vt(T_THEME, bg);
    if (ux.mono || ux.bw)
        return T_TEXT;
    return lvl == 2u ? T_REC : ux.light ? 0xB2C0u : 0xFD20u;
}
static uint32_t cpu_sig(void)
{
    return cpum.avg * 7u + cpum.hold * 31u + cpum.miss * 211u + cpum.base * 4099u + cpu_level() * 1009u + 1u;
}
static void cpu_pct(char *d, uint32_t v)
{
    fmt_int(d, (int32_t)v);
    str_cpy(d + str_len(d), "%", 2);
}

static const uint32_t ABOUT_QR[29] = {
    0x1FCD247Fu, 0x1059C541u, 0x1745765Du, 0x1758E85Du, 0x174E575Du, 0x104C3A41u,
    0x1FD5557Fu, 0x000B7000u, 0x091BCA55u, 0x1270DC8Au, 0x1DB4375Au, 0x083E9FA1u,
    0x1A63124Eu, 0x12513981u, 0x1AE2524Du, 0x0A2E78A0u, 0x1A7F4FC3u, 0x167154B0u,
    0x19A228D5u, 0x0A561C2Au, 0x01F10B4Du, 0x1D1B3F00u, 0x1B5A467Fu, 0x1B13F641u,
    0x11F24D5Du, 0x1D1B625Du, 0x1389315Du, 0x08DFD641u, 0x1813977Fu,
};

static void draw_about_qr(int32_t x, int32_t y)
{
    uint32_t row, col;
    cv_rect(x, y, 74, 74, UI_QR_LIGHT);
    for (row = 0; row < 29u; row++)
        for (col = 0; col < 29u; col++)
            if ((ABOUT_QR[row] >> col) & 1u)
                cv_rect(x + 8 + (int32_t)col * 2, y + 8 + (int32_t)row * 2, 2, 2, UI_QR_DARK);
}

static uint32_t about_t0;
static uint32_t about_step(void)
{
    return ui.menu == 2 && !ui.menu_scroll && !(ui_prefs & PREF_ANIM_OFF) ? (fm1_ms - about_t0) / SPL_STEP_MS : 0u;
}
#define MENU_DOC_H 178
enum { MC_TEXT, MC_TITLE, MC_URL };
typedef struct __attribute__((packed)) { const char *text; uint8_t kind; } menu_credit_t;
static const menu_credit_t MENU_CREDITS[] = {
    {"H\xFCgelton Instruments", MC_TITLE},
    {"Leo Kuroshita", MC_TEXT},
    {"CrispyZebra (PHASE waveforms): GPL-3.0", MC_TEXT},
    {"Fukiai icon font: MIT", MC_TEXT},
    {"https://github.com/hugelton", MC_URL},
    {"", MC_TEXT},
    {"KLATTSCH", MC_TITLE},
    {"Tony Gies / MIT", MC_TEXT},
    {"https://github.com/tgies/klattsch", MC_URL},
    {"", MC_TEXT},
    {"DAISYSP", MC_TITLE},
    {"Electrosmith, Emilie Gillet", MC_TEXT},
    {"MIT", MC_TEXT},
    {"https://github.com/electro-smith/DaisySP", MC_URL},
    {"", MC_TEXT},
    {"DEXED + MSFA", MC_TITLE},
    {"Pascal Gauthier, Google Inc.", MC_TEXT},
    {"msfa: Apache-2.0, Dexed: GPL-3.0", MC_TEXT},
    {"https://github.com/asb2m10/dexed", MC_URL},
    {"", MC_TEXT},
    {"RINGS", MC_TITLE},
    {"Emilie Gillet / MIT", MC_TEXT},
    {"https://github.com/pichenettes/eurorack", MC_URL},
    {"", MC_TEXT},
    {"CHOMPI CLUB", MC_TITLE},
    {"The PLATE reverb and the delay modes RAND and OCT+ are based on the CHOMPI firmware (MIT)", MC_TEXT},
    {"https://github.com/CHOMPI-Club/CHOMPI", MC_URL},
    {"", MC_TEXT},
    {"INTER TIGHT", MC_TITLE},
    {"The Inter Project Authors", MC_TEXT},
    {"SIL Open Font License 1.1", MC_TEXT},
    {"https://github.com/rsms/inter-tight", MC_URL},
    {"", MC_TEXT},
    {"VOICE", MC_TITLE},
    {"Dennis H. Klatt (1980)", MC_TEXT},
    {"https://doi.org/10.1121/1.383940", MC_URL},
    {"Hillenbrand, Getty, Clark and Wheeler (1995)", MC_TEXT},
    {"https://doi.org/10.1121/1.411872", MC_URL},
    {"", MC_TEXT},
    {"WAVE USER TABLES", MC_TITLE},
    {"Cooley and Tukey (1965): the FFT", MC_TEXT},
    {"https://doi.org/10.1090/S0025-5718-1965-0178586-1", MC_URL},
    {"Xfer Serum: wavetable WAV files", MC_TEXT},
    {"of 2048 sample frames (Vital, Surge)", MC_TEXT},
    {"", MC_TEXT},
    {"FM VOICE", MC_TITLE},
    {"One FM voice: aquanodemusic (Aquanode Soundscapes), CC0 1.0 Universal", MC_TEXT},
    {"https://github.com/aquanodemusic/aquanode-soundscapes", MC_URL},
    {"", MC_TEXT},
    {"FM-1 SCREEN READER", MC_TITLE},
    {"Charles Vestal / MPL-2.0", MC_TEXT},
    {"https://github.com/charlesvestal/fm1-reader", MC_URL},
#if FM1_BIG_SCREEN
    {"", MC_TEXT},
    {"FM-1 BIG SCREEN", MC_TITLE},
    {"Patrick F. Kellogg / MIT", MC_TEXT},
    {"https://github.com/pfkellogg/fm1-big-screen-builds", MC_URL},
#endif
#if DUELL_PANEL_OUT
    {"", MC_TEXT},
    {"PANEL OUT", MC_TITLE},
    {"PolarPatch / MIT", MC_TEXT},
#endif
    {"", MC_TEXT},
    {"SKIFF", MC_TITLE},
    {"illuminus5 / GPL-3.0", MC_TEXT},
    {"https://github.com/illuminus5/skiff", MC_URL},
#if DUELL_VELO
    {"", MC_TEXT},
    {"VELO", MC_TITLE},
    {"Charles Vestal: key velocity and aftertouch from the keys (method)", MC_TEXT},
    {"GPL-3.0-only", MC_TEXT},
    {"https://github.com/charlesvestal/fm1-velocity", MC_URL},
#endif
};

static int32_t menu_text(const char *s, int32_t y, uint16_t col, int draw)
{
    while (*s) {
        char line[64];
        uint32_t n = 0, space = 0, take, prev = 0;
        int32_t pen = 0;
        while (s[n] && n < sizeof line - 1u) {
            uint32_t c = (uint8_t)s[n];
            line[n] = s[n];
            line[n + 1u] = 0;
            pen += (prev ? kern(&AF_S, prev, c) : 0) + aag(&AF_S, glyph(&AF_S, c)).adv;
            prev = c;
            if ((pen + 8) >> 4 > 216)
                break;
            if (s[n] == ' ')
                space = n;
            n++;
        }
        take = s[n] && space ? space : n;
        if (!take) take = 1;
        line[take] = 0;
        if (draw && y + AF_S.h > 0 && y < MENU_DOC_H)
            cv_text(6, y, &AF_S, line, col);
        y += 18;
        s += take;
        while (*s == ' ') s++;
    }
    return y;
}

static uint32_t info_usb(void)
{
    return !usb.up ? 0u : usb.config ? 4u : usb.setups ? 3u : usb.sof_seen ? 2u : 1u;
}
static int32_t about_sec[2];                           /* ABOUT's CREDITS and LICENSES headings, from the document's top (menu_document) */
#define ABOUT_AIR 18
#define ABOUT_GAP 24
#define ABOUT_SH 50
static void about_word_draw(int32_t x, int32_t y)
{
    uint32_t i, p = 0;
    for (i = 0; i < (uint32_t)sizeof SPL_WORD; i++) {
        uint32_t v = SPL_WORD[i] >> 4, n = (SPL_WORD[i] & 15u) + 1u, e = p + n;
        for (; v && p < e; p++) {
            int32_t px = x + (int32_t)(p % SPL_WORD_W), py = y + CV_OY + (int32_t)(p / SPL_WORD_W);
            if (px < 0 || py < 0 || px >= (int32_t)cv_w || py >= (int32_t)cv_h)
                continue;
            cv_px[(uint32_t)py * cv_w + (uint32_t)px] = swap16(ux_mix(swap16(cv_px[(uint32_t)py * cv_w + (uint32_t)px]), T_TEXT, (int32_t)(v * 100u / 15u)));
        }
        p = e;
    }
}
static const char *about_cores(const char **l2)
{
    *l2 = 0;
#if DUELL_TWOCORE
    if (tc.up && !tc.failed && !tcr.paused)
        return "CORES: 2 RUNNING";
    *l2 = "(SECOND CORE OFF)";
#endif
    return "CORES: 1 RUNNING";
}
static int32_t about_cores_lines(void) { const char *l2; (void)about_cores(&l2); return l2 ? 2 : 1; }
static int32_t menu_document(int32_t y, int draw)
{
    uint32_t i;
    int32_t y0 = y;
    y += ABOUT_SH;
    if (draw) {
        char b[16];
        uint16_t col = vt(T_THEME, T_BG);
        const char *ver = FELUCCA_VERSION;
        if (ver[0] == 'D' && ver[1] == 'U' && ver[2] == 'E' && ver[3] == 'L' && ver[4] == 'L' && ver[5] == ' ')
            ver += 6;
        {
            static char vb[16];
            uint32_t vi = 0;
            while (ver[vi] && vi < 15u && (DUELL_TEST_MODE || ver[vi] != '-'))
                vb[vi] = ver[vi], vi++;
            vb[vi] = 0;
            ver = vb;
        }
        about_word_draw(6, y0 + ABOUT_AIR);
        cv_text(6, y0 + ABOUT_AIR + 28 + ABOUT_GAP, &AF_M, "MultiMorphing Bitimbral Synthesizer", T_TEXT);
        cv_text(6, y0 + ABOUT_AIR + 28 + ABOUT_GAP + 20, &AF_M, "by OSCILL/R", T_TEXT);
        cv_text_grad(6, y0 + ABOUT_AIR + 28 + ABOUT_GAP + 44, &AF_M, ver, 6);
        cv_text_r(222, y0 + ABOUT_AIR + 28 + ABOUT_GAP + 47, &AF_S, __DATE__, T_MID, T_BG);
        cv_text(6, y + 96, &AF_S, "CPU", T_MID);
        cpu_pct(b, cpum.avg);
        cv_text(34, y + 96, &AF_S, b, col);
        cv_text(84, y + 96, &AF_S, "PEAK", T_MID);
        cpu_pct(b, cpum.hold);
        cv_text(118, y + 96, &AF_S, b, col);
        if (cpum.miss) {
            fmt_int(b, (int32_t)(cpum.miss > 9999u ? 9999u : cpum.miss));
            str_cpy(b + str_len(b), " MISSED", 8);
            cv_text_r(222, y + 96, &AF_S, b, col, T_BG);
        }
        cv_text(6, y + 112, &AF_S, "USB", T_MID);
        cv_text(34, y + 112, &AF_S, (const char *const[5]){"OFF", "WAIT", "BUS", "ENUM", "MIDI"}[info_usb()], vt(T_THEME, T_BG));
        if (ovl_lite)
            cv_text_r(222, y + 112, &AF_S, "LIGHT FX", col, T_BG);
        {
            const char *l2, *l1 = about_cores(&l2);
            cv_text(6, y + 128, &AF_S, l1, T_TEXT);
            if (l2)
                cv_text(6, y + 146, &AF_S, l2, T_TEXT);
        }
        y += 18 * about_cores_lines();
#if DUELL_RAMPLACE
        {
            cv_text(6, y + 136, &AF_S, "RAM CODE", T_MID);
            if (!rp_state) {
                fmt_int(b, (int32_t)((ramplace_bytes() + 512u) / 1024u));
                str_cpy(b + str_len(b), " KB", 4);
                cv_text(78, y + 136, &AF_S, "OK", vt(T_THEME, T_BG));
                cv_text(104, y + 136, &AF_S, b, T_TEXT);
            } else
                cv_text(78, y + 136, &AF_S, rp_state == 1u ? "FAIL X" : rp_state == 2u ? "FAIL Z" : "FAIL X Z", T_ACCENT);
            if (rp_boot_copies) {
                str_cpy(b, "BOOT COPY ", 11);
                fmt_int(b + str_len(b), rp_boot_copies);
                cv_text_r(232, y + 136, &AF_S, b, T_ACCENT, T_BG);
            }
            y += 18;
        }
#endif
        cv_text(6, y + 142, &AF_S, "based on Felucca (GPL-3.0)", T_TEXT);
        cv_text(6, y + 160, &AF_S, "(C) 2026 Leo Kuroshita", T_TEXT);
        cv_text(6, y + 178, &AF_S, "H\xFCgelton Instruments", T_TEXT);
        cv_text(6, y + 202, &AF_S, "hugelton.github.io", T_MID);
        cv_text(6, y + 220, &AF_S, "/Felucca", T_MID);
        cv_text(6, y + 244, &AF_S, "hugelton.com", T_MID);
        draw_about_qr(158, y + 186);
    }
    if (!draw)
        y += 18 * about_cores_lines();
#if DUELL_RAMPLACE
    if (!draw)
        y += 18;
#endif
    about_sec[0] = y + 280 - y0;
    y = menu_text("CREDITS", y + 280, T_THEME, draw) + 8;
    for (i = 0; i < NELEM(MENU_CREDITS); i++) {
        const menu_credit_t *c = &MENU_CREDITS[i];
        const char *text = c->text;
        if (c->kind == MC_URL && str_len(text) >= 8u && !memcmp(text, "https://", 8))
            text += 8;
        if (!text[0]) y += 8;
        else y = menu_text(text, y, c->kind == MC_TITLE ? T_THEME : c->kind == MC_URL ? T_MID : T_TEXT, draw);
    }
    about_sec[1] = y + 12 - y0;
    y = menu_text("LICENSES + SOURCE", y + 12, T_THEME, draw);
    y = menu_text("Fonts and icons: their licences travel with the source and the release files.", y, T_TEXT, draw);
    y = menu_text("NO WARRANTY", y, T_TEXT, draw);
    y = menu_text("Full notices in source:", y + 8, T_TEXT, draw);
    y = menu_text("github.com/hugelton/Felucca", y, T_MID, draw);
    return y + 4;
}
static int32_t menu_scroll_max(void)
{
    int32_t h = menu_document(0, 0);
    return h > MENU_DOC_H ? h - MENU_DOC_H : 0;
}
/* * CREDITS, LICENSES + SOURCE (each at most the end of the scroll); stops at the first and the last, no wrap */
static int32_t about_section(int32_t cur, int32_t s)
{
    int32_t max = menu_scroll_max(), t[4], k, n = 4;
    t[0] = 0, t[1] = 1, t[2] = about_sec[0] < max ? about_sec[0] : max, t[3] = about_sec[1] < max ? about_sec[1] : max;
    if (s > 0) {
        for (k = 0; k < n; k++)
            if (t[k] > cur)
                return t[k];
        return cur;
    }
    for (k = n - 1; k >= 0; k--)
        if (t[k] < cur)
            return t[k];
    return cur;
}

#define MENU_WORD "SETTINGS"
static uint32_t menu_tab(void) { return MI_TAB[ui.menu_sel % MI_COUNT]; }
static uint32_t menu_page(void);
static void menu_head(void)
{
    const char *w[3] = {MENU_WORD, 0, 0};
    cv_begin(240, H_HEAD, T_BG);
    if (ui.guide && ui.guide_menu) {
        w[1] = MTAB_NAME[MTAB_SYSTEM];
        w[2] = "GUIDE";
    } else if (ui.menu == 1 && menu_tab() < MTAB_COUNT) {
        w[1] = menu_tab() == MTAB_SCHAIN ? MTAB_NAME[MTAB_MIDI] : MTAB_NAME[menu_tab()];
        w[2] = menu_tab() == MTAB_SCHAIN ? MTAB_NAME[MTAB_SCHAIN] : 0;
    } else if (ui.menu == 2) {
        w[1] = MTAB_NAME[MTAB_SYSTEM];
        w[2] = "ABOUT";
    } else if (ui.menu == 4) {
        w[1] = MTAB_NAME[MTAB_MIDI];
        w[2] = "MIDI LEARN";
    }
    if (ui.msg_t && ui.msg[0]) {
        head_title_draw(ui.msg, 1);
    } else if (w[1]) {
        uint32_t i, n = w[2] ? 3u : 2u;
        int32_t tw = 0, x, y = UT_TITLE_BASE - AF_T_CAP_Y - AF_T_CAP_H + 1 - Y_HEAD;
        for (i = 0; i < n; i++)
            tw += text_w(&AF_T, w[i]) + (i ? 22 : 0);
        x = HALF_UP(240 - tw);
        GFX_HOOK_ALIGN(0, 0, 0, H_HEAD, AL_V, "header text on its middle");
        for (i = 0; i < n; i++) {
            if (i) {
                cv_icon_in(x + 6, y + AF_T_CAP_Y, 0, AF_T_CAP_H, 12, ICON_X_RIGHT, T_TEXT, T_BG);
                x += 22;
            }
            x = cv_text_on(x, y, &AF_T, w[i], T_TEXT, T_BG);
        }
        if (ui.menu == 1 && !ui.guide && mtab_pages(menu_tab()) > 1u) {
            char pc[8] = "1/2";
            pc[0] = (char)('0' + menu_page() + 1u);
            pc[2] = (char)('0' + mtab_pages(menu_tab()));
            cv_text_r(232, y + AF_T_CAP_Y + AF_T_CAP_H - AF_S_CAP_Y - AF_S_CAP_H, &AF_S, pc, T_MID, T_BG);
        }
    } else
        head_title_draw(MENU_WORD, 1);
    cv_blit(0, Y_HEAD);
}

#define MP_Y 29
#define MP_PAD 3
#define MR_X 8
#define MR_W 224
#define MR_LX 16
#define MR_VR 224
#define MK_Y 224
#define MU_H 21
#define MU_P 22
static int32_t mu_y(uint32_t u) { return MP_Y + MP_PAD + (int32_t)u * MU_P; }
static uint32_t menu_page(void) { return menu_place(ui.menu_sel % MI_COUNT, 0); }
static uint32_t menu_sec(void) { return menu_tab() == MTAB_SCHAIN ? MTAB_MIDI : menu_tab(); }
#define M_SEL ux_mix(T_BG, T_PTHEME(0), 27)
static void menu_hl(int32_t y, int32_t h)
{
    CV_HL(MR_X, y, MR_W, h);
    cv_rrect(MR_X, y, MR_W, h, 6, M_SEL, T_BG);
    cv_rect(MR_X, y, 8, h, M_SEL);
    cv_rect(MR_X, y, 2, h, T_PTHEME(0));
}
static void menu_switch(int32_t xr, int32_t y, int32_t h, int on, int sel)
{
    int32_t x = xr - 26, ty = y + HALF_UP(h - 14);
    uint16_t under = sel ? M_SEL : T_BG;
    uint16_t track = on ? T_THEME : T_DIM;
    uint16_t knob = on ? T_INK : T_TEXT;
    cv_rrect(x, ty, 26, 14, -7, track, under);
    cv_rrect(on ? x + 14 : x + 2, ty + 2, 10, 10, -5, knob, track);
}
static const char *menu_help(uint32_t row)
{
    uint32_t v = menu_get(row);
    if (row == MI_MODERECALL)
        return v ? "Load a multi: its mode is set" : "Load a multi: your mode stays";
    if (row == MI_RESTORE)
        return v ? "Power-on: a fresh start" : "Power-on: your last music";
    return "";
}
static void menu_row(uint32_t row)
{
    uint32_t u;
    int32_t y, h, vy;
    int sel = row == ui.menu_sel;
    uint16_t bg = sel ? M_SEL : T_BG, fg = T_TEXT, val = T_TEXT;
    const char *v = menu_valued(row) ? menu_vname(row, menu_get(row)) : "", *l = menu_label(row);
    char l1[24];
    uint32_t n = 0;
    menu_place(row, &u);
    y = mu_y(u);
    h = (int32_t)menu_units(row) * MU_P - 1;
    vy = y + CAP_IN(M, h);
    if (sel)
        menu_hl(y, h);
    while (l[n] && l[n] != '\n' && n + 1u < sizeof l1) {
        l1[n] = l[n];
        n++;
    }
    l1[n] = 0;
#if SMK_SCREEN
    if (smk_pk_long(row)) {
        int32_t t = y + HALF_UP(MU_P - 1 - AF_M_CAP_H);
        cv_text_on(MR_LX, t - AF_M_CAP_Y, &AF_M, l1, fg, bg);
        cv_text_r(MR_VR, t + MU_P - AF_M_CAP_Y, &AF_M, v, val, bg);
        if (l[n] == '\n')
            cv_text_on(MR_LX, y + 2 * MU_P + HALF_UP(MU_P - 1 - AF_S_CAP_H) - AF_S_CAP_Y, &AF_S, l + n + 1, T_MID, bg);
        return;
    }
#endif
    if (l[n] == '\n') {
        int32_t top = y + HALF_UP(h - (AF_M_CAP_H + 6 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, top, 0, top + AF_M_CAP_H, AL_V, "menu row name's first line");
        cv_text_on(MR_LX, top - AF_M_CAP_Y, &AF_M, l1, fg, bg);
        vy = top - AF_M_CAP_Y;
        top += AF_M_CAP_H + 6;
        GFX_HOOK_ALIGN(0, top, 0, top + AF_S_CAP_H, AL_V, "menu row name's second line");
        cv_text_on(MR_LX, top - AF_S_CAP_Y, &AF_S, l[n + 1] ? l + n + 1 : menu_help(row), T_MID, bg);
    } else {
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "menu row name centred up/down");
        cv_text_on(MR_LX, vy, &AF_M, l1, fg, bg);
    }
    if (!menu_valued(row)) {
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "menu row chevron centred up/down");
        cv_icon_in(MR_VR - 12, y, 0, h, 12, ICON_X_RIGHT, T_PTHEME(0), bg);
        return;
    }
    if (row == MI_HOLD || row == MI_TUNE) {
        char b[8] = "0.4";
        b[2] = (char)('0' + HOLD_MS[settings_hold % 4u] / 100u);
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "menu row value centred up/down");
        GFX_HOOK_ALIGN(0, 0, 0, vy + AF_M.asc, AL_B, "menu row unit on its value's baseline");
        cv_text_r(cv_text_r(MR_VR, vy + AF_M.asc - AF_S.asc, &AF_S, row == MI_TUNE ? "Hz" : "s", T_MID, bg) - 3,
                  vy, &AF_M, row == MI_TUNE ? v : b, val, bg);
        return;
    }
    if (menu_n(row) == 2u && (str_eq(v, "ON") || str_eq(v, "OFF"))) {
        menu_switch(MR_VR, y, h, str_eq(v, "ON"), sel);
        return;
    }
    GFX_HOOK_ALIGN(0, vy + AF_M_CAP_Y, 0, vy + AF_M_CAP_Y + AF_M_CAP_H, AL_V, "menu row value on its line");
    if (row != MI_COLOR) {
        cv_text_r(MR_VR, vy, &AF_M, v, val, bg);
        return;
    }
    {
        uint32_t c;
        const uint16_t tok[5] = {T_BG, T_BG, T_TEXT, T_PTHEME(0), T_PTHEME(1)};
        int32_t x0 = MR_VR - 74, sy = y + HALF_UP(h - 12);
        cv_text_r(x0 - 6, vy, &AF_M, v, val, bg);
        for (c = 0; c < 5u; c++) {
            cv_rrect(x0 + (int32_t)c * 15, sy, 12, 12, -3, T_RAISE, bg);
            cv_rrect(x0 + 1 + (int32_t)c * 15, sy + 1, 10, 10, -2, tok[c], T_RAISE);
        }
    }
}
#if DUELL_TWOCORE
#define CORES_SIG ((uint32_t)(tc.up && !tc.failed && !tcr.paused) * 4099u)
#else
#define CORES_SIG 0u
#endif
static uint32_t about_sig(void)
{
    cpu_meter_poll();
#if DUELL_RAMPLACE
    {
        if (!rp_about_t || fm1_ms - rp_about_t >= 1000u) {
            rp_about_t = fm1_ms | 1u;
            rp_state = (uint8_t)ramplace_check();
        }
    }
    return cpu_sig() + info_usb() * 131u + ovl_lite * 977u + rp_state * 7919u + CORES_SIG;
#endif
    return cpu_sig() + info_usb() * 131u + ovl_lite * 977u + CORES_SIG;
}
#if DUELL_TEST_MODE
static uint32_t test_t;
static void test_sync(void)
{
    if (!test_t || fm1_ms - test_t > 500u)
        cpu_meter_open();
    test_t = fm1_ms ? fm1_ms : 1u;
    cpu_meter_poll();
}
static void test_reset(void)
{
    cpu_meter_open();
    cpum.base = cpu_miss;
    test_t = fm1_ms ? fm1_ms : 1u;
}
static uint8_t test_pick = 0xFFu;
static uint32_t test_slot(void)
{
    uint32_t k;
    if (test_pick < MU_SLOTS && project_used(test_pick))
        return test_pick;
    k = project_cur_slot();
    if (k < MU_SLOTS && project_used(k))
        return k;
    for (k = 0; k < MU_SLOTS; k++)
        if (project_used(k))
            return k;
    return MU_SLOTS;
}
static uint32_t test_missed(void) { return cpum.miss - cpum.base; }
static void test_multi_name(char *b)
{
    uint32_t k = project_cur_slot();
    if (k >= MU_SLOTS) {
        str_cpy(b, "NO MULTI", 24);
        return;
    }
    mu_label(b, k);
    str_cpy(b + str_len(b), " ", 2);
    project_cur_name(b + str_len(b));
}
static uint32_t test_sig(void)
{
    char b[24];
    uint32_t h = 2166136261u, k;
    test_sync();
    h = (h ^ cpu_sig()) * 16777619u;
    h = (h ^ felucca_dbg.erase_max_us / 1000u) * 16777619u;
    test_multi_name(b);
    h = str_hash(h, b);
    for (k = 0; k < 2u; k++) {
        sound_name(&trk[k], b);
        h = str_hash(h + trk[k].eng_req * 31u, b);
    }
    return h;
}
static void test_pct(char *d, uint32_t v) { cpu_pct(d, v); }
static void graph_test(void)
{
    char b[24], v[16];
    uint32_t lvl = cpu_level(), plv = cpum.hold >= 100u ? 2u : cpum.hold >= CPU_WARN ? 1u : 0u, k;
    uint16_t col = cpu_col(lvl, T_BG);
    int32_t fill = (int32_t)(cpum.avg > 100u ? 100u : cpum.avg) * 224 / 100, tick = (int32_t)(cpum.hold > 100u ? 100u : cpum.hold) * 224 / 100, x;
    cv_text_on(10, 3, &AF_S, "MULTI", T_MID, T_BG);
    test_multi_name(b);
    cv_text_r(230, 3, &AF_S, b, project_cur_slot() < MU_SLOTS ? T_TEXT : T_DIM, T_BG);
    for (k = 0; k < 2u; k++) {
        int32_t y = 17 + 13 * (int32_t)k;
        v[0] = (char)('1' + k);
        v[1] = 0;
        cv_text_on(10, y, &AF_S, v, song.sel == k ? T_ACCENT : T_DIM, T_BG);
        cv_text_on(22, y, &AF_S, eng_shown(ENGINES[trk[k].eng_req % NENGINES]->name), T_MID, T_BG);
        sound_name(&trk[k], b);
        cv_text_r(230, y, &AF_S, b, T_TEXT, T_BG);
    }
    cv_text_on(10, 47, &AF_S, "AVERAGE 1 S", T_MID, T_BG);
    test_pct(v, cpum.avg);
    cv_text_r(230, 44, &AF_M, v, col, T_BG);
    cv_rect(8, 64, 224, 8, T_RAISE);
    cv_rect(8, 64, fill, 8, col);
    cv_rect(8 + 224 * (int32_t)CPU_WARN / 100, 72, 1, 3, T_MID);
    cv_rect(8 + (tick > 222 ? 222 : tick), 61, 2, 14, T_TEXT);
    x = cv_text_on(10, 79, &AF_S, "PEAK HOLD", T_MID, T_BG);
    test_pct(v, cpum.hold);
    cv_text_on(x + 6, 79, &AF_S, v, cpu_col(plv, T_BG), T_BG);
    fmt_int(v, (int32_t)(test_missed() > 9999u ? 9999u : test_missed()));
    x = cv_text_r(230, 79, &AF_S, v, cpu_recent() ? cpu_col(2u, T_BG) : T_TEXT, T_BG);
    cv_text_r(x - 6, 79, &AF_S, "MISSED", T_MID, T_BG);
    cv_text_on(10, 93, &AF_S, cpu_word(), lvl ? cpu_col(lvl, T_BG) : T_MID, T_BG);
#ifdef FELUCCA_METER_EST
    cv_text_r(230, 93, &AF_S, "EMULATOR ESTIMATE", T_DIM, T_BG);
#endif
    x = cv_text_on(10, 107, &AF_S, "ERASE", T_MID, T_BG);
    if (felucca_dbg.erase_max_us) {
        fmt_int(v, (int32_t)((felucca_dbg.erase_max_us + 500u) / 1000u));
        str_cpy(v + str_len(v), "MS", 3);
    } else
        str_cpy(v, "--", 3);
    cv_text_on(x + 6, 107, &AF_S, v, T_TEXT, T_BG);
}
#endif
static void edit_param(uint32_t slot, int32_t steps);
static void draw_page_screen(const page_t *p)
{
    uint8_t layer = ui.layer;
    ui.layer = 0;
    page_over = p;
    if (ui.force)
        draw_frame();
    draw_head();
    draw_columns();
    draw_graph();
#if FM1_BIG_SCREEN
    fm1bs_quiet = 0;
#endif
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.hot_t)
        ui.hot_t--;
    draw_foot();
    page_over = 0;
    ui.layer = layer;
}

static uint32_t menu_split(uint32_t first, uint32_t last, uint32_t pg, uint32_t end)
{
    int32_t s = mu_y(end) - 1, y;
    uint32_t k, u;
    for (k = first; k < last; k++)
        if (menu_shown(k) && menu_place(k, &u) == pg && (y = mu_y(u) - 1) <= H_HEAD + 124 && (s > H_HEAD + 124 || y > s))
            s = y;
    return (uint32_t)(s < 240 - 124 ? 240 - 124 : s);
}
#if DUELL_VELO
#define SENSE_SIG ((uint32_t)ui_sense_type * 2654435761u)
#else
#define SENSE_SIG 0u
#endif
static void menu_sec_row(uint32_t k)
{
    int32_t y = mu_y(k);
    uint16_t bg = k == menu_sec() ? M_SEL : T_BG;
    if (k == menu_sec())
        menu_hl(y, MU_H);
    GFX_HOOK_ALIGN(0, y, 0, y + MU_H, AL_V, "menu row name centred up/down");
    cv_text_on(MR_LX, y + CAP_IN(M, MU_H), &AF_M, MTAB_NAME[k], T_TEXT, bg);
    cv_icon_in(MR_VR - 12, y, 0, MU_H, 12, ICON_X_RIGHT, T_PTHEME(0), bg);
}
static void draw_menu(void)
{
    static const khint_t KEYS[6] = {{KC_SELECT, "ROW"}, {KC_K1, "VALUE"}, {KC_OCTUP, "OPEN"}, {KC_SELECT, "SECTION"}, {KC_OCTDN, "BACK"}, {KC_OCTDN, "BACK"}};
    uint32_t pass, k, first, last, split, sig, pg, end, u, list = ui.menu == 6;
#if DUELL_TEST_MODE
    if (ui.menu == 3) {
        draw_page_screen(&TEST_PAGE);
        return;
    }
#endif
    if (ui.menu == 4) {
        draw_page_screen(&MLEARN_PAGE);
        if (!ui.msg_t)
            menu_head();
        return;
    }
#if DUELL_BENCH
    if (ui.menu == 5) {
        bench_draw();
        return;
    }
#endif
    {
        uint32_t r;
        sig = 2166136261u;
        for (r = 0; r < MI_COUNT; r++)
            sig = (sig ^ menu_get(r)) * 16777619u;
    }
    sig += ui.menu * 7u + ui.menu_sel * 131u + settings.palette * 1009u + settings_hold * 3511u +
          settings_leds * 6151u + ui_prefs * 4099u + song.rec * 65537u + song.sel * 13u +
          ui_rec_prefs * 92821u + ui_scr * 131071u +
          ui_prefs2 * 524287u + ui_idle * 1048573u +
          SENSE_SIG + (uint32_t)ui_notes_off * 40503u +
          (uint32_t)(song.g[G_TUNE] + 64) * 8191u + ui_home_pg * 27449u +
          (ui.menu == 2 ? ui.menu_scroll * 48611u + about_sig() * 40507u + about_step() * 6007u : 0u);
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    sig += ui.msg_t ? 0x9E3779B9u + (uint32_t)ui.msg[0] * 977u : 0u;
    if (!ui.force && sig == ui.menu_sig)
        return;
    ui.menu_sig = sig;
    if (ui.menu == 2 && !ui.menu_scroll) {
        splash_frame(about_step(), ABOUT_KY);
        return;
    }
    menu_head();
    if (ui.menu == 2) {
        int32_t scroll = ui.menu_scroll, max = menu_scroll_max();
        int32_t thumb = MENU_DOC_H * MENU_DOC_H / (max + MENU_DOC_H);
        if (thumb < 12) thumb = 12;
        for (pass = 0; pass < 2u; pass++) {
            CV_BANDS(240, pass ? MENU_DOC_H - 124u : 124u, T_BG) {
                cv_bg = T_BG;
                cv_oy = pass ? -124 : 0;
                cv_scroll = 1;
                menu_document(-scroll, 1);
                cv_scroll = 0;
                cv_rrect(229, 4, 3, MENU_DOC_H - 8, 1, T_LINE, T_BG);
                cv_rrect(229, 4 + (max ? scroll * (MENU_DOC_H - 8 - thumb) / max : 0), 3, thumb, 1, T_MID, T_LINE);
                cv_oy = 0;
                cv_blit(0, H_HEAD + pass * 124u + (uint32_t)cv_by);
            }
        }
        cv_begin(240, 240 - (H_HEAD + MENU_DOC_H), T_BG);
        about_keys(ABOUT_KY - (H_HEAD + MENU_DOC_H));
        cv_blit(0, H_HEAD + MENU_DOC_H);
        return;
    }
    first = mtab_first(menu_tab());
    last = mtab_end(menu_tab());
    pg = menu_page();
    end = list ? MTAB_LIST : 0u;
    for (k = first; !list && k < last; k++)
        if (menu_shown(k) && menu_place(k, &u) == pg && u + menu_units(k) > end)
            end = u + menu_units(k);
    split = list ? (uint32_t)mu_y(4) - 1u : menu_split(first, last, pg, end);
    for (pass = 0; pass < 2u; pass++) {
        int32_t top_y = pass ? (int32_t)split : H_HEAD;
        CV_BANDS(240, pass ? 240u - split : split - H_HEAD, T_BG) {
            cv_oy = -top_y;
            if (list) {
                for (k = pass ? 4u : 0u; k < (pass ? MTAB_LIST : 4u); k++)
                    menu_sec_row(k);
            } else
                for (k = first; k < last; k++)
                    if (menu_shown(k) && menu_place(k, &u) == pg && mu_y(u) + (int32_t)menu_units(k) * MU_P - 1 > top_y && mu_y(u) - 1 < top_y + (int32_t)CV_FULL_H)
                        menu_row(k);
            if (pass && list)
                cv_key_row(8, 232, MK_Y, (const khint_t[3]){KEYS[4], KEYS[0], KEYS[2]}, 3u, 7u, T_BG);    
            else if (pass) {
                int32_t xe = 232;
                if (MI_READONLY(ui.menu_sel) || MI_OPENS(ui.menu_sel) || ui.menu_sel == MI_ERASE)
                    cv_key_row(8, xe, MK_Y, (const khint_t[3]){KEYS[5], KEYS[0], KEYS[2]}, 3u, 7u, T_BG);
                else if (menu_valued(ui.menu_sel))
                    cv_key_row(8, xe, MK_Y, (const khint_t[3]){KEYS[5], KEYS[0], KEYS[1]}, 3u, 7u, T_BG);
                else
                    cv_key_row(8, xe, MK_Y, (const khint_t[2]){KEYS[5], KEYS[0]}, 2u, 3u, T_BG);
            }
            cv_oy = 0;
            cv_blit(0, (uint32_t)top_y + (uint32_t)cv_by);
        }
    }
}
static void enc_drop(void)
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
}

static void menu_close(void)
{
    if (ui.confirm == CF_ERASE_ALL)
        ui.confirm = 0;
    settings_save();
    ui.menu = 0;
    ui.force = 1;
    go_main();
}
static void menu_open_sec(uint32_t t)
{
    uint32_t r = mtab_first(t) + ui.menu_row[t];
    if (r >= mtab_end(t) || !menu_shown(r))
        for (r = mtab_first(t); r + 1u < mtab_end(t) && !menu_shown(r); r++)
            ;
    ui.menu_sel = (uint8_t)r;
    ui.menu = 1;
    ui.force = 1;
}

static void menu_move(int32_t s)
{
    int32_t dir = s < 0 ? -1 : 1, r = (int32_t)ui.menu_sel, n = s < 0 ? -s : s;
    uint32_t t = menu_tab(), f = mtab_first(t), e = mtab_end(t);
    for (; n > 0; n--) {
        int32_t q = r + dir;
        while (q >= (int32_t)f && q < (int32_t)e && !menu_shown((uint32_t)q))
            q += dir;
        if (q < (int32_t)f || q >= (int32_t)e)
            break;
        r = q;
    }
    ui.menu_sel = (uint8_t)r;
    ui.menu_row[t] = (uint8_t)(ui.menu_sel - f);
}
static int32_t accel(uint32_t role, int32_t s, int32_t range);
static int32_t kr_pass(uint32_t k, int32_t s);
static void menu_input(uint32_t oct)
{
    int32_t s;
    uint32_t k, up = (oct >> 1) & 1u, dn = oct & 1u;
    if (panel_enc(EN_PRESET) | panel_enc(EN_ALGO))
        ui_message("HOME CLOSES SETTINGS");
    if (ui.menu == 6) {
        if ((s = panel_enc(EN_SELECT)) != 0) {
            k = (uint32_t)clamp((int32_t)menu_sec() + clamp(s, -8, 8), 0, MTAB_LIST - 1);
            ui.menu_sel = (uint8_t)(mtab_first(k) + ui.menu_row[k]);
        }
        for (k = 0; k < 4u; k++)
            kr_pass(k, panel_enc(EN_K1 + k));
        if (up)
            menu_open_sec(menu_sec());
        else if (dn)
            menu_close();
        enc_drop();
        return;
    }
    if (ui.menu == 3 || ui.menu == 4) {
        uint8_t layer = ui.layer;
        if (ui.menu == 4 && up) {
            if (ui.ml.on)
                ml_oct(2u);
            else if (ml_act == 1u)
                ml_toggle();
            else if (ml_act == 2u) {
                if (ml_count()) {
                    ui.confirm = CF_ML_CLEAR;
                    ui.confirm_trk = 0;
                } else
                    ui_message("NOTHING LEARNED");
            }
            if (ui.confirm != CF_ML_CLEAR)
                ml_act = 0;
            ui.force = 1;
            enc_drop();
            return;
        }
        if (dn) {
            if (ui.menu == 4 && ml_act)
                ml_act = 0;
            else
                ui.menu = 1;
            ui.force = 1;
            enc_drop();
            return;
        }
        ui.layer = 0;
#if DUELL_TEST_MODE
        page_over = ui.menu == 3 ? &TEST_PAGE : &MLEARN_PAGE;
#else
        page_over = &MLEARN_PAGE;
#endif
        for (k = 0; k < 4u; k++)
            if ((s = panel_enc(EN_K1 + k)) != 0) {
                ui.hot_col = (uint8_t)k;
                ui.hot_t = 40;
                edit_param(k, s);
            }
        page_over = 0;
        ui.layer = layer;
        enc_drop();
        return;
    }
    if (ui.menu == 2) {
        if (dn) {
            ui.menu = 1, ui.force = 1;
            enc_drop();
            return;
        }
        if ((s = panel_enc(EN_K1)) != 0)
            ui.menu_scroll = (uint16_t)clamp((int32_t)ui.menu_scroll + clamp(s, -128, 128) * 18, 0, menu_scroll_max());
        for (s = clamp(panel_enc(EN_SELECT), -4, 4); s; s -= s > 0 ? 1 : -1)
            ui.menu_scroll = (uint16_t)about_section(ui.menu_scroll, s);
        enc_drop();
        return;
    }
    if (dn) {
        if (menu_tab() == MTAB_SCHAIN)
            ui.menu_sel = MI_SCHAIN;
        else
            ui.menu = 6;
        ui.force = 1;
        enc_drop();
        return;
    }
    if ((s = panel_enc(EN_SELECT)) != 0)
        menu_move(s);
    for (s = 0, k = 0; k < 4u; k++) {
        int32_t e = kr_pass(k, panel_enc(EN_K1 + k));
        s += ui.menu_sel == MI_TUNE ? accel(EN_K1 + k, e, (int32_t)TUNE_N) :
             ui.menu_sel == MI_SC1NT || ui.menu_sel == MI_SC2NT || ui.menu_sel == MI_SPLIT ? accel(EN_K1 + k, e, 127) :
             ui.menu_sel == MI_XFADE ? accel(EN_K1 + k, e, 100) : e;
    }
    if (menu_valued(ui.menu_sel)) {
        if (s) {
            uint32_t was = menu_get(ui.menu_sel);
            menu_put(ui.menu_sel, menu_step(ui.menu_sel, s));
            if (menu_get(ui.menu_sel) != was && !MI_PROJECT(ui.menu_sel)) {
                if (menu_n(ui.menu_sel) == 2u)
                    settings_save();
                else {
                    ui.mset_dirty = 1;
                    ui.mset_t = fm1_ms;
                }
            }
        }
    } else if (up) {
        if (ui.menu_sel == MI_SCHAIN) {
            menu_open_sec(MTAB_SCHAIN);
        } else if (ui.menu_sel == MI_MLEARN) {
            ui.menu = 4;
            ml_act = 0;
            ui.force = 1;
        } else if (ui.menu_sel == MI_ERASE) {
            ui.confirm = CF_ERASE_ALL;
            ui.confirm_trk = 0;
            ui.force = 1;
#if DUELL_TEST_MODE
        } else if (ui.menu_sel == MI_TEST) {
            ui.menu = 3;
            cpu_meter_open();
            ui.force = 1;
#endif
        } else if (ui.menu_sel == MI_GUIDE) {
            guide_open(1);
        } else if (ui.menu_sel == MI_ABOUT) {
            ui.menu = 2;
            about_t0 = fm1_ms;
            cpu_meter_open();
            ui.menu_scroll = 0;
            ui.force = 1;
        }
    }
    enc_drop();
}

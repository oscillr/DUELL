/* SPDX-License-Identifier: GPL-3.0-only */
#define GD_X UT_T6_X
#define GD_W (240 - 2 * UT_T6_X)
#define GD_HINT_Y UT_T6_END
static uint8_t guide_pick[4];
#define GUIDE_KNOB_MSG "HOME CLOSES GUIDE"               
static const khint_t *guide_kh;
static uint32_t guide_sig;
static char sp_guide[241];
static char sp_guide_keys[72];
static uint32_t guide_lo(void) { return ui.guide_menu ? 4u : 1u; }
static uint32_t guide_hi(void) { return GUIDE_N; }
static int guide_ask(uint32_t pg) { return pg >= 1u && pg <= 3u; }
static uint32_t guide_rec_mode(void) { return guide_pick[0] == 1u ? 2u : guide_pick[0] == 2u ? 1u : 0u; }
#if SMK_SCREEN
static uint32_t guide_rec_chords(void) { return 1u; }
#else
static uint32_t guide_rec_chords(void) { return guide_pick[0] == 0u ? 0u : 1u; }
#endif

#if DUELL_BENCH
static int guide_seen(void) { return 1; }
#else
static int guide_seen(void) { return (ui_prefs2 & (PREF_GUIDE_SEEN >> 16)) != 0u; }
#endif
static void guide_open(uint32_t from_menu)
{
#if DUELL_BENCH
    if (from_menu) {
        ui.menu = 5;
        bench_open();
        ui.force = 1;
        return;
    }
#endif
    ui.guide_menu = (uint8_t)(from_menu != 0u);
    ui.guide = (uint8_t)guide_lo();
    guide_pick[0] = 0;
    guide_pick[1] = 0;
    guide_pick[2] = (uint8_t)guide_rec_chords();
    guide_pick[3] = 0;
    guide_sig = 0;
    ui.force = 1;
    if (!from_menu) {
        ui.msg_t = 0;
        ui.msg2[0] = 0;
    }
}
static void guide_close(void)
{
    uint32_t first = !ui.guide_menu;
    ui.guide = 0;
    ui.guide_menu = 0;
    ui.force = 1;
    if (first && !guide_seen()) {
        ui_prefs2 |= (uint8_t)(PREF_GUIDE_SEEN >> 16);
        settings_save();
    }
}
static void guide_page(int32_t d)
{
    ui.guide = (uint8_t)clamp((int32_t)ui.guide + d, (int32_t)guide_lo(), (int32_t)guide_hi());
}
static void guide_apply(uint32_t pg)
{
    if (ui.guide_menu)
        return;
    if (pg == 1u) {
        mac_preset_put(guide_pick[0] == 1u ? MPRE_CIRCUIT : guide_pick[0] == 2u ? MPRE_MPC : MPRE_STANDARD);
        guide_pick[1] = (uint8_t)guide_rec_mode();
        guide_pick[2] = (uint8_t)guide_rec_chords();
    } else if (pg == 2u)
        duell_mode_req = (uint8_t)(guide_pick[1] == 0u ? DM_LAYER : guide_pick[1] == 1u ? DM_STEREO : DM_SPLIT);
    else if (pg == 3u) {
        chords_put(guide_pick[2] == 0u);
        if (guide_pick[3])
            mods_run_put(0u, 0u);
        else if (!mods_run_get(0u))
            mods_run_put(0u, 1u);
    }
}

static void play_press(uint32_t now);
static int guide_input(uint32_t pressed, uint32_t rec, uint32_t now)
{
    int32_t s;
    if ((pressed >> panel.btn[B_HOME]) & 1u) {
        guide_close();
        ui.home_t0 |= 2u;
        if (ui.menu)
            menu_close();
        enc_drop();
        return 1;
    }
    if (leave_pressed(pressed) || ((pressed >> panel.btn[B_SAVE]) & 1u)) {
        guide_close();
        return 0;
    }
    if ((pressed >> panel.btn[B_PLAY]) & 1u)
        play_press(now);
    if (rec == BT_TAP) {
        if (ui.menu)
            rec_hold_tap();
        else
            rec_tap();
    }
    song.grid = (uint8_t)keys_mode();
    if ((pressed >> panel.btn[B_OCTUP]) & 1u) {
        guide_apply(ui.guide);
        if (ui.guide >= guide_hi()) {
            guide_close();
            enc_drop();
            return 1;
        }
        guide_page(1);
    }
    if ((pressed >> panel.btn[B_OCTDN]) & 1u)
        guide_page(-1);
    s = panel_enc(EN_SELECT);
    if (ui.guide == 3u && !ui.guide_menu) {
        int32_t a = s + panel_enc(EN_K1) + panel_enc(EN_K3), b = panel_enc(EN_K2) + panel_enc(EN_K4);
        if (a)
            guide_pick[2] = (uint8_t)(a > 0 ? 1u : 0u);
        if (b)
            guide_pick[3] = (uint8_t)(b > 0 ? 1u : 0u);
        s = 0;
    } else if (guide_ask(ui.guide) && !ui.guide_menu) {
        uint32_t k;
        for (k = EN_K1; k <= EN_K4; k++) {
            int32_t d = panel_enc(k);
            if (d)
                s = d;
        }
    }
    if (s != 0) {
        if (guide_ask(ui.guide) && !ui.guide_menu) {
            uint32_t pk = ui.guide == 1u ? 0u : 1u, n = ui.guide == 1u ? 4u : 3u;
            guide_pick[pk] = (uint8_t)clamp((int32_t)guide_pick[pk] + (s > 0 ? 1 : -1), 0, (int32_t)n - 1);
        } else
            guide_page(s > 0 ? 1 : -1);
    }
    {
        uint32_t k, any = 0;
        for (k = 0; k < NE; k++)
            any |= k != EN_SELECT && !(guide_ask(ui.guide) && !ui.guide_menu) && panel_enc(k) != 0;
        if (any)
            ui_message(GUIDE_KNOB_MSG);
    }
    return 1;
}

static int32_t guide_last_x;
static int32_t guide_wrap(int32_t x, int32_t y, int32_t w, const aafont_t *f, const char *s, uint16_t fg, int32_t p)
{
    char ln[64];
    uint32_t n, last;
    const char *q = s;
    char *said = gfx_said;
    if (said)
        gfx_said_add(s);
    gfx_said = 0;
    while (*q) {
        last = 0;
        for (n = 0; q[n] && n + 1u < sizeof ln; n++) {
            ln[n] = q[n];
            ln[n + 1u] = 0;
            if (q[n] == ' ')
                last = n;
            if (text_w(f, ln) > w && last) {
                n = last;
                break;
            }
        }
        ln[n] = 0;
        guide_last_x = cv_text(x, y, f, ln, fg);
        y += p;
        q += n;
        while (*q == ' ')
            q++;
    }
    gfx_said = said;
    return y;
}
#if !DUELL_BENCH
#if SMK_SCREEN
static int32_t smk_pill_w(const char *lb) { return text_w(&AF_S, lb) + 8; }
static int32_t smk_pill(int32_t x, int32_t y, const char *lb)
{
    int32_t pw = smk_pill_w(lb);
    cv_rrect(x, y, pw, KC_H + 1, 4, T_KEY, T_BG);
    cv_text_in(x, y + HALF_UP(KC_H - AF_S_CAP_H) - AF_S_CAP_Y, pw, &AF_S, lb, T_KINK, T_KEY);
    return x + pw;
}
static const char *smk_kc_name(uint32_t id) { return id == KC_OCTDN ? "OCT-" : id == KC_OCTUP ? "OCT+" : id == KC_HOME ? "PATCH" : 0; }
static int32_t guide_kw(uint32_t id) { return smk_kc_name(id) ? smk_pill_w(smk_kc_name(id)) : kc_w(id); }
static int32_t guide_kcap(int32_t x, int32_t y, uint32_t id) { return smk_kc_name(id) ? smk_pill(x, y, smk_kc_name(id)) : cv_keycap(x, y, id, T_KEY, T_KINK, T_BG); }
#else
#define guide_kw(id) kc_w(id)
#define guide_kcap(x, y, id) cv_keycap((x), (y), (id), T_KEY, T_KINK, T_BG)
#endif
static int32_t guide_rich(int32_t x, int32_t base, int32_t w, const char *s)
{
    int32_t cx = x;
    char *said = gfx_said;
    if (said)
        gfx_said_add(s);
    gfx_said = 0;
    while (*s) {
        char wd[24];
        uint32_t n = 0, tl = 0;
        int32_t id, wpx;
        while (*s == ' ')
            s++;
        while (s[n] && s[n] != ' ' && n + 1u < sizeof wd) {
            wd[n] = s[n];
            n++;
        }
        wd[n] = 0;
        id = kc_tag(wd, &tl);
        wpx = id >= 0 ? kc_w((uint32_t)id) : text_w(&AF_M, wd);
#if SMK_SCREEN
        if (wd[0] == '[') {
            char lb[16];
            uint32_t a = 1u, b = 0, e;
            for (e = 1u; wd[e] && wd[e] != ']'; e++)
                ;
            while (a < e && b + 1u < sizeof lb)
                lb[b++] = wd[a] == '_' ? ' ' : wd[a], a++;
            lb[b] = 0;
            wpx = smk_pill_w(lb) + (wd[e] && wd[e + 1u] ? text_w(&AF_M, wd + e + 1u) : 0);
            if (cx > x && cx + wpx > x + w) {
                cx = x;
                base += UT_T6_G_LINE;
            }
            cx = smk_pill(cx, base - AF_M_CAP_H + 1 - (KC_H - AF_M_CAP_H) / 2, lb);
            if (wd[e] && wd[e + 1u])
                cx = cv_text_on(cx, UT_TY(M, base), &AF_M, wd + e + 1u, T_TEXT, T_BG);
            cx += 5;
            s += n;
            continue;
        }
#endif
        if (id >= 0 && wd[tl])
            wpx += text_w(&AF_M, wd + tl);
        if (cx > x && cx + wpx > x + w) {
            cx = x;
            base += UT_T6_G_LINE;
        }
        if (id >= 0) {
            cx = cv_keycap(cx, base - AF_M_CAP_H + 1 - (KC_H - AF_M_CAP_H) / 2, (uint32_t)id, T_KEY, T_KINK, T_BG);
            if (wd[tl])
                cx = cv_text_on(cx, UT_TY(M, base), &AF_M, wd + tl, T_TEXT, T_BG);
        } else
            cx = cv_text_on(cx, UT_TY(M, base), &AF_M, wd, T_TEXT, T_BG);
        cx += 5;
        s += n;
    }
    gfx_said = said;
    return base;
}
typedef struct { int16_t top, h, nbase, dbase; } t6_opt_t;
static void guide_option(const t6_opt_t *g, const char *name, const char *d1, const char *d2, const char *d3, const char *tag, uint32_t picked)
{
    const char *d[3];
    uint32_t i;
    uint16_t pc = T_PTHEME(song.sel), sel = ux_mix(T_BG, pc, UT_T6_SEL_PCT), fill = picked ? sel : T_BG;
    uint16_t grey = ux_mix(T_BG, T_TEXT, UT_GREY_PCT), lilac = ux_mix(sel, T_TEXT, UT_T6_DESC_SEL_PCT);
    int32_t nx;
    d[0] = d1;
    d[1] = d2;
    d[2] = d3;
    if (picked)
        { CV_HL(UT_T6_BOX_X, g->top, UT_T6_BOX_W, g->h); cv_card(UT_T6_BOX_X, g->top, UT_T6_BOX_W, g->h, sel, T_BG); }
    nx = cv_text_on(GD_X, UT_TY(L, g->nbase), &AF_L, name, T_TEXT, fill);
    if (tag[0]) {
        int32_t pw = text_w(&AF_S, tag) + 2 * UT_T6_PILL_PAD, ph = AF_L_CAP_H, px = nx + UT_T6_PILL_GAP, py = g->nbase - ph + 1;
        uint16_t ink = ux_cr(T_TEXT, pc) >= 300u ? T_TEXT : ux_cr(T_BG, pc) >= ux_cr(T_TEXT, pc) ? T_BG : T_TEXT;
        cv_rrect(px, py, pw, ph, UT_T6_PILL_R, pc, fill);
        cv_text_in(px, py + HALF_UP(ph - AF_S_CAP_H) - AF_S_CAP_Y, pw, &AF_S, tag, ink, pc);
    }
    for (i = 0; i < 3u; i++)
        if (d[i][0])
            cv_text_on(GD_X, UT_TY(S, g->dbase + (int32_t)i * UT_T6_LINE), &AF_S, d[i], picked ? lilac : grey, fill);
}
static void guide_leader(int32_t x, int32_t y0, int32_t y, int32_t x1)
{
    cv_rect(x, y0, 1, y - y0 + 1, T_MID);
    if (x1 < x)
        cv_rect(x1, y, x - x1 + 1, 1, T_MID);
    else
        cv_rect(x, y, x1 - x, 1, T_MID);
}
#if SMK_SCREEN
#define GD_CAP_END (50 + CAP_Y + CAP_H + 2)
#else
#define GD_CAP_END 65
#endif
static void guide_leader2(int32_t x, int32_t y, int32_t xc, int32_t y1)
{
    cv_rect(x, y, xc - x + 1, 1, T_PTHEME(song.sel));
    cv_rect(xc, y1, 1, y - y1 + 1, T_PTHEME(song.sel));
}
static void guide_setup3(void)
{
    static const t6_opt_t O3[4] = {{45, 25, 64, 0}, {72, 25, 91, 0}, {122, 25, 141, 0}, {149, 25, 168, 0}};
    static const char *const Q[2] = {"Chords stored in the patches?", "Arp stored in the patches?"};
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        if (!(i & 1u))
            cv_text_on(GD_X, UT_TY(M, UT_T6_Q_BASE + 77 * (int32_t)(i >> 1)), &AF_M, Q[i >> 1], T_TEXT, T_BG);
        guide_option(&O3[i], i & 1u ? "OFF" : "ON", "", "", "", "", guide_pick[2u + (i >> 1)] == (i & 1u));
    }
}
#if SMK_SCREEN
static int32_t guide_tok_w(const char *w, uint32_t n)
{
    char b[24];
    uint32_t i;
    for (i = 0; i < n && i + 1u < sizeof b; i++)
        b[i] = w[i] == '_' ? ' ' : w[i];
    b[i] = 0;
    if (b[0] == '[' && i > 2u) {
        b[i - 1u] = 0;
        return smk_pill_w(b + 1);
    }
    if (b[0] == '#' && i == 2u)
        return AF_S_CAP_H;
    if (b[0] == '{' && i == 3u)
        return text_w(&AF_M, b[1] == 'G' ? "GLOBAL" : b[1] == '1' ? "PART 1" : "PART 2");
    return text_w(&AF_M, b);
}
static void guide_tok(int32_t x, int32_t base, const char *w, uint32_t n)
{
    char b[24];
    uint32_t i;
    for (i = 0; i < n && i + 1u < sizeof b; i++)
        b[i] = w[i] == '_' ? ' ' : w[i];
    b[i] = 0;
    if (b[0] == '[' && i > 2u) {
        b[i - 1u] = 0;
        (void)smk_pill(x, base - AF_M_CAP_H + 1 - (KC_H - AF_M_CAP_H) / 2, b + 1);
    } else if (b[0] == '#' && i == 2u)
        smk_dot(x, base - AF_M_CAP_H + 1, (uint32_t)(b[1] - '1'), T_TEXT);
    else if (b[0] == '{' && i == 3u)
        cv_text_on(x, UT_TY(M, base), &AF_M, b[1] == 'G' ? "GLOBAL" : b[1] == '1' ? "PART 1" : "PART 2",
                   b[1] == 'G' ? smk_gcol() : vt(T_PTHEME(b[1] == '2'), T_BG), T_BG);
    else
        cv_text_on(x, UT_TY(M, base), &AF_M, b, T_TEXT, T_BG);
}
static int32_t guide_rows(int32_t y, const char *s)
{
    char *said = gfx_said;
    if (said)
        gfx_said_add(s);
    gfx_said = 0;
    while (*s) {
        int32_t x = GD_X;
        while (*s && *s != '\n') {
            uint32_t n = 0;
            while (*s == ' ')
                s++;
            while (s[n] && s[n] != ' ' && s[n] != '\n')
                n++;
            if (n) {
                guide_tok(x, y, s, n);
                x += guide_tok_w(s, n) + 4;
            }
            s += n;
        }
        if (*s == '\n') {
            s++;
            y += UT_T6_G_LINE;
        }
    }
    gfx_said = said;
    return y;
}
static void guide_topics(const char *const *t)
{
    int32_t y = UT_T6_G_HEAD0;
    uint32_t i;
    for (i = 0; i < 3u && t[2u * i]; i++) {
        if (i) {
            cv_rect(GD_X, y - UT_T6_G_TH + 8, GD_W, 1, ux_mix(T_BG, T_TEXT, 22));
            y += 8;
        }
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, t[2u * i], T_PTHEME(song.sel), T_BG);
        y = guide_rows(y + UT_T6_G_HT, t[2u * i + 1u]) + UT_T6_G_TH;
    }
}
static void guide_fm1_page(uint32_t pg);
static void guide_content(uint32_t pg)
{
    static const char *const T[6][6] = {
        {"TWO PARTS", "KNOBS #1 - #4 = {1}\nKNOBS #5 - #8 = {2}",
         "THREE COLOURS", "{1} {2} = the two parts\n{G} = the whole unit", 0, 0},
        {"SWITCH PARTS", "{1} only = [GLOBE] + [CHN_1] C3\n{2} only = [GLOBE] + [CHN_2] C#3\nBoth = [GLOBE] + [CHN_1] [CHN_2]",
         "KEY SPLIT", "In STEREO and DUEL:\n{1} = low keys\n{2} = high keys\nMove = [BT] MENU > PLAYING > SPLIT", 0, 0},
        {"CONTROLS", "{1} LEVEL = [FADER_1]\n{2} LEVEL = [FADER_2]\n{1} MORPH = [FADER_3]\n{2} MORPH = [FADER_4]\nLFO = [KNOB_BANK]\nENVELOPE = [FADER_BANK]\nMOD MATRIX =\n[KNOB_BANK] + [FADER_BANK]\nMENU = [BT]", 0, 0, 0, 0},
        {"PADS", "An effect = hold a pad\nMore of it = press harder",
         "PERFORM", "Your eight knobs = [NOTE_REPEAT]\nPut a control there: on its page,\nhold [NOTE_REPEAT] + turn its knob", 0, 0},
        {"QUICK EDIT", "Main knobs over the page = hold\n[PARA] [SCALE] [GLOBE] [ARP]\n[SEQ] or [SEQ_REC]",
         "PRINTED KEYS", "ARP RATE = [ARP] + [1/4] .. [1/32T]\nSCALE ROOT =\n[GLOBE] + [SC_C] .. [SC_B]", 0, 0},
        {"RESET A KNOB", "[OCT-] + turn the knob",
         "PARAMETER LOCK", "A step's own value =\nhold its key + [OCT+] + turn a knob",
         "STOP ALL", "[SEQ_PLAY] twice"}};
    if (pg == 1u || pg == 2u)
        guide_fm1_page(pg);
    else if (pg == 3u)
        guide_setup3();
    else if (pg == 4u)
        guide_fm1_page(4u);
    else if (pg >= 5u && pg <= 10u)
        guide_topics(T[pg - 5u]);
}
#define guide_content guide_content_fm1
#endif
static void guide_content(uint32_t pg)
{
    static const t6_opt_t O1[4] = {{45, 25, 64, 0}, {72, 39, 91, 106}, {113, 39, 132, 147}, {154, 39, 173, 188}};
    static const t6_opt_t O2[3] = {{45, 55, 64, 79}, {102, 37, 120, 134}, {141, 37, 159, 173}};
    int32_t y;
    if (pg == 1u) {
        cv_text_on(GD_X, UT_TY(M, UT_T6_Q_BASE), &AF_M, "What do you play DUELL with?", T_TEXT, T_BG);
        guide_option(&O1[0], "ITS OWN KEYS", "", "", "", "", guide_pick[0] == 0u);
        guide_option(&O1[1], "CIRCUIT TRACKS", "Its knobs 1 to 8 turn the macros", "", "", "", guide_pick[0] == 1u);
        guide_option(&O1[2], "MPC/FORCE", "Its Q-Links turn the macros", "", "", "", guide_pick[0] == 2u);
        guide_option(&O1[3], "OTHER MIDI", "Another keyboard or a sequencer", "", "", "", guide_pick[0] == 3u);
    } else if (pg == 2u) {
        uint32_t r = guide_rec_mode();
        cv_text_on(GD_X, UT_TY(M, UT_T6_Q_BASE), &AF_M, "How do you want to start?", T_TEXT, T_BG);
        guide_option(&O2[0], "LAYER", "Both parts combined:", "velocity crossfade, key split", "", "", guide_pick[1] == 0u);
        guide_option(&O2[1], "STEREO", "Both parts in one stereo field", "", "", r == 1u ? "RECOMMENDED" : "", guide_pick[1] == 1u);
        guide_option(&O2[2], "DUEL", "Dual mono, for external effects", "", "", r == 2u ? "RECOMMENDED" : "", guide_pick[1] == 2u);
    } else if (pg == 3u)
        guide_setup3();
    else if (pg == 4u) {
        const int32_t cx = 240 - 12 - CAP_W, tw = 172, my = AF_M_CAP_Y + AF_M_CAP_H / 2;
        static const char *const NOTE[3] = {"Part 1 or 2", "The morph end that you edit", "POLY: remaining voices with the current settings, or MONO, LEGATO"};
        static const int32_t NY[3] = {72, 108, 142};
        uint32_t i;
        char *said = gfx_said;
        gfx_said = 0;
        cv_oy += 50;
        head_capsule(cx, 0, 1u, 0u, 8, 0u);
        cv_oy -= 50;
        gfx_said = said;
        for (i = 0; i < 3u; i++) {
            int32_t xc = cx + (int32_t)i * CAP_NUM_W + (i == 0u ? CAP_NUM_W : i == 1u ? CAP_LET_W : CAP_VOI_W) / 2;
            y = guide_wrap(GD_X, NY[i], i == 2u ? tw + 24 : tw, &AF_M, NOTE[i], T_TEXT, UT_T6_G_LINE + 1);
            guide_leader2(guide_last_x + 3, y - (UT_T6_G_LINE + 1) + my, xc, GD_CAP_END);
        }
    } else if (pg == 5u) {
        y = UT_T6_G_HEAD0;
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, "PERFORM MODE", T_PTHEME(song.sel), T_BG);
        y = guide_rich(GD_X, y + UT_T6_G_HT, GD_W, "Hold [FX] and the white keys turn into effects.") + UT_T6_G_TH;
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, "QUICK EDIT", T_PTHEME(song.sel), T_BG);
        y = guide_rich(GD_X, y + UT_T6_G_HT, GD_W, "Keep [SEL] [ENV] [LFO] [EDIT] [GLO] [ARP] [SEQ] or [REC] pressed to show its main knobs over the page.") + UT_T6_G_TH;
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, "STOP ALL", T_PTHEME(song.sel), T_BG);
        guide_rich(GD_X, y + UT_T6_G_HT, GD_W, "Tap [PLAY] twice.");
    } else {
        y = UT_T6_G_HEAD0;
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, "RESET A KNOB", T_PTHEME(song.sel), T_BG);
        y = guide_rich(GD_X, y + UT_T6_G_HT, GD_W, "Hold [OCT-] and turn the knob.") + UT_T6_G_TH;
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, "SAVE OVER A PATCH", T_PTHEME(song.sel), T_BG);
        y = guide_rich(GD_X, y + UT_T6_G_HT, GD_W, "Keep [SAVE] pressed.") + UT_T6_G_TH;
        cv_text_on(GD_X, UT_TY(L, y), &AF_L, "PARAMETER LOCK", T_PTHEME(song.sel), T_BG);
        guide_rich(GD_X, y + UT_T6_G_HT, GD_W, "One step gets its own value for the knob you turn. With a note key down, press [OCT+] and turn a knob.");
    }
}
#if SMK_SCREEN
static void guide_fm1_page(uint32_t pg) { guide_content_fm1(pg); }
#undef guide_content
#endif
static void guide_legend(const khint_t *h, uint32_t n)
{
    uint32_t i;
    int32_t x[3], w[3];
    int word1 = 1;
    uint16_t grey = ux_mix(T_BG, T_TEXT, UT_GREY_PCT);
    (void)n;
    for (;;) {
        for (i = 0; i < 3u; i++)
            w[i] = h[i].act ? guide_kw(h[i].key) + (h[i].act[0] && (i != 1u || word1) ? UT_T6_LEG_GAP + text_w(&AF_S, h[i].act) : 0) : 0;
        x[0] = UT_T6_LEG_X1;
        x[2] = UT_T6_LEG_R - w[2];
        x[1] = 120 - w[1] / 2;
        if (!word1 || !h[1].act || ((!h[0].act || x[1] - x[0] - w[0] >= UT_T6_LEG_MIN) && (!h[2].act || x[2] - x[1] - w[1] >= UT_T6_LEG_MIN)))
            break;
        word1 = 0;
    }
    for (i = 0; i < 3u; i++) {
        int32_t e;
        if (!h[i].act)
            continue;
        e = guide_kcap(x[i], UT_T6_LEG_Y, h[i].key);
        if (h[i].act[0] && (i != 1u || word1))
            cv_text_on(e + UT_T6_LEG_GAP, UT_TY(S, UT_T6_LEG_BASE), &AF_S, h[i].act, grey, T_BG);
    }
    if (ui.guide == 3u && !ui.guide_menu) {
        for (i = 0; i < 2u; i++)
            cv_text_on(cv_keycap(i ? UT_T6_LEG_X2 : UT_T6_LEG_X1, UT_T6_LEG_Y - UT_T6_LEG_LINE, KC_K1 + i, T_KEY, T_KINK, T_BG) + UT_T6_LEG_GAP,
                       UT_TY(S, UT_T6_LEG_BASE - UT_T6_LEG_LINE), &AF_S, i ? "ARP" : "CHORDS", grey, T_BG);
    } else if (guide_ask((ui.guide - 1u) % GUIDE_N + 1u) && !ui.guide_menu) {
        int32_t up = h[0].act ? UT_T6_LEG_LINE : 0;
        int32_t e = cv_keycap(UT_T6_LEG_X1, UT_T6_LEG_Y - up, KC_K1, T_KEY, T_KINK, T_BG);
        cv_text_on(e + UT_T6_LEG_GAP, UT_TY(S, UT_T6_LEG_BASE - up), &AF_S, "CHOOSE", grey, T_BG);
    }
}
#else
static void guide_content(uint32_t pg) { (void)pg; }
static void guide_legend(const khint_t *h, uint32_t n) { (void)h; (void)n; }
#endif
static void guide_draw(void)
{
    static const khint_t H1[3] = {{KC_OCTDN, 0}, {KC_HOME, "SKIP"}, {KC_OCTUP, "NEXT"}};
    static const khint_t HN[3] = {{KC_OCTDN, "BACK"}, {KC_HOME, "SKIP"}, {KC_OCTUP, "NEXT"}};
    static const khint_t HL[3] = {{KC_OCTDN, "BACK"}, {KC_HOME, 0}, {KC_OCTUP, "FINISH"}};
    static const khint_t HM1[3] = {{KC_OCTDN, 0}, {KC_HOME, "CLOSE"}, {KC_OCTUP, "NEXT"}};
    static const khint_t HM[3] = {{KC_OCTDN, "BACK"}, {KC_HOME, "CLOSE"}, {KC_OCTUP, "NEXT"}};
    static const khint_t HMF[3] = {{KC_OCTDN, "BACK"}, {KC_HOME, 0}, {KC_OCTUP, "FINISH"}};
    uint32_t pg = (ui.guide - 1u) % GUIDE_N + 1u, sig = pg * 1024u + ui.guide_menu * 512u + guide_pick[0] * 64u + guide_pick[1] * 16u + guide_pick[2] * 4u + guide_pick[3];
    if (ui.force || guide_sig != sig + 1u) {
        static const int32_t EDGE[3] = {H_HEAD, H_HEAD + 124, GD_HINT_Y};
        uint32_t band;
        const khint_t *kh = ui.guide_menu ? (pg == GUIDE_N ? HMF : pg == guide_lo() ? HM1 : HM) : pg == 1u ? H1 : pg == GUIDE_N ? HL : HN;
        guide_sig = sig + 1u;
        guide_kh = kh;
        sp_guide[0] = sp_guide_keys[0] = 0;
        for (band = 0; band < 2u; band++) {
            int32_t y0 = EDGE[band];
            int first = 1;
            CV_BANDS(240, (uint32_t)(EDGE[band + 1] - y0), T_BG) {
                cv_oy = -y0;
                gfx_said = first && band == 0u && ann_on() ? sp_guide : 0;
                gfx_said_max = sizeof sp_guide;
                guide_content(pg);
                gfx_said = first && band == 1u && ann_on() ? sp_guide_keys : 0;
                gfx_said_max = sizeof sp_guide_keys;
                if (band == 1u)
                    guide_legend(kh, 3u);
                gfx_said = 0;
                first = 0;
                cv_oy = 0;
                cv_blit(0, (uint32_t)y0 + (uint32_t)cv_by);
            }
        }
    }
    if (ui.guide_menu && !ui.msg_t)
        menu_head();
    else
        draw_head();
    draw_foot();
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    ui.force = 0;
}

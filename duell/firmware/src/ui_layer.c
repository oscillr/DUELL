/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "ui_tools.c"
enum { LK_HOLD, LK_SET, LK_QUICK };
typedef struct {
    uint8_t btn, kind, fam;
    const char *head;
    const char *name, *tag;
} layer_t;
static const layer_t LAYERS[LAYER_N] = {
    {0, 0, 0, "", "", ""},
    {0, 0, 0, "", "", ""},
    {B_GLO, LK_QUICK, FAM_HOME, "QUICK GLO", "GLO", ""},
    {B_EDIT, LK_SET, FAM_EDIT, "QUICK MULTI", "EDIT", "SET"},
    {B_SEQ, LK_SET, FAM_SEQ, "QUICK SEQ", "SEQ", "TOOLS"},
    {B_REC, LK_SET, FAM_HOME, "QUICK REC", "REC", "SET"},
    {B_LFO, LK_QUICK, FAM_LFO, "QUICK LFO", "LFO", ""},
    {B_ENV, LK_QUICK, FAM_ENV, "QUICK ENV", "ENV", ""},
    {B_ARP, LK_QUICK, FAM_ARP, "QUICK ARP", "ARP", ""},
    {B_SCL, LK_QUICK, FAM_HOME, "QUICK MACRO", "SEL", ""},
};
static const uint8_t LY_KC[LAYER_N] = {0, 0, KC_GLO, KC_EDIT, KC_SEQ, KC_REC, KC_LFO, KC_ENV, KC_ARP, KC_SCL};
static const page_t LY_SEQ = {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}};
static const page_t LY_Q[4] = {
    {"MULTI FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FREEA, P_FREEB, P_FREEC, P_REL}},
    {"LFO", FAM_LFO, SC_TRACK, GR_NONE, {P_LRATE, P_LD_FLT, P_L2RATE, XW_BASE + X_LFO2}},
    {"ENV", FAM_ENV, SC_TRACK, GR_NONE, {P_ATK, P_REL, P_E2FLT, P_E2DEC}},
    {"ARP", FAM_ARP, SC_TRACK, GR_NONE, {P_AMODE, P_ARATE, P_AGATE, P_AOCT}},
};
static page_t ly_qp;
static uint32_t ly_q(uint32_t l) { return l == LAYER_EDIT ? 0u : l == LAYER_LFO ? 1u : l == LAYER_ENV ? 2u : l == LAYER_ARP ? 3u : 4u; }
static const page_t *ly_page(uint32_t l)
{
    uint32_t q = ly_q(l);
    if (q > 3u)
        return l == LAYER_SEQ ? &LY_SEQ : 0;
    ly_qp = LY_Q[q];
    if (q == 0u && twin_on(TSEL)) {
        if (XV(TSEL, X_LINK) || TSEL->p[P_TWTYPE] == TT_COMB) {
            ly_qp.id[2] = P_DRV2;
        } else {
            ly_qp.id[2] = P_CUT2;
            ly_qp.id[3] = P_RES2;
        }
    }
    if (q == 1u) {
        if (TSEL->p[P_LSYNC])
            ly_qp.id[0] = P_LSYNC;
        if (TSEL->p[P_L2SYNC])
            ly_qp.id[2] = P_L2SYNC;
    }
    return &ly_qp;
}
static int ly_two(void) { return twin_on(TSEL) && !XV(TSEL, X_LINK) && TSEL->p[P_TWTYPE] != TT_COMB; }
static const char *quick_label(const page_t *pg, uint32_t s)
{
    static const char *const L[4] = {"MULTI\nCUTOFF", "MULTI\nRES", "TWIN\nCUTOFF", "TWIN\nRES"};
    if (pg != &ly_qp)
        return 0;
    if (ly_qp.id[3] == P_RES2 && ly_two())
        return L[s & 3u];
    if (ly_qp.id[1] == P_LD_FLT && ly_qp.id[3] == XW_BASE + X_LFO2 && (s == 1u || s == 3u))
        return s == 1u ? "MULTI\nCUTOFF" : "TWIN\nCUTOFF";
    return 0;
}
#if BOARD_SMK37
static int ly_keys(uint32_t l) { return l && ((LAYERS[l % LAYER_N].kind != LK_QUICK && l != LAYER_EDIT) || l == LAYER_GLO || l == LAYER_ARP); }
#else
static int ly_keys(uint32_t l) { return l && LAYERS[l % LAYER_N].kind != LK_QUICK && l != LAYER_EDIT; }
#endif
static int ly_lock(uint32_t l) { return l && LAYERS[l % LAYER_N].kind != LK_QUICK; }
static uint32_t ly_seen(uint32_t l) { return LAYERS[l % LAYER_N].kind == LK_QUICK ? 1u : 1u << l; }
#define LY_OPEN 2u
#define LY_COMBO 4u
#define LY_DEAD 8u
#define layer_seen (favorites.defaults[15][31])

static struct {
    uint8_t l, trk, loaded, oct;
    uint8_t cook;
    uint8_t rp_dirty;
    uint8_t qid[4];
    int16_t v[9];
    uint8_t quiet;
    uint32_t quiet_t;
    uint8_t dt_l, dt_hint, dtap;
    uint32_t dt_ms;
    struct { uint8_t page, act, seq, fam[FAM_COUNT], rec, go; } nv;
} lys;
#define LY_QUIET_MS 250u
#define LY_DTAP_MS 300u

static int layer_allowed(void) { return !ui.menu && !ui.confirm && !ui.uboot && !name_on(); }
static uint32_t ly_bit(uint32_t l) { return 1u << panel.btn[LAYERS[l].btn]; }
static uint32_t ly_down(uint32_t l) { return l && ((fm1_in.buttons & ly_bit(l)) != 0u || ui.lock == l); }
static uint32_t layer_bits(void)
{
    uint32_t l, m = 0;
    for (l = LAYER_GLO; l < LAYER_N; l++)
        if (ly_keys(l))
            m |= ly_bit(l);
    return m;
}
static uint32_t layer_btn(void) { return LAYERS[ui.layer % LAYER_N].btn; }
static const char *layer_head(void) { return LAYERS[ui.layer % LAYER_N].head; }
static void layer_foot_title(char *nm, char *ct)
{
    const layer_t *l = &LAYERS[ui.layer % LAYER_N];
    str_cpy(nm, l->name, 12);
    ct[0] = 0;
}
static uint32_t layer_open(void) { return ui.ly && (ui.ly_t0 & LY_OPEN) && ly_down(ui.ly) && layer_allowed() ? ui.ly : 0u; }
static int layer_set_open(void)
{
    return layer_open() && LAYERS[layer_open()].kind == LK_SET;
}
static uint32_t layer_held(void) { return ui.ly && ly_down(ui.ly) && layer_allowed(); }
static int glo_pg(void) { return layer_allowed() && cur_page()->graph == GR_GLO; }

static void layer_masks(void)
{
    uint32_t m = !layer_allowed() || (ui.ly && (ui.ly_t0 & LY_DEAD)) ? 0u
               : ui.ly ? (ly_keys(ui.ly) ? ly_bit(ui.ly) : 0u) : layer_bits() & ~fm1_in.buttons;
    kb_mask = m;
    kb_lock = (uint8_t)(m && ui.lock ? 1u : 0u);
}

static void layer_arm(uint32_t pressed, uint32_t now)
{
    uint32_t l;
    if (ui.ly)
        return;
    for (l = LAYER_GLO; l < LAYER_N; l++)
        if (pressed & ly_bit(l)) {
            ui.ly = (uint8_t)l;
            ui.ly_t0 = (now & ~15u) | 1u | (layer_allowed() ? 0u : LY_DEAD);
            lys.dtap = lys.dt_l == l && fm1_ms - lys.dt_ms <= LY_DTAP_MS;
            lys.dt_l = 0;
            return;
        }
}

static void layer_let_go(uint32_t quiet)
{
    if (lys.rp_dirty) {
        lys.rp_dirty = 0;
        settings_save();
    }
    if (quiet) {
        lys.quiet = 1;
        lys.quiet_t = fm1_ms;
    }
    ui.ly_t0 = 0;
    ui.ly = 0;
    ui.lock = 0;
}

static void layer_lock_input(uint32_t pressed)
{
    uint32_t keep = 1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if (lys.dt_l && (pressed & ~ly_bit(lys.dt_l)))
        lys.dt_l = 0;
    if (!ui.lock)
        return;
    if (pressed & ly_bit(ui.lock))
        ui.lock = 0;
    else if (pressed & ~keep)
        layer_let_go(1);
}
static int layer_locked(void) { return ui.lock && ui.layer == ui.lock; }

static void layer_opened(uint32_t l);
static void layer_lock(uint32_t l, uint32_t now)
{
    ui.page = lys.nv.page;
    memcpy(ui.fam_last, lys.nv.fam, sizeof ui.fam_last);
    ui.act = lys.nv.act;
    song.seq_mode = lys.nv.seq;
    ui.entry_open = 0;
    if (lys.dt_hint || l == LAYER_REC)
        ui.msg_t = 0;
    if (l == LAYER_REC) {
        song.rec = lys.nv.rec;
        if (lys.nv.go && transport_req == 1u)
            transport_req = 0;
        else if (lys.nv.go && (song.playing || seq_counting()))
            transport_req = 2;
        ui.force = 1;
    }
    ui.lock = (uint8_t)l;
    ui.ly_t0 = (now & ~15u) | 1u | LY_OPEN;
    ui.force = 1;
    layer_opened(l);
}

static void layer_opened(uint32_t l)
{
    uint32_t k;
    if (!(layer_seen & ly_seen(l))) {
        layer_seen |= (uint8_t)ly_seen(l);
        settings_save();
    }
    if (lys.dt_hint && ui.msg_t && ui.msg[0] == 'H' && ui.msg[5] == '[') {
        ui.msg_t = 0;
        lys.dt_hint = 0;
    }
    lys.l = (uint8_t)l;
    lys.trk = song.sel;
    lys.loaded = 0;
    lys.cook = 0;
    if (l == LAYER_SEQ || l == LAYER_REC) {
        memcpy(tl_open.step, TSEL->step, sizeof tl_open.step);
        motion_snapshot_track(TSEL, &tl_open.mo);
    }
    for (k = 0; k < 4u; k++)
        lys.v[k] = l == LAYER_SEQ ? TSEL->p[P_SLEN + k] : 0;
    if (l == LAYER_EDIT)
        for (k = 0; k < 4u; k++) {
            lys.qid[k] = ly_page(l)->id[k];
            lys.v[4u + k] = ly_page(l)->id[k] == 0xFFu ? 0 : TSEL->p[ly_page(l)->id[k]];
        }
    lys.v[8] = song.g[G_BPM];
    if (l == LAYER_REC)
        lys.v[0] = ui_rec_prefs;
}

static uint32_t layer_gesture(uint32_t now, uint32_t combo)
{
    uint32_t *t0 = &ui.ly_t0, l = ui.ly;
    if (!l)
        return 0;
    if (!layer_allowed()) {
        *t0 |= LY_DEAD;
        ui.lock = 0;
    }
    if (ly_down(l)) {
        if (!(*t0 & (LY_OPEN | LY_DEAD)) &&
            (combo || now - (*t0 & ~15u) >= (uint32_t)HOLD_MS[settings_hold % 4u] * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= LY_OPEN | (combo ? LY_COMBO : 0u);
            layer_opened(l);
        }
        return 0;
    }
    l = *t0 & (LY_OPEN | LY_DEAD) || combo ? 0u : l;
    if (l && lys.dtap) {
        lys.dtap = 0;
        layer_lock(l, now);
        return 0;
    }
    layer_let_go(*t0 & LY_OPEN || combo);
    return l;
}

static int layer_knobs_quiet(void)
{
    if (lys.quiet && fm1_ms - lys.quiet_t >= LY_QUIET_MS)
        lys.quiet = 0;
    return layer_allowed() && (ui.ly || ui.layer || lys.quiet);
}

static void layer_show(void)
{
    uint32_t show = layer_allowed() ? (layer_open() ? layer_open() : kb_layer ? ui.layer : 0u) : 0u;
    if (show != ui.layer) {
        ui.layer = (uint8_t)show;
        ui.force = 1;
    }
}

static void layer_tap(uint32_t l)
{
    uint8_t m = ui.msg_t;
    int acted;
    lys.nv.page = ui.page;
    lys.nv.act = ui.act;
    lys.nv.seq = song.seq_mode;
    memcpy(lys.nv.fam, ui.fam_last, sizeof lys.nv.fam);
    lys.nv.rec = song.rec;
    if (l == LAYER_REC) {
        uint32_t idle = !song.playing && !seq_counting() && transport_req != 1u;
        acted = !rec_tap();
        lys.nv.go = (uint8_t)(idle && transport_req == 1u);
    } else {
        acted = page_tap(LAYERS[l].btn);
    }
    lys.dt_hint = 0;
    (void)m;
    if (!acted && !name_on() && !ui.confirm && !ui.menu && ly_lock(l)) {
        lys.dt_l = (uint8_t)l;
        lys.dt_ms = fm1_ms;
    }
}

static int quick_put_back(void)
{
    uint32_t k;
    int d = 0;
    for (k = 0; k < 4u; k++)
        if (lys.qid[k] != 0xFFu && TSEL->p[lys.qid[k]] != lys.v[4u + k]) {
            TSEL->p[lys.qid[k]] = lys.v[4u + k];
            d = 1;
        }
    return d;
}

static void tools_key(uint32_t p)
{
    const char *m;
    char n[4];
    if (!tl_cell(p))
        return;
    if (!(m = tl_do(TSEL, p)))
        return;
    if (p == TL_COOK && lys.cook < 99u) {
        lys.cook++;
        fmt_int(n, lys.cook);
        ui_say("COOKED ", n);
    } else {
        ui_message(m);
    }
    lys.loaded = 1;
    ui.force = 1;
}

static const uint8_t RL_F[3] = {RP_CLICK, RP_COUNTIN, RP_LEVEL};
static const char *const RL_LABEL[3] = {"CLICK", "COUNT", "LEVEL"};
static const uint8_t RL_ICON[3] = {ICON_TEMPO, ICON_TIME, ICON_LEVEL};
static const char *rl_name(uint32_t r, uint32_t v)
{
    return (r == 0u ? CLICK_N : r == 1u ? COUNTIN_N : CLKLVL_N)[v % 3u];
}
static void rec_set(uint32_t r, uint32_t v)
{
    if (v == rp_get(RL_F[r]))
        return;
    rp_put(RL_F[r], v);
    lys.rp_dirty = 1;
}
static const char W_NOTE[16] = {'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G'};

static void layer_key(uint32_t l, uint32_t k)
{
    uint32_t p = key_place(k);
    if (l == LAYER_SEQ) {
        if (!key_black(k))
            tools_key(p);
    }
}
#if BOARD_SMK37
static void smk_layer_key(uint32_t l, uint32_t k37)
{
    static const uint8_t RATE[8] = {0, 10, 1, 4, 2, 5, 3, 12};
    static const char *const RN[8] = {"1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"};
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char m[24];
    if (l == LAYER_GLO && k37 < 2u) {
        uint32_t other = (smk_ext_down >> (k37 ^ 1u)) & 1u;
        smk_kp = other ? 0u : (uint8_t)(k37 + 1u);
        if (smk_kp || duell_mode_req == DM_LAYER)
            ui_message(smk_kp == 1u ? "KEYS PLAY PART 1" : smk_kp == 2u ? "KEYS PLAY PART 2" : "KEYS PLAY BOTH PARTS");
        else {
            char m[24], nb[6];
            note_name(nb, 48u + smk_split_k37());
            str_cpy(m, "KEYS SPLIT AT ", sizeof m);
            str_cpy(m + str_len(m), nb, sizeof m - str_len(m));
            ui_message(m);
        }
        ui.force = 1;
    } else if (l == LAYER_GLO && k37 >= 24u && k37 < 36u) {
        root_g = (int16_t)(k37 - 24u);
        str_cpy(m, "ROOT ", sizeof m);
        str_cpy(m + 5, NN[k37 - 24u], sizeof m - 5u);
        ui_message(m);
    } else if (l == LAYER_ARP && k37 >= 24u && k37 < 32u) {
        uint32_t pm = smk_kp ? 1u << (smk_kp - 1u) : 3u, p;
        for (p = 0; p < 2u; p++)
            if ((pm >> p) & 1u) {
                trk[p].p[P_ARATE] = (int16_t)RATE[k37 - 24u];
                motion_capture(&trk[p], P_ARATE, trk[p].p[P_ARATE]);
            }
        str_cpy(m, "ARP RATE ", sizeof m);
        str_cpy(m + 9, RN[k37 - 24u], sizeof m - 9u);
        ui_message(m);
        ui.force = 1;
    }
}
#endif
static void layer_keys(uint32_t keys)
{
    uint32_t k, l = layer_open() ? layer_open() : ui.layer ? ui.layer : 0u;
#if BOARD_SMK37
    uint32_t e = smk_lay_ext;
    smk_lay_ext &= ~e;
    if (!l)
        l = ui.ly;
    for (k = 0; k < 10u; k++)
        if ((e >> k) & 1u)
            smk_layer_key(l, k < 5u ? k : k + 27u);
    for (k = 0; keys && k < 27u; k++)
        if ((keys >> k) & 1u) {
            if (l == LAYER_GLO || l == LAYER_ARP)
                smk_layer_key(l, k + SMK_KEY_F3);
            else
                layer_key(l, k);
        }
    return;
#endif
    for (k = 0; keys && k < 27u; k++)
        if ((keys >> k) & 1u)
            layer_key(l, k);
}

static int layer_quick_reset(uint32_t l, uint32_t k)
{
    uint32_t dn = (fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u, up = (fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u;
    uint8_t pg = ui.page;
    int r;
    if (kr_on[k]) {
        if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
            kr_t[k] = fm1_ms;
            return 1;
        }
        kr_on[k] = 0;
    }
    if (l == LAYER_MACRO && dn && !up) {
        mac_reset(mac_pick(4u + (k & 3u)));
        oct_mod = 1;
        kr_on[k] = 1;
        kr_t[k] = fm1_ms;
        return 1;
    }
    if (ly_q(l) > 3u || !dn || up)
        return 0;
    ui.page = (uint8_t)page_first(LAYERS[l].fam);
    page_over = ly_page(l);
    r = knob_reset(k);
    page_over = 0;
    ui.page = pg;
    if (!r)
        return 0;
    oct_mod = 1;
    kr_on[k] = 1;
    kr_t[k] = fm1_ms;
    return 1;
}
static void rec_clear_ask(void);
static void layer_knob(uint32_t k, int32_t s)
{
    uint32_t l = layer_open();
    if (l && off_layer(l)) {
        if (kr_on[k]) {
            if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
                kr_t[k] = fm1_ms;
                return;
            }
            kr_on[k] = 0;
        }
        layer_let_go(1);
        off_knob(k, s);
        return;
    }
    if (l && layer_quick_reset(l, k))
        return;
    if (l == LAYER_REC) {
        if (k < 3u) {
#if !SMK_SCREEN
            rec_set(k, (uint32_t)clamp((int32_t)rp_get(RL_F[k]) + s, 0, 2));
#endif
        } else if (s)
            rec_clear_ask();
    } else if (l == LAYER_GLO) {
        glo_knob(k, s);
    } else if (l == LAYER_MACRO) {
        mac_knob(mac_pick(4u + (k & 3u)), EN_K1 + (k & 3u), s);
    } else if (l) {
        uint8_t pg = ui.page;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        edit_param(k, s);
        page_over = 0;
        ui.page = pg;
    }
}

static void glo_knob(uint32_t k, int32_t s)
{
    track_t *t = &trk[k & 1u];
    uint32_t id = (k >> 1) & 1u ? P_PAN : P_LEVEL;
    int16_t *vp = &t->p[id];
    if (id == P_PAN && duell_mode_req == DM_SPLIT)
        return;
#if SMK_SCREEN
    if (id == P_LEVEL)
        return;
#endif
    *vp = (int16_t)clamp(*vp + accel(EN_K1 + k, s, TP[id].max - TP[id].min), TP[id].min, TP[id].max);
    motion_capture(t, id, *vp);
    ml_knob(t, id);
}
static int layer_glo_held(void) { return ui.ly == LAYER_GLO && ly_down(LAYER_GLO) && layer_allowed(); }
static int layer_glo_oct(uint32_t b)
{
    uint32_t k = b == B_OCTUP;
    int16_t m;
    if (ui.ly != LAYER_GLO || !ly_down(LAYER_GLO) || !layer_allowed())
        return 0;
    if (!(ui.ly_t0 & (LY_OPEN | LY_DEAD))) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(LAYER_GLO);
    } else {
        ui.ly_t0 |= LY_COMBO;
    }
    m = (int16_t)!trk[k].p[P_MUTE];
    ml_knob(&trk[k], P_MUTE);
    trk[k].p[P_MUTE] = m;
    ui_say(k ? "PART 2: " : "PART 1: ", m ? "MUTE" : "UNMUTE");
    ui.force = 1;
    return 1;
}

static int layer_play(void)
{
    return 0;
}

static void layer_oct_open(uint32_t pressed)
{
    uint32_t l = ui.ly, oct = 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if ((pressed & oct) && l && !(ui.ly_t0 & (LY_OPEN | LY_DEAD)) && layer_held() &&
        LAYERS[l].kind == LK_SET) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(l);
    }
}

static uint32_t layer_oct(uint32_t pressed, uint32_t oct)
{
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP], k, mine;
    if (layer_set_open())
        lys.oct |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    mine = oct & lys.oct;
    if ((mine & 1u) && !oct_mod) {
        if (lys.l == LAYER_EDIT) {
            if (quick_put_back())
                ui_message("VALUES PUT BACK");
        } else if (lys.l == LAYER_SEQ || lys.l == LAYER_REC) {
            track_t *t = &trk[lys.trk % NTRK];
            {
                if (lys.loaded) {
                    tl_undo_take(t);
                    memcpy(t->step, tl_open.step, sizeof t->step);
                    if (motion_replace_track(t, &tl_open.mo))
                        motion_full = 1;
                }
                if (lys.l == LAYER_REC) {
                    lys.rp_dirty |= (uint8_t)(ui_rec_prefs != (uint8_t)lys.v[0]);
                    ui_rec_prefs = (uint8_t)lys.v[0];
                    rp_apply();
                } else {
                    for (k = 0; k < 4u; k++)
                        t->p[P_SLEN + k] = lys.v[k];
                }
                lys.loaded = 0;
                lys.cook = 0;
                ui_message(lys.l == LAYER_REC ? "REC PUT BACK" : "SEQUENCE PUT BACK");
            }
        }
    }
    lys.oct &= (uint8_t)(((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1);
    return oct & ~mine;
}

static int glo_sounding(uint32_t t) { return !trk[t].p[P_MUTE]; }
static int rec_clearable(void) { return !seq_is_empty(TSEL) || motion_count(TSEL) != 0u; }
static void rec_clear_ask(void)
{
    if (!rec_clearable()) {
        ui_message("NOTHING TO CLEAR");
        return;
    }
    lys.loaded = 1;
    confirm_open(CF_CLEAR_SEQ, song.sel);
}
static uint32_t layer_leds(uint32_t *br)
{
    uint32_t k, m = 0, n = 0, l = ui.layer;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), b = (uint32_t)key_black(k), on = 0, can = 0;
        if (l == LAYER_SEQ) {
            can = !b && tl_cell(p);
        }
        m |= on << k;
        n |= (can & !on) << k;
    }
    if (br)
        *br = n;
    return m;
}

#define LC_X(c) (6 + 58 * (int32_t)(c))
#define LC_W 54
#define LC_H 42
enum { LS_OFF, LS_SEL, LS_HELD, LS_WAIT, LS_DIM, LS_MUTE };

static uint16_t lc_fill(uint32_t st, uint16_t *ink)
{
    *ink = st == LS_DIM ? T_DIM : T_TEXT;
    if (st == LS_MUTE) {
        *ink = T_INK;
        return T_KEY;
    }
    if (st == LS_HELD) {
        *ink = T_BG;
        return T_ACCENT;
    }
    if (st == LS_SEL || st == LS_WAIT) {
        *ink = T_INK;
        return T_THEME;
    }
    return T_BG;
}
static uint16_t lc_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill)
{
    { CV_HL(x, y, w, h); cv_rrect(x, y, w, h, 4, fill, T_BG); }
    return fill;
}
#include "ui_boxes.c"
#define GC_W 88
#define GC_X(k) (6 + 140 * (int32_t)(k))
#define GM_X 98
#define GM_W 44
#define GM_Y 4
#define GM_H 92
#define GM_BY 9
#define GM_BH 76
#define GM_U0 112
#define GM_UHOT 224
#define GM_UCLIP 237
#define GM_CLIP_A 29205
#define GM_HOLD_MS 1200u
#define GM_LAMP_MS 1500u
static struct {
    int32_t lvl[NSHOWN], hold[NSHOWN];
    uint32_t hold_t[NSHOWN], clip_t[NSHOWN], t;
    uint32_t sig;
    uint8_t seen;
} gm;
static int32_t gm_units(int32_t a)
{
    static const uint8_t F[16] = {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15};
    int32_t lg = 0;
    if (a < 16)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    return lg * 16 + (int32_t)F[((a << 4) >> lg) & 15];
}
static int32_t gm_px(int32_t u16)
{
    return clamp((u16 / 16 - GM_U0) * GM_BH / 128, 0, GM_BH);
}
static void glo_meter_step(void)
{
    uint32_t k, now = fm1_ms, dt = now - gm.t;
    gm.t = now;
    if (!gm.seen || dt > 200u)
        dt = 33u;
    meter_on = 255;
    for (k = 0; k < NSHOWN; k++) {
        int32_t a = trk[k].peak, u;
        trk[k].peak = 0;
        if (duell_mode_req == DM_SPLIT) {
            int32_t b;
            fm1_irq_off();
            b = meter_bus[k];
            meter_bus[k] = 0;
            fm1_irq_on();
            a = a > b ? a : b;
        }
        if (!glo_sounding(k))
            a = 0;
        u = gm_units(a) * 16;
        gm.lvl[k] = u > gm.lvl[k] ? u : gm.lvl[k] - (int32_t)(dt * 3u >> 1);
        if (gm.lvl[k] < 0)
            gm.lvl[k] = 0;
        if (u >= gm.hold[k]) {
            gm.hold[k] = u;
            gm.hold_t[k] = now;
        } else if (now - gm.hold_t[k] > GM_HOLD_MS) {
            gm.hold[k] -= (int32_t)(dt * 3u >> 1);
            if (gm.hold[k] < gm.lvl[k])
                gm.hold[k] = gm.lvl[k];
        }
        if (a >= GM_CLIP_A)
            gm.clip_t[k] = now | 1u;
        if (gm.clip_t[k] && now - gm.clip_t[k] > GM_LAMP_MS)
            gm.clip_t[k] = 0;
    }
    gm.seen = 1;
}
static uint16_t gm_zone(int32_t u16, uint32_t k)
{
    uint16_t c = u16 / 16 >= GM_UCLIP ? T_REC : u16 / 16 >= GM_UHOT ? T_ACCENT : T_PTHEME(k);
    return c != T_PTHEME(k) && ux_cr(c, T_PTHEME(k)) < 160u ? T_TEXT : c;
}
static void glo_meters(void)
{
    static const int8_t DB[5] = {0, -12, -24, -36, -48};
    static const char *const DBN[5] = {"0", "-12", "-24", "-36", "-48"};
    uint32_t k, i;
    uint32_t sig = 0x6D5u;
    int32_t px[NSHOWN], hp[NSHOWN];
    for (k = 0; k < NSHOWN; k++) {
        px[k] = gm_px(gm.lvl[k]);
        hp[k] = gm_px(gm.hold[k]);
        sig = (sig * 33u + (uint32_t)px[k]) * 33u + (uint32_t)hp[k];
        sig = sig * 33u + (gm.clip_t[k] != 0u) + (uint32_t)gm_zone(gm.hold[k], k) * 7u + glo_sounding(k) * 3u;
    }
    sig += ux.gen * 4099u + (uint32_t)T_BG * 131u;
    if (!ui.force && sig == gm.sig)
        return;
    gm.sig = sig;
    cv_begin(GM_W, GM_H, T_BG);
    cv_bg = T_BG;
    for (i = 0; i < 5u; i++) {
        int32_t y = GM_BY + GM_BH - (DB[i] + 48) * GM_BH / 48;
        cv_text_in(12, y - AF_S_CAP_Y - AF_S_CAP_H / 2, 20, &AF_S, DBN[i], T_MID, T_BG);
    }
    for (k = 0; k < NSHOWN; k++) {
        int32_t x = k ? GM_W - 12 : 0, yb = GM_BY + GM_BH, z1 = GM_BH * (GM_UHOT - GM_U0) / 128, z2 = GM_BH * (GM_UCLIP - GM_U0) / 128, n;
        { CV_HL(x, GM_BY, 12, GM_BH); cv_rect(x, GM_BY, 12, GM_BH, T_RAISE);            }
        n = px[k] < z1 ? px[k] : z1;
        if (n > 0)
            { CV_HL(x, yb - n, 12, n); cv_rect(x, yb - n, 12, n, glo_sounding(k) ? T_PTHEME(k) : T_DIM); }
        if (px[k] > z1)
            cv_rect(x, yb - (px[k] < z2 ? px[k] : z2), 12, (px[k] < z2 ? px[k] : z2) - z1, gm_zone(GM_UHOT * 16, k));
        if (px[k] > z2)
            cv_rect(x, yb - px[k], 12, px[k] - z2, gm_zone(GM_UCLIP * 16, k));
        cv_rect(x, yb - z1, 12, 1, T_BG);
        cv_rect(x, yb - z2, 12, 1, T_BG);
        if (hp[k] > 0)
            cv_rect(x, yb - hp[k] - (hp[k] < GM_BH ? 1 : 0), 12, 2, gm_zone(gm.hold[k], k) == T_PTHEME(k) ? T_TEXT : gm_zone(gm.hold[k], k));
        cv_rect(x, GM_BY - 1, 12, 1, T_BG);
        cv_rect(x, 0, 12, 6, gm.clip_t[k] ? gm_zone(GM_UCLIP * 16, k) : T_RAISE);
    }
    cv_blit(GM_X, Y_GRAPH + GM_Y);
}
static void glo_mute_cards(void)
{
    uint32_t e;
    for (e = 0; e < NSHOWN; e++) {
        uint32_t mu = trk[e].p[P_MUTE] != 0, kc = e ? KC_OCTUP : KC_OCTDN;
        int32_t x = UT_T4_X0 + UT_T4_DX * (int32_t)e, y = UT_T4_MUTE_Y - Y_GRAPH, kx;
        uint16_t fill = mu ? T_PTHEME(e) : T_BG, ink = mu ? T_INK : T_TEXT, grey = mu ? T_INK : ux_mix(T_BASE_P1, T_TEXT, UT_GREY_PCT);
        char lb[8] = "MUTE 1";
        lb[5] = (char)('1' + e);
        { CV_HL(x, y, UT_T4_W, UT_T4_MUTE_H); cv_rrect(x, y, UT_T4_W, UT_T4_MUTE_H, UT_T4_R, fill, T_BG); }
        cv_text_on(x + UT_T4_PAD, y + UT_TY(S, UT_T4_LBL_BASE), &AF_S, lb, grey, fill);
        kx = cv_text_on(x + UT_T4_PAD, y + UT_TY(M, UT_T4_HOLD_BASE), &AF_M, "Hold", ink, fill) + UT_T4_KEY_GAP;
        cv_keycap(kx, y + UT_T4_HOLD_BASE - KC_H + 2, KC_GLO, T_KEY, T_KINK, fill);
        kx = cv_text_on(x + UT_T4_PAD, y + UT_TY(M, UT_T4_PRESS_BASE), &AF_M, "and press", ink, fill) + UT_T4_KEY_GAP;
        cv_keycap(kx, y + UT_T4_PRESS_BASE - KC_H + 2, kc, T_KEY, T_KINK, fill);
    }
}
static void glo_meters7(void)
{
    uint32_t k;
    uint32_t sig = 0x7D5u;
    int32_t px[NSHOWN], hp[NSHOWN];
    for (k = 0; k < NSHOWN; k++) {
        px[k] = gm_px(gm.lvl[k]) * UT_T4_METER_H / GM_BH;
        hp[k] = gm_px(gm.hold[k]) * UT_T4_METER_H / GM_BH;
        sig = (sig * 33u + (uint32_t)px[k]) * 33u + (uint32_t)hp[k] + glo_sounding(k) * 3u + (uint32_t)trk[k].p[P_MUTE] * 5u;
    }
    sig += ux.gen * 4099u;
    if (!ui.force && sig == gm.sig)
        return;
    gm.sig = sig;
    for (k = 0; k < NSHOWN; k++) {
        uint16_t under = trk[k].p[P_MUTE] ? T_PTHEME(k) : T_BG, track = trk[k].p[P_MUTE] ? T_RAISE : ux_mix(T_BASE_P1, T_TEXT, UT_T4_TRACK_PCT);
        cv_begin(UT_T4_METER_W, UT_T4_METER_H, under);
        cv_rrect(0, 0, UT_T4_METER_W, UT_T4_METER_H, UT_T4_METER_R, track, under);
        if (px[k] > 0)
            cv_rrect(0, UT_T4_METER_H - px[k], UT_T4_METER_W, px[k], px[k] < 2 * UT_T4_METER_R ? px[k] / 2 : UT_T4_METER_R, glo_sounding(k) ? T_PTHEME(k) : T_DIM, track);
        if (hp[k] > 0)
            cv_rect(0, UT_T4_METER_H - 1 - hp[k], UT_T4_METER_W, 2, T_TEXT);
        cv_blit((uint32_t)(UT_T4_X0 + UT_T4_DX * (int32_t)k + UT_T4_METER_X), (uint32_t)(UT_T4_MUTE_Y + UT_T4_METER_Y));
    }
}
static void layer_glo(void)
{
    uint32_t e;
    for (e = 0; e < NSHOWN; e++) {
        uint32_t mu = trk[e].p[P_MUTE] != 0, kc = e ? KC_OCTUP : KC_OCTDN;
        int32_t x = GC_X(e), y = 4 + 112 - KC_H - 6;
        uint16_t fill = mu ? T_PTHEME(e) : T_BG;
        fill = lc_box(x, 4, GC_W, 112, fill);
        cv_part(x + 8, 4 + HALF_UP(112 - 20), 20, e, !mu, fill);
        GFX_HOOK_ALIGN(0, 4, 0, 4 + 112, AL_V, "glo cell word centred up/down");
        cv_text_on(x + 32, 4 + CAP_IN(M, 112), &AF_M, "MUTE", mu ? T_INK : T_MID, fill);
        if (ui.layer == LAYER_GLO) {
            GFX_HOOK_ALIGN(x, 0, x + GC_W, 0, AL_H, "glo cell key centred across");
            cv_keycap(x + HALF_UP(GC_W - kc_w(kc)), y, kc, T_KEY, T_KINK, fill);
        } else {
            int32_t w = kc_w(KC_GLO) + 4 + text_w(&AF_S, "+") + 4 + kc_w(kc), kx = x + HALF_UP(GC_W - w);
            kx = cv_keycap(kx, y, KC_GLO, T_KEY, T_KINK, fill) + 4;
            GFX_HOOK_ALIGN(0, y, 0, y + KC_H, AL_V | AL_PASS, "glo cell + on its keycaps' line");
            kx = cv_text_on(kx, y - 1, &AF_S, "+", mu ? T_INK : T_MID, fill) + 4;
            cv_keycap(kx, y, kc, T_KEY, T_KINK, fill);
        }
    }
}
static const char *const LQ_NAME[4][2] = {{"MULTI FILTER", "AMP"}, {"LFO 1", "LFO 2"}, {"AMP ENV", "FILTER ENV"}, {"ARP", 0}};
static const uint8_t LQ_SPLIT[4] = {3, 2, 2, 4};
static void layer_quick(uint32_t q, int32_t y, int32_t h)
{
    uint32_t g, split = LQ_SPLIT[q];
    const char *const *nm = LQ_NAME[q];
    static const char *const TWO[2] = {"MULTI FILTER", "TWIN FILTER"};
    if (q == 0u && ly_two()) {
        nm = TWO;
        split = 2;
    }
    if (grid_on == 1) {
        uint32_t ng = nm[1] ? 2u : 1u;
        for (g = 0; g < ng; g++) {
            uint32_t k0 = g ? split : 0u, k1 = g ? 4u : split, k;
            int32_t base = ng == 1u ? 46 : g ? 63 : 31, x = 9;
            const aafont_t *f = &AF_L;
            for (k = k0; k < k1; k++, x += AF_S_CAP_H + 2) {
                char dg[2] = {(char)('1' + k), 0};
                int32_t dy = base - 13;
                cv_rrect(x, dy, AF_S_CAP_H, AF_S_CAP_H, AF_S_CAP_H / 2, T_MID, T_BG);
                cv_text_in(x, dy + HALF_UP(AF_S_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_S_CAP_H, &AF_DOT, dg, T_BG, T_MID);
            }
            x += 6;
            if (x + text_w(f, nm[g]) > 232)
                f = &AF_M;
            cv_text_on(x, f == &AF_L ? UT_TY(L, base) : UT_TY(M, base), f, nm[g], T_TEXT, T_BG);
        }
        (void)y;
        (void)h;
        return;
    }
    for (g = 0; g < 2u && nm[g]; g++) {
        int32_t x0 = CARD_X(g ? split : 0u) + 3, x1 = CARD_X((g ? 4u : split) - 1u) + CARD_W - 3;
        uint16_t ink, fill = lc_box(x0, y, x1 - x0, h, lc_fill(LS_OFF, &ink));
        GFX_HOOK_ALIGN(x0, y, x1, y + h, AL_HV, "quick layer group name centred");
        cv_text_in(x0, y + CAP_IN(M, h), x1 - x0, &AF_M, nm[g], ink, fill);
    }
}
static const char *const TL_NAME[TL_N] = {"CLEAR", "REVERSE", "SHIFT <", "SHIFT >", "RANDOM", "COOK", "TRANS +", "TRANS -"};
#define TL_BIG ((1u << TL_CLEAR) | (1u << TL_COOK))
static void layer_seq(void)
{
    box_t b[8];
    uint32_t p;
    for (p = 0; p < 8u; p++) {
        b[p].name = p < TL_N ? TL_NAME[p] : "";
        b[p].key = W_NOTE[p];
        b[p].big = (uint8_t)((TL_BIG >> p) & 1u);
        b[p].state = LS_OFF;
    }
    box_grid(UT_BOX_QS_Y0, 2u, 4u, UT_BOX_QS_DY, UT_BOX_QS_H, b);
}

static void glo_cards(void)
{
    char val[PV_LEN];
    const char *unit;
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        uint32_t k = c & 1u, id = (c >> 1) & 1u ? P_PAN : P_LEVEL;
        if ((id == P_PAN && duell_mode_req == DM_SPLIT) || (SMK_SCREEN && id == P_LEVEL)) {
            draw_column_hide(c);
            continue;
        }
        param_format(&TP[id], trk[k].p[id], val, &unit);
        if (id == P_PAN) {
            unit = "";
            card_ctr_next = 1;
        }
        draw_column(c, id == P_PAN ? (k ? "PAN 2" : "PAN 1") : (k ? "LEVEL 2" : "LEVEL 1"), val, unit, glo_sounding(k) ? T_PTHEME(k) : T_DIM,
                    RATIO(&TP[id], trk[k].p[id]), id == P_PAN ? ICON_AUTO : trk_icon(k, 1));
    }
}
static void layer_cards(uint32_t l)
{
    uint32_t c;
    if (l == LAYER_GLO) {
        glo_cards();
    } else if (l == LAYER_REC) {
        for (c = 0; c < 3u; c++) {
            uint32_t v = rp_get(RL_F[c]);
#if SMK_SCREEN
            (void)v;
            draw_column_hide(c);
            continue;
#endif
            cell_seg_n = 3;
            cell_seg_i = (uint8_t)(v % 3u);
            draw_column(c, RL_LABEL[c], rl_name(c, v), "", VAL(c), -1, RL_ICON[c]);
        }
        cell_seg_n = cell_seg_i = 0;
        draw_column(3, "CLEAR", rec_clearable() ? "TURN TO CLEAR" : "NO SEQUENCE", "", rec_clearable() ? VAL(3u) : T_DIM, -1, ICON_NONE);
    } else if (l == LAYER_MACRO) {
        for (c = 0; c < 4u; c++)
            mac_card(c, mac_pick(4u + c));
    } else {
        uint8_t pg = ui.page;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        draw_columns();
        page_over = 0;
        ui.page = pg;
    }
}

static void draw_layer(void)
{
    uint32_t l = ui.layer ? ui.layer % LAYER_N : LAYER_GLO, sig = l * 7919u + ux.gen * 977u;
    if (off_layer(l) && grid_on == 13) {
        if (ui.force || sig != ui.layer_sig) {
            ui.layer_sig = sig;
            graph_off(off_layer(l));
        }
        return;
    }
    layer_cards(l);
    sig += vals_hash(TSEL) * 2246822519u;
    if (l == LAYER_GLO)
        sig += (uint32_t)(trk[0].p[P_MUTE] | trk[1].p[P_MUTE] << 1) * 131u + (duell_mode_req == DM_SPLIT) * 977u;
    else if (l == LAYER_REC)
        sig += (uint32_t)ui_rec_prefs * 31u + (uint32_t)rec_clearable() * 5u + song.sel * 977u;
    else if (l == LAYER_SEQ)
        sig += song.sel * 977u;
    else if (l == LAYER_MACRO)
        sig += mac_sig() + song.sel * 977u + (uint32_t)morph.target * 31u + morph_fader_of(song.sel) * 7u + (uint32_t)(uint8_t)perf_space * 131u + (uint32_t)(uint8_t)perf_filt * 8191u;
    else if (l == LAYER_EDIT)
        sig += (TSEL->eng_req % NENGINES) * 31u + song.sel * 977u + (uint32_t)ly_page(l)->id[2] * 4099u + (uint32_t)ly_page(l)->id[3] * 65537u;
    if ((l == LAYER_REC || l == LAYER_MACRO) && grid_on == 14)
        return;
    if (ui.force || sig != ui.layer_sig) {
        ui.layer_sig = sig;
        CV_BANDS(240, H_GRAPH, T_BG) {
            cv_bg = T_BG;
            if (l == LAYER_GLO && grid_on == 7)
                glo_mute_cards();
            else if (l == LAYER_GLO)
                layer_glo();
            else if (l == LAYER_SEQ)
                layer_seq();
            else if (l == LAYER_REC || l == LAYER_MACRO)
                ;
            else
                layer_quick(ly_q(l), 4, 112);
            cv_blit(0, Y_GRAPH + (uint32_t)cv_by);
        }
        if (l == LAYER_GLO)
            gm.sig = 0;
    }
    if (l == LAYER_GLO) {
        glo_meter_step();
        if (grid_on == 7)
            glo_meters7();
        else
            glo_meters();
    }
}

#include "ui_perform.c"
#include "ui_guide.c"
#include "ui_speak.c"

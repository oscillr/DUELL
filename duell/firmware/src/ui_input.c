/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "ui_name.c"
static uint8_t led_pos[41];

#if BOARD_SMK37
static void smk_leds(const uint8_t *lit, int playing);
static uint32_t smk_buttons(uint32_t pressed);
static void smk_ui_poll(void);
static void led_pos_init(void)
{
    uint32_t id;
    for (id = 0; id < 41u; id++)
        led_pos[id] = id < SMK_NLED ? (uint8_t)id : 0xFFu;
}
#else
static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}
#endif

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}

#define LED_PLAY_GREEN ((8u << 3) | 1u)
static void led_clear(uint8_t *nl, uint32_t id)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF)
        nl[q >> 3] &= (uint8_t)~(1u << (q & 7u));
}

static const uint8_t FAM_BTN[FAM_COUNT] = {B_HOME, B_ENV, B_LFO, B_FX, B_SCL, B_EDIT, B_GLO, B_SAVE,
                                           B_ARP, B_SEQ, B_HOME};

static uint32_t cur_fam(void) { return cur_page()->fam; }

static int layer_set_open(void);
static int ly_keys(uint32_t l);
static void glo_knob(uint32_t k, int32_t s);
#define OCT_BREATH 4u
#define OCT_BREATH_DN 8u
static uint32_t oct_leds(void)
{
    if (name_on() && !ui.confirm && !ui.menu)
        return 1u | OCT_BREATH;
    if (layer_set_open())
        return 1u;
    if (ui.menu && !ui.confirm)
        return ui.menu == 6u ? OCT_BREATH : 1u | (ui.menu == 1u && !menu_valued(ui.menu_sel) ? OCT_BREATH : 0u);
    if (ui.confirm || act_cols())
        return 1u | (ui.confirm || act_ready() ? OCT_BREATH : 0u);
    return (song.octave < 0 ? 1u : 0u) | (song.octave > 0 ? 2u : 0u);
}

static uint32_t arp_led(void)
{
    uint32_t k, on = 0, b = beat_samples();
    for (k = 0; k < NPART; k++)
        on |= arp_mode(&trk[k]) && trk[k].nheld;
    return !on ? 2u : beat_pos < (beat_n ? b / 6u : b / 2u);
}

static uint32_t midi_leds(const track_t *t)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!midi_owners[trk_index(t)])
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;
        seen[note >> 5] |= 1u << (note & 31u);
        m |= (uint32_t)midi_note_held(t, note) << k;
    }
    return m;
}

static uint32_t play_leds(void)
{
    const track_t *t = TSEL;
    uint8_t s[4 + 4];
    uint32_t n = t->seq_n < 4u ? t->seq_n : 4u, i, k, note, used = 0, m = 0, hit;
    for (i = 0; i < n; i++)
        s[i] = t->seq_notes[i];
    if (t->arp_note)
        s[n++] = t->arp_note;
    for (i = 0; i < 3u; i++)
        if (t->arp_ch[i])
            s[n++] = t->arp_ch[i];
    for (k = 0; n && k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0, hit = 0; i < n; i++)
            if (s[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                hit = 1;
            }
        m |= hit << k;
    }
    return m | midi_leds(t);
}

static uint32_t step_leds(void)
{
    const track_t *t = TSEL;
    const step_t *st;
    uint32_t i, k, note, used = 0, m = 0;
    if (ui.menu || ui.confirm || !song.seq_mode || cur_page()->graph != GR_ROLL || song.playing ||
        ui.cursor >= NSTEP)
        return 0;
    st = &t->step[ui.cursor];
    if (!st->n || st->time == ST_REST)
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0; i < st->n && i < 4u; i++)
            if ((uint32_t)clamp((int32_t)st->note[i] + t->p[P_TRANS], 0, 127) == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                m |= 1u << k;
            }
    }
    return m;
}

static int perf_leds_on(void) { return ui.perf && !ui.layer && !ui.menu && !ui.confirm && !name_on(); }
static int keys_own(void)
{
    return (name_on() && !ui.menu) || ly_keys(ui.layer) || perf_leds_on();
}

static uint32_t scale_leds(uint32_t *root)
{
    const track_t *t = TSEL;
    uint32_t k, m = 0, r = 0, mask = scale_mask(t);
    int32_t pc;
    *root = 0;
    if ((ui_rec_prefs & (PREF_SCALE_LEDS_OFF >> 8)) || (mask & 0xFFFu) == 0xFFFu)
        return 0;
    for (k = 0; k < 27u; k++) {
        pc = 53 + (int32_t)k + t->p[P_TRANS];
        pc = ((pc - root_of(t)) % 12 + 12) % 12;
        m |= ((mask >> pc) & 1u) << k;
        r |= (uint32_t)(pc == 0) << k;
    }
    *root = r & m;
    return m;
}

static uint32_t song_leds(void);
#define IDLE_LEDS_MS 60000u
static int idle_leds(void)
{
    int due = (ui_idle & 1u) && !(ui_prefs & PREF_ANIM_OFF) && !song.playing && !seq_counting() &&
              !song.rec && !transport_req && !ui.layer && !ui.lock && !ui.menu && !ui.confirm && !ui.uboot && !name_on() &&
              !(fm1_in.notes | fm1_in.buttons) && !panel_moved && !play_leds() && fm1_ms - scrn.idle >= IDLE_LEDS_MS;
    if (!due) {
        if (fm1_led_idle_on())
            fm1_led_anim_stop();
        return 0;
    }
    if (!fm1_led_anim_on())
        fm1_led_idle_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
    return fm1_led_idle_on();
}
static uint32_t chord_leds(void)
{
    const track_t *t = TSEL;
    uint32_t set[4], k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!chord_sounding(set))
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;
        seen[note >> 5] |= 1u << (note & 31u);
        m |= ((set[note >> 5] >> (note & 31u)) & 1u) << k;
    }
    return m;
}
static uint32_t key_leds(uint32_t *br)
{
    uint32_t c;
    if (br)
        *br = 0;
    c = name_on() && !ui.menu ? name_leds() : ly_keys(ui.layer) ? layer_leds(br) :
        perf_leds_on() ? perf_key_leds(0) : (fm1_in.notes & ~kb_layer & ~kb_perf) | play_leds() | step_leds() | chord_leds();
    return c;
}

enum { KL_OUT, KL_SCL, KL_ROOT, KL_TOP, KL_LOW };
static const uint8_t KEY_LV[LEDS_COUNT][5] = {
    {0u, 50u, 240u, 240u, 168u},
    {30u, 168u, 240u, 60u, 0u},
    {0u, 60u, 240u, 240u, 168u},
    {0u, 40u, 120u, 120u, 84u},
};
static int rec_is_hold(void);
static int hold_any(void);
static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, own[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint8_t nm[FM1_NCOL] = {0}, sh[FM1_NCOL] = {0}, sl[FM1_NCOL] = {0}, so[FM1_NCOL] = {0};
    uint8_t pm[FM1_NCOL] = {0}, rl[FM1_NCOL] = {0}, pk[FM1_NCOL] = {0}, nt[FM1_NCOL] = {0};
    uint32_t k, c, br, sc, sr = 0, pmid = 0;
    uint32_t fam = cur_fam(), mode = settings_leds < LEDS_COUNT ? settings_leds : LEDS_DIM;
    const uint8_t *kv = KEY_LV[mode];
    int keys_map = keys_own();
    static uint8_t ready;
    if (idle_leds() || fm1_led_anim_on())
        return;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    if (!ui.layer || FAM_BTN[fam] != layer_btn())
        led_put(nl, panel.btn[FAM_BTN[fam]], 1);
    if ((k = arp_led()) != 2u && (!ui.layer || layer_btn() != B_ARP))
        led_put(nl, panel.btn[B_ARP], FAM_BTN[fam] == B_ARP ? !k : (int)k);
    if (ui.layer)
        led_put(nb, panel.btn[layer_btn()], 1);
    if (rec_is_hold())
        led_put(nl, panel.btn[B_REC], hold_any());
    else
        led_put(nl, panel.btn[B_REC], song.rec != 0u && ui.layer != LAYER_REC);
    k = oct_leds();
    led_put(nl, panel.btn[B_OCTDN], (int)(k & 1u));
    led_put(nl, panel.btn[B_OCTUP], (int)((k >> 1) & 1u));
    led_put(nb, panel.btn[B_OCTUP], (int)(k & OCT_BREATH));
    led_put(nb, panel.btn[B_OCTDN], (k & OCT_BREATH_DN) != 0u);
    c = key_leds(&br);
    sc = keys_map ? 0u : scale_leds(&sr);
    if (perf_leds_on())
        (void)perf_key_leds(&pmid);
    for (k = 0; k < 27u && !BOARD_SMK37; k++) {
        uint32_t in = (sc >> k) & 1u, rt = (sr >> k) & 1u, idle = !((c >> k) & 1u);
        led_put(keys_map ? own : pk, 14u + k, (int)((c >> k) & 1u));
        led_put(nd, 14u + k, !keys_map && !sc);
        led_put(nb, 14u + k, (int)((br >> k) & 1u));
        led_put(pm, 14u + k, (int)((pmid >> k) & 1u));
        if (!sc)
            continue;
        led_put(sh, 14u + k, in && !rt && idle);
        led_put(rl, 14u + k, rt && idle);
        led_put(kv[KL_OUT] ? sl : so, 14u + k, !in && idle && offscale_g == OS_PLAY);
    }
    for (k = 0; k < NB; k++)
        led_put(nd, panel.btn[k], 1);
    led_clear(nd, panel.btn[B_PLAY]);
    for (c = 0; c < FM1_NCOL; c++) {
        if (mode == LEDS_INV)
            nl[c] = (uint8_t)(nd[c] & ~(nl[c] | pk[c]));
        if (mode == LEDS_DIM) {
            nm[c] = nd[c];
            nd[c] = 0;
        } else if (mode != LEDS_DIM_LO) {
            nd[c] = 0;
        }
        nm[c] &= (uint8_t)~(nb[c] | own[c]);
        nl[c] |= own[c];
        nt[c] = (uint8_t)(pk[c] & ~nb[c]);
        nd[c] |= so[c];
        sh[c] |= (uint8_t)(pm[c] & ~nl[c]);
        nd[c] &= (uint8_t)~nt[c];
        nm[c] &= (uint8_t)~nt[c];
        nl[c] &= (uint8_t)~nb[c];
        nd[c] &= (uint8_t)~nb[c];
    }
#if BOARD_SMK37
    led_clear(nl, panel.btn[B_PLAY]);
    if (oct_leds() & OCT_BREATH)
        led_put(nl, panel.btn[B_OCTUP], (int)((fm1_ms >> 8) & 1u));
    smk_leds(nl, song.playing || (seq_counting() && cin_pos < click_beat_len() / 4u));
    (void)nb; (void)nd; (void)nm; (void)sh; (void)sl; (void)rl; (void)nt;
    return;
#endif
    if (song.playing || (seq_counting() && cin_pos < click_beat_len() / 4u))
        led_put(nl, panel.btn[B_PLAY], 1);
    else if (!seq_counting())
        nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
    fm1_led_dim_level(mode == LEDS_DIM_LO);
    {
        uint32_t b = beat_samples(), ms = b * 1000u / (uint32_t)FS, ph = b ? (uint32_t)beat_pos * 65536u / b : 0u;
        if (arp_led() != 2u || song.playing || seq_counting())
            fm1_led_pulse(ms, ph > 65535u ? 65535u : ph);
        else
            fm1_led_pulse(0u, 0xFFFFFFFFu);
    }
    fm1_led_key_levels(kv[KL_OUT], kv[KL_SCL], kv[KL_ROOT], kv[KL_TOP], kv[KL_LOW]);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = nb[c];
        fm1_led_mid[c] = nm[c];
        fm1_led_kout[c] = sl[c];
        fm1_led_scl[c] = sh[c];
        fm1_led_root[c] = rl[c];
        fm1_led_ktop[c] = nt[c];
    }
    for (c = 0; c < FM1_NCOL; c++)
        fm1_led[c] = nl[c];
}

#define ACC_GAP 40u
#define ACC_RATE 50u
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
    if (!(ui_prefs & PREF_ACCEL) || range <= 32 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;
    if (!st || ((st >> 24) & 1u) != up || i >= ACC_GAP)
        i = 127u;
    else if (pi < ACC_GAP) {
        m = ACC_RATE / (i > pi ? i : pi ? pi : 1u);
        a = range > 64 ? 8u : 4u;
        m = m < 1u ? 1u : m > a ? a : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m;
}

static int roll_on(void)
{
    return !ui.menu && !ui.confirm && song.seq_mode && cur_page()->graph == GR_ROLL;
}

static int rec_is_hold(void)
{
    return !(ui.layer == LAYER_SEQ || (!ui.perf && !page_over && cur_page()->fam == FAM_SEQ));
}
static int hold_any(void)
{
    uint32_t i;
    for (i = 0; i < 2u; i++)
        if (arp_hold(&trk[i]))
            return 1;
    return 0;
}
static void rec_hold_tap(void)
{
    uint32_t i, off = (uint32_t)hold_any();
    for (i = 0; i < 2u; i++) {
        track_t *t = &trk[i];
        t->p[P_AHOLD] = (int16_t)(off ? 0 : arp_mode(t) != AM_OFF ? 1 : 2);
        motion_capture(t, P_AHOLD, t->p[P_AHOLD]);
    }
    ui_message(off ? "HOLD OFF" : "HOLD ON");
    ui.force = 1;
}
static int rec_tap(void)
{
    uint8_t bit = (uint8_t)(1u << song.sel);
    if (rec_is_hold()) {
        rec_hold_tap();
        return 1;
    }
    song.rec ^= bit;
    ui.force = 1;
    if ((song.rec & bit) && !song.playing && !seq_counting() && roll_on()) {
        ui_message(ui_prefs2 & (PREF_CHORD_ADD >> 16) ? "KEYS ADD TO STEP" : "KEYS WRITE STEPS");
        return 1;
    }
    if ((song.rec & bit) && !song.playing && !seq_counting())
        transport_req = 1;
    if ((song.rec & bit) && cur_page()->graph == GR_ROLL)
        ui_message("KEYS RECORD LIVE");
    return 1;
}

static int live_rec_sel(void)
{
    return ((song.rec >> song.sel) & 1u) && (song.playing || transport_req == 1u || seq_counting());
}

static void confirm_open(uint32_t kind, uint32_t trk)
{
    ui.confirm = (uint8_t)kind;
    ui.confirm_trk = (uint8_t)trk;
    ui.act = 0;
    ui.force = 1;
}

static void cursor_move(int32_t c)
{
    cursor_set(c);
    if ((ui_prefs2 & (PREF_PREVIEW >> 16)) && !song.playing && !seq_counting() && transport_req != 1u &&
        song.seq_mode && cur_page()->graph == GR_ROLL)
        aud_req = (uint16_t)((uint32_t)ui.cursor << 8 | (song.sel + 1u));
}

static uint8_t knob_rec_k;
static void knob_rec_undo(track_t *t)
{
    motion_undo_take(t, 0x100u | knob_rec_k);
}
static void knob_rec_begin(uint32_t k)
{
    uint32_t len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP);
    knob_rec_k = (uint8_t)k;
    motion_knob_begin(ui.cursor < len ? ui.cursor : NSTEP, knob_rec_undo);
}
static void knob_rec_end(void)
{
    if (motion_knob_end())
        motion_undo_done(TSEL);
}

static void step_edit(uint32_t slot, int32_t steps)
{
    step_t *st = &TSEL->step[ui.cursor];
    uint32_t i;
    switch (slot) {
    case 0:
        cursor_move(ui.cursor + steps);
        break;
    case 1:
        if (!st->n) {
            st->note[0] = (uint8_t)clamp((int32_t)last_note - TSEL->p[P_TRANS], 0, 127);
            st->n = 1;
            st->time = ST_NOTE;
            break;
        }
        for (i = 0; i < st->n; i++)
            st->note[i] = (uint8_t)clamp(st->note[i] + steps, 1, 127);
        st->time = ST_NOTE;
        last_note = (uint8_t)clamp((int32_t)st->note[0] + TSEL->p[P_TRANS], 0, 127);
        break;
    case 2:
        if (step_on(st)) {
            uint32_t was = note_len(TSEL, ui.cursor), n;
            step_undo_take(TSEL, 0x2000u);
            n = note_set_len(TSEL, ui.cursor, (uint32_t)clamp((int32_t)was + steps, 1, NSTEP));
            motion_undo_done(TSEL);
            if (steps > 0 && n == was)
                ui_message(ui.cursor + n < (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP) ? "NOTE AHEAD" : "END OF PATTERN");
            break;
        }
        st->time = (uint8_t)clamp((int32_t)st->time + (steps > 0 ? 1 : -1), ST_NOTE, ST_REST);
        break;
    default: {
        uint32_t f = (st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u);
        f = (uint32_t)clamp((int32_t)f + (steps > 0 ? 1 : -1), 0, 3);
        st->flags = (uint8_t)((st->flags & ~(SF_ACCENT | SF_SLIDE)) | (f & 1u ? SF_ACCENT : 0u) | (f & 2u ? SF_SLIDE : 0u));
        break;
    }
    }
}

#define MORPH_DET 3
#define MORPH_REST_MS 400u
static int32_t gesture_det(uint32_t g, int32_t s, int32_t det)
{
    uint32_t now = fm1_ms;
    if (now - ui.mg.t[g] > MORPH_REST_MS) {
        ui.mg.acc[g] = 0;
        ui.mg.fired[g] = 0;
    } else if (ui.mg.acc[g] && (ui.mg.acc[g] < 0) != (s < 0)) {
        ui.mg.acc[g] = 0;
    }
    ui.mg.t[g] = now;
    if (ui.mg.fired[g])
        return 0;
    ui.mg.acc[g] = (int8_t)clamp(ui.mg.acc[g] + s, -det, det);
    if (ui.mg.acc[g] > -det && ui.mg.acc[g] < det)
        return 0;
    ui.mg.fired[g] = 1;
    ui.mg.acc[g] = 0;
    return s < 0 ? -1 : 1;
}
static int32_t morph_gesture(uint32_t g, int32_t s) { return gesture_det(g, s, MORPH_DET); }
static int32_t morph_pending(uint32_t g)
{
    if (fm1_ms - ui.mg.t[g] > MORPH_REST_MS || ui.mg.fired[g] || !ui.mg.acc[g])
        return 0;
    return ui.mg.acc[g] < 0 ? -1 : 1;
}
static void morph_say_end(const char *a, uint32_t e) { ui_say(a, e ? "B" : "A"); }
static void algo_say(uint32_t pos)
{
    ui_say(pos == 1u ? MSG_ALB : pos ? MSG_AL2 : MSG_AL1, pos == 1u ? "BOTH" : pos ? "PART 2" : "PART 1");
}
static void morph_act(uint32_t kind, uint32_t mask, uint32_t v, uint32_t pi)
{
    uint32_t r;
    if (kind == MQ_TARGET && v < 2u)
        track_select(v);
    r = morph_do(kind, mask, v);
    if (kind == MQ_ROLL)
        morph_say_end("ROLLED ", v);
    else if (kind == MQ_UNDO)
        morph_say_end(r ? "UNDO " : "NO UNDO ", v);
    else if (kind == MQ_TARGET)
        algo_say(v >= 2u ? 1u : v ? 2u : 0u);
    else if (kind == MQ_SMART)
        ui_message(v ? "SMART ON" : "WILD");
    else if (kind == MQ_ARP)
        ui_message(v ? "ARP ON" : "ARP OFF");
    else if (kind == MQ_PITCH)
        ui_message(v ? "PITCH ON" : "PITCH OFF");
}
static uint32_t algo_pos(void) { return morph.target == MT_BOTH ? 1u : song.sel ? 2u : 0u; }
static void algo_step(int32_t s)
{
    uint32_t cur = algo_pos();
    int32_t nv = clamp((int32_t)cur + (s > 0 ? 1 : -1), 0, 2);
    if ((uint32_t)nv == cur)
        return;
    if (nv != 1)
        track_select(nv ? 1u : 0u);
    morph_do(MQ_TARGET, 0, nv == 1 ? 2u : 0u);
    algo_say((uint32_t)nv);
    ui.force = 1;
}
static int algo_both_page(void) { return ui.perf || cur_page()->graph == GR_MORPH || cur_page()->scope == SC_MACRO; }
static void algo_input(int32_t s)
{
    if (algo_both_page())
        algo_step(s);
    else if (page_global(cur_page()) || cur_page()->scope == SC_MODE)
        return;
    else
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NSHOWN - 1));
}
#if SMK_SCREEN
static void mac_part_put(uint32_t m, uint32_t mask, int32_t v);
static void edit_param(uint32_t slot, int32_t steps);
#endif
static void morph_knob(uint32_t slot, int32_t s)
{
    uint32_t pi = song.sel, mask = morph_mask(pi);
    int32_t d;
    if (cur_page()->graph == GR_MORPHSET) {
        uint32_t on = s > 0;
        if (slot == 0u && on != !(morph.cfg & MC_WILD))
            morph_act(MQ_SMART, mask, on, pi);
        else if (slot == 1u && on != ((morph.cfg & MC_ARP) != 0u))
            morph_act(MQ_ARP, mask, on, pi);
        else if (slot == 2u && on != ((morph.cfg & MC_PIT) != 0u))
            morph_act(MQ_PITCH, mask, on, pi);
        return;
    }
#if SMK_SCREEN
    const int smk_mp = cur_page()->graph == GR_MORPH;
    if (smk_mp && slot == 1u) {
        mac_part_put(MAC_FILTER, 1u << pi, mac_v[pi % NLIVE][MAC_FILTER - MAC_TIMBRE] + accel(EN_K2, s, 200));
        return;
    }
    if (smk_mp && slot == 2u) {
        uint32_t rk;
        const page_t *rp = smk_res_page(TSEL, &rk);
        if (rk < 4u) {
            smk_pg_over = rp;
            edit_param(rk, s);
            smk_pg_over = 0;
        }
        return;
    }
    if (smk_mp && slot == 3u)
        slot = 2u;
#endif
    switch (slot) {
    case 0:
        morph_act(MQ_FADER, mask, (uint32_t)clamp((int32_t)morph_fader_of(pi) + accel(EN_K1, s, 127), 0, 127), pi);
        break;
    case 1:
        if ((d = gesture_det(0, s, 1)) != 0)
            morph_act(MQ_ROLL, mask, d > 0, pi);
        break;
    case 2:
        if ((d = morph_gesture(1, s)) != 0)
            morph_act(MQ_UNDO, mask, d > 0, pi);
        break;
    default:
        morph_act(MQ_AMOUNT, mask, (uint32_t)clamp((int32_t)morph_amount_of(pi) + accel(EN_K4, s, 100), 0, 100), pi);
        break;
    }
}
static uint32_t mset_dec(uint32_t b) { b &= 127u; return b && b <= 101u ? b - 1u : MORPH_AMOUNT_DEF; }
static uint32_t mset_enc(uint32_t a) { return a == MORPH_AMOUNT_DEF ? 0u : a + 1u; }
static void morph_settings(void)
{
    uint8_t *b = ui_morph_set, w[3];
    uint32_t pi;
    if (!ui.mset_ok || b[0] != ui.mset_seen[0] || b[1] != ui.mset_seen[1] || ui_morph_cfg != ui.mset_seen[2]) {
        if (!ui.mset_ok) {
            morph.target = (b[0] & 0x80u) ? MT_BOTH : MT_SELECTED;
            track_select((b[1] & 0x80u) ? 1u : 0u);
        }
        morph.cfg = (uint8_t)(ui_morph_cfg & MC_SET);
        for (pi = 0; pi < NSHOWN; pi++) {
            morph_part_t *mp = &mph[pi];
            uint32_t was = mp->n[0], a = mset_dec(b[pi]);
            mp->aset = mp->amount = (uint8_t)a;
            mp->apre = 1;
            morph_ready(pi);
            if (was) {
                mp->amount = (uint8_t)a;
                morph_roll_cfg(pi, 1u, morph_new_seed(), a, morph_cfg_of(pi));
            }
        }
        ui.mset_seen[0] = b[0];
        ui.mset_seen[1] = b[1];
        ui.mset_seen[2] = ui_morph_cfg;
        ui.mset_ok = 1;
        return;
    }
    w[0] = (uint8_t)((morph.target == MT_BOTH ? 0x80u : 0u) | mset_enc(mph[0].n[0] ? mph[0].aset : MORPH_AMOUNT_DEF));
    w[1] = (uint8_t)((song.sel == 1u ? 0x80u : 0u) | mset_enc(mph[1].n[0] ? mph[1].aset : MORPH_AMOUNT_DEF));
    w[2] = (uint8_t)(morph.cfg & MC_SET);
    if (w[0] != b[0] || w[1] != b[1] || w[2] != ui_morph_cfg) {
        b[0] = ui.mset_seen[0] = w[0];
        b[1] = ui.mset_seen[1] = w[1];
        ui_morph_cfg = ui.mset_seen[2] = w[2];
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ui.mset_dirty && fm1_ms - ui.mset_t >= 2000u) {
        ui.mset_dirty = 0;
        settings_save();
    }
}
static void patch_save_ask(void)
{
    if (cur_page()->graph == GR_PATS) {
        uint32_t ps = pat_pick();
        confirm_open(CF_HOLD_PSLOT, ps);
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {
        uint32_t k = (uint32_t)(song.g[G_SLOT] - 1) % MU_SLOTS;
        if (transport_busy())
            ui_message("STOP TO SAVE");
        else if (project_used(k))
            confirm_open(CF_HOLD_MULTI, k);
        else
            name_open(NK_PROJ_SAVE, k);
        return;
    }
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return;
    }
    if (cur_page()->graph == GR_BROWSE)
        pl_commit();
    {
        uint32_t trk2 = morph.target == MT_BOTH && cur_page()->graph == GR_MORPH ? 2u : song.sel;
        if (trk2 >= 2u) {
            if (slot_home(&trk[0]) == slot_home(&trk[1])) {
                ui_message("SAME SLOT");
                return;
            }
        } else {
            ui.svs = (uint8_t)slot_home(&trk[trk2 % NTRK]);
        }
        save_nm[0] = 0;
        confirm_open(CF_SAVE_OVER, trk2);
    }
}
static void morph_poll(void)
{
    uint32_t q[MQ_N], n = morph_pop(q), i;
    for (i = 0; i < n; i++) {
        uint32_t pi = (q[i] >> 8) & 0xFFu;
        if ((q[i] & 0xFFu) >= MQ_MAC0) {
            mac_cc((q[i] & 0xFFu) - MQ_MAC0 + MAC_TIMBRE, pi, (q[i] >> 16) & 127u);
            midi_moved_set(MAP_T_TIMBRE + (q[i] & 0xFFu) - MQ_MAC0, pi);
            continue;
        }
        morph_act(q[i] & 0xFFu, pi == MQ_PART_ALL ? (1u << NSHOWN) - 1u : morph_mask(pi), q[i] >> 16, pi);
        if ((q[i] & 0xFFu) == MQ_FADER || (q[i] & 0xFFu) == MQ_AMOUNT)
            midi_moved_set((q[i] & 0xFFu) == MQ_FADER ? MAP_T_MORPH : MAP_T_AMOUNT, pi);
    }
    morph_settings();
}

static uint32_t moved_sig;
static void perf_signed(char *v, int32_t x);
static void perf_kill_text(char *val, const char **unit, int32_t x);
static void midi_moved_val(uint32_t code, track_t *t, char *val, const char **unit)
{
    const param_desc_t *d;
    const int16_t *vp;
    int32_t v;
    *unit = "";
    if (code >= MAP_T_MORPH && code < MAP_T_ACT_END) {
        uint32_t pi = trk_index(t), f = morph_fader_of(pi);
        if (code == MAP_T_MORPH && (f == 0u || f == 127u)) {
            str_cpy(val, f ? "B" : "A", PV_LEN);
        } else if (code == MAP_T_MODE) {
            str_cpy(val, DM_NAME[duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT], PV_LEN);
        } else if (code == MAP_T_SPLIT) {
            if (mix_split)
                note_name(val, (uint32_t)mix_split - 1u);
            else
                str_cpy(val, "OFF", PV_LEN);
        } else if (code >= MAP_T_TIMBRE) {
            v = code == MAP_T_SPACE ? perf_space : code == MAP_T_KILL ? perf_filt : mac_v[pi % NLIVE][code - MAP_T_TIMBRE];
            if (code == MAP_T_KILL)
                perf_kill_text(val, unit, v);
            else
                perf_signed(val, v);
        } else {
            fmt_int(val, (int32_t)(code == MAP_T_MORPH ? f : code == MAP_T_AMOUNT ? morph_amount_of(pi) : mix_xf));
            if (code != MAP_T_MORPH)
                *unit = "%";
        }
        return;
    }
    if (code >= MAP_T_G0) {
        d = glob_desc(code - MAP_T_G0);
        vp = &song.g[code - MAP_T_G0];
    } else {
        d = code >= XW_BASE ? xdesc(t, code - XW_BASE) : track_desc(t, code);
        vp = &t->p[code];
    }
    v = *vp;
    param_format(d, v, val, unit);
    if (code < MAP_T_G0)
        (void)twin_card(t, vp, d, v, val, unit);
    if (code == XW_BASE + X_STRUM && v <= 0) {
        str_cpy(val, "OFF", PV_LEN);
        *unit = "";
    }
}
static void midi_moved_poll(void)
{
    uint32_t w = midi_moved, code = w & 1023u, pi = (w >> 10) & 31u, i;
    char b[48], val[PV_LEN];
    const char *unit;
    if (!(w & MOVED_NEW))
        return;
    midi_moved = 0;
    if (ui.msg_t && str_hash(7u, ui.msg) != moved_sig)
        return;
    b[0] = 0;
    if (pi >= NSHOWN)
        pi = song.sel;
    else if (pi != song.sel && (code < MAP_T_MODE || (code >= MAP_T_TIMBRE && code < MAP_T_SPACE)))
        str_cpy(b, pi ? "PART 2 " : "PART 1 ", sizeof b);
    map_name(MAP_LINE(code, pi ? MAP_R_PART2 : MAP_R_PART1, MAP_W_TYPED), b + str_len(b));
    midi_moved_val(code, &trk[pi], val, &unit);
    i = str_len(b);
    if (i + 1u < sizeof b)
        b[i++] = ' ', b[i] = 0;
    str_cpy(b + i, val, sizeof b - i);
    for (i = 0; b[i]; i++)
        if (b[i] == '\n')
            b[i] = ' ';
    while (i && b[i - 1u] == ' ')
        b[--i] = 0;
    if (unit[0]) {
        if (unit[0] != '%')
            str_cpy(b + i, " ", sizeof b - i), i = str_len(b);
        str_cpy(b + i, unit, sizeof b - i);
    }
    str_cpy(ui.msg, b, sizeof ui.msg);
    ui.msg2[0] = 0;
    ui.msg_t = 40;
    moved_sig = str_hash(7u, b);
}

#define SPLIT_MID 67
static void mode_knob(uint32_t slot, int32_t s)
{
    int32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    if (slot == 3u)
        return;
    if (slot >= 1u && m != DM_LAYER)
        return;
    if (slot == 1u) {
        int32_t v = clamp((int32_t)mix_xf + s, 0, 100);
        if (v != mix_xf) {
            mix_xf = (uint8_t)v;
        }
        return;
    }
    if (slot == 2u) {
        int32_t v;
        if (mix_split == 0u && s != 0)
            s = SPLIT_MID + (s > 0 ? s - 1 : s + 1);
        else
            s = (int32_t)mix_split + s;
        v = clamp(s, 0, 128);
        if (v != mix_split) {
            mix_split = (uint8_t)v;
        }
        return;
    }
    m = clamp(m - s, 0, DM_N - 1);
    if (m == duell_mode_req)
        return;
    duell_mode_req = (uint8_t)m;
    ui_say("MODE ", DM_NAME[m]);
}
#define PERF_BAL_DETENTS 32
#define PERF_BAL_HOME 112
static int32_t perf_bal_pos;
static int16_t perf_bal_base[2];
static int16_t perf_bal_last[2];
static int32_t perf_bal_index(int32_t g32)
{
    int32_t i, best = 0, bd = 0x7FFFFFFF;
    for (i = 0; i < 128; i++) {
        int32_t d = (int32_t)LEVEL_Q12[i] * PERF_BAL_DETENTS - g32;
        d = d < 0 ? -d : d;
        if (d < bd)
            bd = d, best = i;
    }
    return g32 <= 0 ? 0 : best;
}
static int32_t perf_bal_level(int32_t base, int32_t detents, int32_t up)
{
    int32_t n = detents < 0 ? -detents : detents, g = (int32_t)LEVEL_Q12[base & 127], g0 = (int32_t)LEVEL_Q12[PERF_BAL_HOME];
    if (!n)
        return base;
    return perf_bal_index(up ? g * PERF_BAL_DETENTS + (g0 - g) * n
                             : g * (PERF_BAL_DETENTS - n));
}
static void perf_balance(int32_t s)
{
    int32_t k, pos;
    if (perf_bal_pos != 0 && (trk[0].p[P_LEVEL] != perf_bal_last[0] || trk[1].p[P_LEVEL] != perf_bal_last[1]))
        perf_bal_pos = 0;
    if (perf_bal_pos == 0) {
        perf_bal_base[0] = trk[0].p[P_LEVEL];
        perf_bal_base[1] = trk[1].p[P_LEVEL];
    }
    pos = perf_bal_pos - s;
    pos = pos < -PERF_BAL_DETENTS ? -PERF_BAL_DETENTS : pos > PERF_BAL_DETENTS ? PERF_BAL_DETENTS : pos;
    perf_bal_pos = pos;
    for (k = 0; k < 2; k++) {
        track_t *t = &trk[k];
        int32_t v = perf_bal_level(perf_bal_base[k], pos, k == 0 ? pos > 0 : pos < 0);
        if (t->p[P_LEVEL] != v) {
            t->p[P_LEVEL] = (int16_t)v;
            motion_capture(t, P_LEVEL, t->p[P_LEVEL]);
        }
        perf_bal_last[k] = t->p[P_LEVEL];
    }
}
static void mode_settings(void)
{
    uint32_t b = ui_mode_set, w = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    uint8_t mb[2] = {ui_mix_xf, ui_mix_split}, mw[2] = {mix_xf, mix_split};
    if (!ui.mix_ok || mb[0] != ui.mix_seen[0] || mb[1] != ui.mix_seen[1]) {
        mix_xf = mb[0] <= 100u ? mb[0] : 0u;
        mix_split = mb[1] <= 128u ? mb[1] : 0u;
        memcpy(ui.mix_seen, mb, 2);
        ui.mix_ok = 1;
    } else if (mw[0] != mb[0] || mw[1] != mb[1]) {
        ui_mix_xf = mw[0];
        ui_mix_split = mw[1];
        memcpy(ui.mix_seen, mw, 2);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    if (!ui.mode_ok || b != ui.mode_seen) {
        duell_mode_req = (uint8_t)(b < DM_N ? b : DM_SPLIT);
        ui.mode_seen = (uint8_t)b;
        ui.mode_ok = 1;
        return;
    }
    if (w != (b < DM_N ? b : DM_SPLIT)) {
        ui_mode_set = ui.mode_seen = (uint8_t)w;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
}

#if DUELL_TEST_MODE
static void test_knob(uint32_t slot, int32_t s)
{
    if (slot < 2u) {
        morph_knob(slot, s);
        return;
    }
    if (slot == 3u) {
        test_reset();
        ui_message("RESET");
        return;
    }
    {
        int32_t k = (int32_t)test_slot(), dir = s > 0 ? 1 : -1, n = s > 0 ? s : -s, to = k;
        char b[24];
        if (k >= (int32_t)MU_SLOTS) {
            ui_message("NO MULTI SAVED");
            return;
        }
        for (; n > 0; n--) {
            int32_t j = to + dir;
            while (j >= 0 && j < (int32_t)MU_SLOTS && !project_used((uint32_t)j))
                j += dir;
            if (j < 0 || j >= (int32_t)MU_SLOTS)
                break;
            to = j;
        }
        if (to == k)
            return;
        test_pick = (uint8_t)to;
        project_load((uint32_t)to);
        if (project_cur_slot() != (uint32_t)to)
            return;
        str_cpy(b, "LOADED ", sizeof b);
        mu_label(b + 7, (uint32_t)to);
        str_cpy(b + str_len(b), " ", 2);
        project_cur_name(b + str_len(b));
        ui_message(b);
        test_t = 0;
    }
}
#endif

static uint32_t midi_ch_get(uint32_t k)
{
    uint32_t b = k ? ui_midi_p2 : ui_midi_p1;
    return b >= 1u && b <= 16u ? b - 1u : k;
}
static void midi_ch_sync(void)
{
    uint32_t k;
    for (k = 0; k < 2u; k++)
        if (midi_pch[k] != midi_ch_get(k))
            midi_pch[k] = (uint8_t)midi_ch_get(k);
    for (k = 0; k < 4u; k++)
        if (sc_midi[k] != sc_get(k))
            sc_midi[k] = (uint8_t)sc_get(k);
}
static void midi_ch_put(uint32_t k, uint32_t ch)
{
    uint8_t *b = k ? &ui_midi_p2 : &ui_midi_p1;
    if (ch > 15u || *b == (uint8_t)(ch + 1u))
        return;
    *b = (uint8_t)(ch + 1u);
    midi_pch[k] = (uint8_t)ch;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
#define TAP_RESET_MS 2000u
static void tempo_tap(void)
{
    uint32_t n = ui.tap_n, i, span;
    if (clock_src()) {
        ui_message("TAP: CLOCK IS EXT");
        return;
    }
    if (n && fm1_ms - ui.tap_t[n - 1u] > TAP_RESET_MS)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            ui.tap_t[i] = ui.tap_t[i + 1u];
        n = 3;
    }
    ui.tap_t[n++] = fm1_ms;
    ui.tap_n = (uint8_t)n;
    span = ui.tap_t[n - 1u] - ui.tap_t[0];
    if (n >= 2u && span) {
        song.g[G_BPM] = (int16_t)clamp((int32_t)((60000u * (n - 1u) + span / 2u) / span), GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
    }
}
static uint32_t tempo_tapping(void) { return ui.tap_n && fm1_ms - ui.tap_t[ui.tap_n - 1u] <= TAP_RESET_MS ? ui.tap_n : 0u; }
static void clock_knob(int32_t steps)
{
    int16_t *cp = &song.g[G_CLOCK];
    int16_t v = (int16_t)param_turn(&GP[G_CLOCK], *cp, steps > 0 ? 1 : -1);
    if (v != *cp) {
        *cp = v;
    }
}
static void clock_poll(void)
{
}
static void midi_knob(uint32_t slot, int32_t steps)
{
    if (steps && slot < 2u)
        ml_act = (uint8_t)(slot + 1u);
}

static void scale_knob(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        int32_t v = clamp((int32_t)param_turn(&SCALE_D, scale_g, accel(EN_K1, steps, 0)), 0, SCALE_D.max);
        scale_g = (int16_t)v;
    } else if (slot == 1u) {
        root_g = (int16_t)clamp((int32_t)param_turn(&ROOT_D, root_g, accel(EN_K1 + 1u, steps, ROOT_D.max - ROOT_D.min)), 0, 11);
    } else if (slot == 2u && steps && scale_g) {
        offscale_g = (uint8_t)(steps > 0 ? OS_PLAY : OS_SNAP);
    }
}

static void fxsum_knob(uint32_t slot, int32_t steps);
static void schain_jump(uint32_t knob, int32_t steps);
static int32_t dst_turn(const param_desc_t *d, int32_t was, int32_t v)
{
    int32_t dir = enum_rank(d, v) > enum_rank(d, was) ? 1 : -1, n;
    if (v == was)
        return v;
    for (n = 0; n < MD_N && !mod_dst_offered(TSEL, v); n++) {
        int32_t w = param_turn(d, v, dir);
        if (w == v)
            return was;
        v = w;
    }
    return mod_dst_offered(TSEL, v) ? v : was;
}

#if SMK_SCREEN
static int reset_say(const char *name);
static int smk_g1_knob(const page_t *pg, uint32_t slot, int32_t steps, int reset)
{
    uint32_t id = pg->id[slot & 3u], f, v;
    if (!pg->g8 || !SG_SPECIAL(id))
        return 0;
    if (id == SG_VOL) {
        v = reset ? SMK_VOL_DEF : (uint32_t)clamp((int32_t)smk_volume() + accel(EN_K1 + (slot & 3u), steps, 100), 0, 100);
        if (v != smk_volume())
            smk_volume_put(v);
        if (reset)
            reset_say("MASTER VOLUME");
        return 1;
    }
    if (id == SG_NONE || (!steps && !reset))
        return 1;
    f = id == SG_CLICK ? RP_CLICK : id == SG_CIN ? RP_COUNTIN : RP_LEVEL;
    v = reset ? (f == RP_CLICK ? 1u : f == RP_LEVEL ? 1u : 0u) : (uint32_t)clamp((int32_t)rp_get(f) + (steps > 0 ? 1 : -1), 0, 2);
    if (v != rp_get(f)) {
        rp_put(f, v);
        smk_set_dirty();
    }
    if (reset)
        reset_say(id == SG_CLICK ? "CLICK" : id == SG_CIN ? "COUNT-IN" : "CLICK LEVEL");
    return 1;
}
#endif
static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int32_t v;
    if (pg->scope == SC_MORPH) {
        morph_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_MODE) {
        mode_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_PERF) {
        perf_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_MACRO) {
        mac_knob((pg->graph == GR_MAC2 ? 4u : 0u) + (slot & 3u), EN_K1 + (slot & 3u), steps);
        return;
    }
#if DUELL_TEST_MODE
    if (pg->scope == SC_TEST) {
        test_knob(slot, steps);
        return;
    }
#endif
    if (pg->scope == SC_SCALE) {
        scale_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_GLO) {
        glo_knob(slot, steps);
        return;
    }
#if SMK_SCREEN
    if (smk_g1_knob(pg, slot, steps, 0))
        return;
#endif
    uint32_t knob = slot;
    if (page_compacts(pg)) {
        slot = knob_slot(pg, slot);
        if (slot > 3u)
            return;
    }
    if (pg->graph == GR_TEMPO && slot == TEMPO_TAP_SLOT) {
        if (!clock_src())
            tempo_tap();
        return;
    }
    if (pg->graph == GR_TEMPO && slot == 0u) {
        if (steps)
            clock_knob(steps);
        return;
    }
    if (pg->scope == SC_MIDI) {
        midi_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_FXSUM) {
        fxsum_knob(slot, steps);
        return;
    }
    if (slot == DUCK_LINK_SLOT && duck_midi_page(pg)) {
        schain_jump(knob, steps);
        return;
    }
    if (pg->graph == GR_EVENTS) {
        ev_knob(slot, steps);
        return;
    }
    if (pg->scope == SC_STEP) {
        step_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_ENGINE && slot == 0u) {
        select_engine(eng_step(TSEL->eng_req, steps));
        preset_hinted();
        return;
    }
    if (pg->graph == GR_BROWSE) {
        if (slot != 0u)
            pl_commit();
        if (slot == 0u) {
            pl_step(EN_K1, steps);
        } else if (slot == 1u) {
            uint32_t m = (uint32_t)clamp((int32_t)list_mode() + steps, 0, (int32_t)LIST_N - 1);
            if (m != list_mode()) {
                list_set(m);
                ui_refresh();
                settings_save();
            }
        } else if (slot == 2u) {
            if (steps > 0)
                patch_save_ask();
        } else if (pl_cursor_slot() < UP_SLOTS) {
            preset_mark(steps > 0);
        }
        return;
    }
    if ((act_cols() >> slot) & 1u) {
        ui.act = steps > 0 ? (uint8_t)(slot + 1u) : ui.act == slot + 1u ? 0u : ui.act;
        return;
    }
    if (pg->graph == GR_PATS) {
        if (slot == 0u)
            ui.ppick = (uint8_t)clamp((int32_t)pat_pick() + steps, 0, (int32_t)pat_count() - 1);
        return;
    }
    if (fop_page(pg->graph)) {
        fop_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_MOD && slot == 0u) {
        mod_ui_slot = (uint8_t)clamp((int32_t)mod_ui_slot + (steps > 0 ? 1 : -1), 0, 3);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))
        return;
    if (card_hidden_vp(vp))
        return;
    int32_t was = *vp;
    uint32_t bm = 0, bwid = 0;
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {
        bwid = (uint32_t)(vp - TSEL->p);
        bm = morph_b_mode(song.sel, bwid);
    }
    if (bm == 1u) {
        int32_t cur = morph_view(song.sel, bwid);
        v = param_turn(d, cur, accel(EN_K1 + knob, steps, d->fmt == F_ENUM ? 0 : d->max - d->min));
        if (v != cur) {
            if (morph_b_set(song.sel, bwid, v))
                ui_message("B FULL: 32 VALUES");
            else if (rec_on(TSEL) && morph_b_say(3u, bwid))
                ui_message("B: NOT RECORDED");
        }
        if (bwid < P_COUNT)
            ml_knob(TSEL, bwid);
        return;
    }
    v = param_turn(d, *vp, accel(EN_K1 + knob, steps, d->fmt == F_ENUM ? 0 : d->max - d->min));
    if (d->names == N_MDST && pg->scope != SC_GLOBAL)
        v = dst_turn(d, was, v);
    if (vp == &TSEL->p[P_TWTYPE])
        twin_type_set(TSEL, v == TT_COMB && (TSEL->eng_req == ENGI_WAVE || TSEL->eng_req == ENGI_PHYS) ? TT_LADDER : v);
    else if (vp == &XV(TSEL, X_LINK))
        twin_link_set(TSEL, v);
    else
        *vp = (int16_t)v;
    if (vp == &TSEL->p[P_CHRD])
        chords_wake(P_CHRD, v);
    if (bm == 2u && v != was && morph_b_say(2u, bwid))
        ui_message("SAME ON A AND B");
    if (vp == &TSEL->p[P_DKSRC])
        duck_set_part(song.sel);
    if (vp == &song.g[G_DMODE]) {
        if (dly_mode_changed(was))
            ui_say(song.g[G_DMODE] == DMD_OCTUP ? "OCT UP" : dly_mode_full(), ": CHANCE 40%");
        else
            ui_message(dly_mode_full());
    } else if (vp == &song.g[G_DMDEP]) {
        dmd_auto = 0;
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + P_COUNT && mod_is_src((uint32_t)(vp - TSEL->p)) && !*vp) {
        mod_compact(TSEL);
        ui.force = 1;
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);
        if (vp < TSEL->p + P_COUNT)
            ml_knob(TSEL, (uint32_t)(vp - TSEL->p));
    }
}

#define KR_QUIET_MS 300u
static uint8_t oct_pend;
static uint8_t oct_mod;
static uint8_t kr_on[4];
static uint32_t kr_t[4];

static void fxsum_knob(uint32_t slot, int32_t steps)
{
    uint32_t i, want;
    if (!steps || slot > 2u)
        return;
    want = FXSUM_TO[slot];
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_GLO && PAGES[i].scope == SC_GLOBAL && PAGES[i].id[0] == want)
            break;
    if (i >= NPAGES)
        return;
    ui.page = (uint8_t)i;
    ui.fam_last[FAM_GLO] = ui.page;
    kr_on[slot] = 1;
    kr_t[slot] = fm1_ms;
    page_entered();
}

static int32_t kr_pass(uint32_t k, int32_t s)
{
    if (s && kr_on[k & 3u]) {
        if (fm1_ms - kr_t[k & 3u] < KR_QUIET_MS) {
            kr_t[k & 3u] = fm1_ms;
            return 0;
        }
        kr_on[k & 3u] = 0;
    }
    return s;
}
static void menu_jump(uint32_t knob, int32_t steps, uint32_t t)
{
    if (!steps)
        return;
    ui.confirm = 0;
    song.seq_mode = 0;
    menu_open_sec(t);
    kr_on[knob & 3u] = 1;
    kr_t[knob & 3u] = fm1_ms;
}
static void schain_jump(uint32_t knob, int32_t steps) { menu_jump(knob, steps, MTAB_SCHAIN); }
static void off_knob(uint32_t knob, int32_t steps) { menu_jump(knob, steps, MTAB_MODULES); }

static int reset_desc(const param_desc_t *d, int16_t *vp, track_t *t, const char *name)
{
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))
        return 0;
    if (card_hidden_vp(vp))
        return 2;
    int32_t was = *vp, want = d->def;
    if (t && fm6_env_knob(t, vp) >= 0)
        want = fm6_env_value(t, (uint32_t)fm6_env_knob(t, vp));
    if (t && vp == &t->p[P_TWTYPE])
        twin_type_set(t, d->def);
    else if (t && vp == &XV(t, X_LINK))
        twin_link_set(t, d->def);
    else
        *vp = (int16_t)want;
    if (t && vp >= t->p && vp < t->p + P_COUNT && morph_view_on(TRK_IX(t))) {
        uint32_t id = (uint32_t)(vp - t->p), tries;
        for (tries = 0; tries < 3u; tries++) {
            int32_t shown = morph_view(TRK_IX(t), id);
            if (shown == want)
                break;
            *vp = (int16_t)clamp(*vp + (want - shown), d->min, d->max);
        }
    }
    if (vp == &song.g[G_DMODE])
        dly_mode_changed(was);
    else if (vp == &song.g[G_DMDEP])
        dmd_auto = 0;
    if (t && vp >= t->p && vp < t->p + EXT_P_LEN) {
        motion_capture(t, (uint32_t)(vp - t->p), *vp);
        if (vp < t->p + P_COUNT)
            ml_knob(t, (uint32_t)(vp - t->p));
    }
    (void)name;
    return 1;
}
static int reset_say(const char *name)
{
    (void)name;
    return 1;
}
static int knob_reset(uint32_t k)
{
    const page_t *pg = cur_page();
    track_t *t;
    int16_t *vp;
    const param_desc_t *d;
    if (act_cols())
        return 0;
#if BOARD_SMK37
    if (pg->graph == GR_EVENTS) {
        ev_delete();
        return 1;
    }
#endif
    switch (pg->scope) {
    case SC_MORPH:
        if (pg->graph == GR_MORPHSET)
            return 0;
#if SMK_SCREEN
        if (k == 1u) {
            mac_part_put(MAC_FILTER, 1u << song.sel, 0);
            return reset_say("FILTER MACRO");
        }
        if (k == 2u) {
            uint32_t rk;
            const page_t *rp = smk_res_page(TSEL, &rk);
            int r = 2;
            if (rk < 4u) {
                smk_pg_over = rp;
                r = knob_reset(rk);
                smk_pg_over = 0;
            }
            return r;
        }
        return 0;
#endif
        if (k == 0u) {
            morph_act(MQ_FADER, morph_mask(song.sel), 0u, song.sel);
            return reset_say("MORPH");
        }
        if (k == 3u) {
            morph_act(MQ_AMOUNT, morph_mask(song.sel), MORPH_AMOUNT_DEF, song.sel);
            return reset_say("AMOUNT");
        }
        return 0;
    case SC_MODE:
        return 0;
    case SC_PERF:
        mac_reset(mac_pick(k & 3u));
        return reset_say(MAC_NAME[mac_pick(k & 3u)]);
    case SC_MACRO:
        mac_reset((pg->graph == GR_MAC2 ? 4u : 0u) + (k & 3u));
        return reset_say(MAC_NAME[(pg->graph == GR_MAC2 ? 4u : 0u) + (k & 3u)]);
    case SC_SCALE:
        if (k == 0u) {
            scale_g = SCALE_D.def;
            return reset_say("SCALE");
        }
        if (k == 1u) {
            root_g = ROOT_D.def;
            return reset_say("ROOT");
        }
        return 0;
    case SC_MIDI:
#if BOARD_SMK37
        return 0;
    case SC_STEP:
        step_clear(&TSEL->step[ui.cursor]);
        (void)motion_clear_locks(TSEL, ui.cursor);
        ui_message("STEP CLEARED");
        return 1;
#else
    case SC_STEP:
#endif
    case SC_TEST:
    case SC_FXSUM:
        return 0;
    default:
        break;
    }
#if SMK_SCREEN
    if (smk_g1_knob(pg, k, 0, 1))
        return 1;
#endif
    if (pg->graph == GR_GLO) {
        static const char *const GN[4] = {"LEVEL 1", "LEVEL 2", "PAN 1", "PAN 2"};
        uint32_t id = (k >> 1) & 1u ? P_PAN : P_LEVEL;
        if (id == P_PAN && duell_mode_req == DM_SPLIT)
            return 2;
        t = &trk[k & 1u];
        return reset_desc(&TP[id], &t->p[id], t, GN[k & 3u]);
    }
    if (page_compacts(pg)) {
        k = knob_slot(pg, k);
        if (k > 3u)
            return 2;
    }
    if (pg->graph == GR_EVENTS || (pg->graph == GR_ENGINE && k == 0u) || pg->graph == GR_BROWSE || pg->graph == GR_PATS ||
        (pg->graph == GR_MOD && k == 0u) || fop_page(pg->graph) ||
        (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT) || (pg->scope == SC_MIDI && pg->id[k & 3u] == 0xFFu))
        return 0;
    d = page_desc(pg, k, &vp);
    if (d && vp && pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN && d->max != d->min && !(d->label && d->label[0] == '-') && !card_hidden_vp(vp) &&
        morph_b_mode(song.sel, (uint32_t)(vp - TSEL->p)) == 1u) {
        morph_b_set(song.sel, (uint32_t)(vp - TSEL->p), d->def);
        return 1;
    }
    return reset_desc(d, vp, pg->scope == SC_GLOBAL ? 0 : TSEL, 0);
}

static void oct_rel(int blocked)
{
    uint32_t now = ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) | ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1;
    uint32_t rel;
    if (blocked) {
        oct_pend = 0;
    } else {
        rel = oct_pend & ~now;
        if ((rel & 1u) && !oct_mod) {
            song.octave += song.octave > -4 ? -1 : 0;
            oct_show_t0 = fm1_ms ? fm1_ms : 1u;
            ui.force = 1;
        }
        if (rel & 2u) {
            song.octave += song.octave < 4 ? 1 : 0;
            oct_show_t0 = fm1_ms ? fm1_ms : 1u;
            ui.force = 1;
        }
        oct_pend &= (uint8_t)now;
    }
    if (!(now & 1u))
        oct_mod = 0;
}

static void act_do(void)
{
    uint32_t c = act_col(), id, k = (uint32_t)song.g[G_SLOT] - 1u;
    if (!c--)
        return;
    if (cur_page()->graph == GR_EVENTS) {
        ev_oct();
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        if (c > 2u)
            return;
        if (!act_ready()) {
            ui_message(c == 2u ? "ALL DEFAULT" : "NOTHING TO CLEAR");
            return;
        }
        if (c == 2u && transport_busy())
            ui_message("STOP TO SAVE");
        else
            confirm_open(c == 0u ? CF_CLEAR_SEQ : c == 1u ? CF_INIT_SOUND : CF_RESTORE_ALL, song.sel);
        return;
    }
    if (cur_page()->graph == GR_PATS) {
        uint32_t ps = pat_pick();
        if (c == 2u) {
            confirm_open(CF_OVR_PSLOT, ps);
        } else if (pat_needs_confirm(TSEL)) {
            confirm_open(CF_LOAD_PAT, song.sel);
        } else {
            pat_load_ui(TSEL, ps);
        }
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {
        if (c != 1u)
            ui.act = 0;
        if (c == 1u) {
            project_load(k);
        } else if (c == 2u) {
            if (transport_busy())
                ui_message("STOP TO SAVE");
            else if (project_used(k))
                confirm_open(CF_OVR_PROJ, k);
            else
                name_open(NK_PROJ_SAVE, k);
        }
        return;
    }
    id = cur_page()->id[c & 3u];
    ui.act = 0;
    switch (id) {
    case G_CLRSEQ:
        confirm_open(CF_CLEAR_SEQ, song.sel);
        break;
    default:
        init_sound();
        ui_message("SOUND INIT");
        ui.force = 1;
        break;
    }
}

static uint32_t oct_taps(uint32_t pressed, int here)
{
    static uint8_t down, chord;
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP];
    uint32_t now = ((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1, tap;
    if (here)
        down |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    if (now == 3u)
        chord = 1;
    tap = down & ~now;
    down &= (uint8_t)now;
    if (chord) {
        tap = 0;
        chord = now != 0u;
    }
    return tap;
}

static void step_toggle(const track_t *t, step_t *st, const uint8_t *ch, uint32_t n)
{
    uint32_t i, j, k;
    if (st->time != ST_NOTE) {
        st->n = 0;
        st->time = ST_NOTE;
    }
    for (j = 0; j < st->n && st->note[j] != ch[0]; j++)
        ;
    if (j < st->n) {
        for (i = 0; i < n; i++)
            for (j = 0; j < st->n; j++)
                if (st->note[j] == ch[i]) {
                    for (k = j; k + 1u < st->n; k++)
                        st->note[k] = st->note[k + 1u];
                    st->n--;
                    break;
                }
        if (!st->n)
            st->time = ST_REST;
        return;
    }
    if (t->p[P_VOICE]) {
        st->note[0] = ch[0];
        st->n = 1;
        return;
    }
    for (i = 0; i < n && st->n < 4u; i++) {
        for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
            ;
        if (j == st->n)
            st->note[st->n++] = ch[i];
    }
}

static void seq_entry(uint32_t pressed)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t k, add = (ui_prefs2 & (PREF_CHORD_ADD >> 16)) != 0u;
    for (k = 0; k < 27u; k++) {
        uint8_t ch[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        uint32_t note, n, i, j;
        if (!((pressed >> k) & 1u))
            continue;
        note = kb_map(t, k);
        if (note == KB_SILENT)
            continue;
        if (!ui.entry_open) {
            ui.entry_open = 1;
            if (!add) {
                st->n = 0;
                st->time = ST_NOTE;
            }
        }
        n = chord_make(t, note, ch, &r, &mask);
        for (i = 0; i < n; i++)
            ch[i] = (uint8_t)clamp((int32_t)ch[i] - t->p[P_TRANS], 0, 127);
        if (add)
            step_toggle(t, st, ch, n);
        else if (t->p[P_VOICE]) {
            st->note[0] = ch[0];
            st->n = 1;
        } else {
            for (i = 0; i < n && st->n < 4u; i++) {
                for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
                    ;
                if (j == st->n)
                    st->note[st->n++] = ch[i];
            }
        }
        last_note = (uint8_t)note;
    }
    if (ui.entry_open && !(fm1_in.notes & ~kb_layer)) {
        if (add)
            ui.entry_open = 0;
        else
            cursor_set(ui.cursor + 1);
    }
}

static void presets_turn(int32_t s)
{
    const page_t *pg = cur_page();
    uint32_t g = pg->graph;
    if (morph.target == MT_BOTH && algo_both_page()) {
        ui_message("PICK PART 1 OR 2");
    } else if (g == GR_BROWSE) {
        pl_step(0xFFu, s);
    } else if (g == GR_ROLL || g == GR_SLOTS || g == GR_PATS || g == GR_EVENTS) {
    } else if (g != GR_TOOLS) {
        preset_step(s);
    }
}

#define PLAY_DBL_TICKS (300u * 1000u * FM1_TICKS_PER_US)
#define PLAY_HOLD_TICKS (600u * 1000u * FM1_TICKS_PER_US)
static void play_stop_all(void)
{
    transport_req = 4;
    ui_message("STOP ALL");
    ui.msg_t = 50;
}
static void play_press(uint32_t now)
{
    if (ui.play_last && now - ui.play_last < PLAY_DBL_TICKS) {
        play_stop_all();
        ui.play_last = 0;
        ui.play_t0 = 0;
        ui.play_go = 0;
        return;
    }
    ui.play_last = now | 1u;
    ui.play_t0 = now | 1u;
    if (song.playing || seq_counting())
        transport_req = 2;
    else
        ui.play_go = 1;
}
static void play_hold(uint32_t now)
{
    if (!((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u)) {
        ui.play_t0 = 0;
        if (ui.play_go) {
            ui.play_go = 0;
            if (!song.playing && !seq_counting() && !name_on() && !ui.confirm) {
                transport_req = 1;
                if (mods_off & MODS_SEQ)
                    ui_message(MODS_FULL[1]);
            }
        }
        return;
    }
    if (ui.play_t0 && now - (ui.play_t0 & ~1u) > PLAY_HOLD_TICKS) {
        ui.play_go = 0;
        play_stop_all();
        ui.play_t0 = 0;
        ui.play_last = 0;
    }
}

enum { BT_NONE, BT_TAP, BT_HOLD };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > 700u * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

static int guide_input(uint32_t pressed, uint32_t rec, uint32_t now);
static void layer_masks(void);
static void layer_arm(uint32_t pressed, uint32_t now);
static uint32_t layer_held(void);
static int layer_knobs_quiet(void);
static uint32_t layer_gesture(uint32_t now, uint32_t combo);
static void layer_show(void);
static void layer_tap(uint32_t l);
static void layer_keys(uint32_t keys);
static void layer_knob(uint32_t k, int32_t s);
static void fx_map_sync(void);
static void fx_assign(int32_t s);
static void fx_default(void);
static int layer_play(void);
static int layer_set_open(void);
static uint32_t layer_oct(uint32_t pressed, uint32_t oct);
static int layer_glo_oct(uint32_t b);
static int layer_glo_held(void);
static void layer_oct_open(uint32_t pressed);
static int layer_allowed(void);
static uint32_t ly_bit(uint32_t l);
static void layer_lock_input(uint32_t pressed);

static int leave_pressed(uint32_t pressed)
{
    static const uint8_t LV[] = {B_EDIT, B_FX, B_ENV, B_LFO, B_ARP, B_SEQ, B_SCL, B_GLO};
    uint32_t i, m = 0;
    for (i = 0; i < sizeof LV; i++)
        m |= 1u << panel.btn[LV[i]];
    return (pressed & m) != 0u;
}

static int page_tap(uint32_t b)
{
    uint32_t f;
#if !BOARD_SMK37
    if (b == B_EDIT && song.seq_mode && cur_page()->graph == GR_ROLL) {
        step_clear(&TSEL->step[ui.cursor]);
        (void)motion_clear_locks(TSEL, ui.cursor);
        cursor_set(ui.cursor + 1);
        ui_message("STEP CLEARED");
        return 1;
    }
    if (b == B_EDIT && cur_page()->graph == GR_EVENTS) {
        ev_delete();
        return 1;
    }
#endif
    for (f = FAM_HOME + 1u; f < FAM_COUNT; f++)
        if (FAM_BTN[f] == b && b != B_HOME) {
            open_family(f);
            return 0;
        }
    return 0;
}

static void gone_notice(void)
{
    uint32_t k, code;
    for (k = 0; k < NSHOWN; k++) {
        code = 0;
        if (!eng_gone_on(&trk[k], &code)) {
            snd_said[k] = 0;
            continue;
        }
        if (snd_said[k] == code)
            continue;
        snd_said[k] = (uint8_t)code;
        if (ui.msg_t)
            str_cpy(ui.msg2, MSG_NO_ENGINE, sizeof ui.msg2);
        else
            ui_message(MSG_NO_ENGINE);
        return;
    }
}

static void ui_notices(void)
{
    static uint32_t midi_t, midi_last;
    gone_notice();
#if DUELL_TWOCORE
    if (tc_say) {
        tc_say = 0;
        notice_show("ONE CORE ONLY", "FEWER VOICES");
    }
#endif
    ml_poll();
    if (motion_full) { motion_full = 0; ui_message("PARAMETER LOCKS FULL"); }
    if (midi_hint) {
        uint32_t h = midi_hint;
        midi_hint = 0;
        if (!ui.msg_t && (h != midi_last || fm1_ms - midi_t > 4000u)) {
            midi_last = h;
            midi_t = fm1_ms;
        }
    }
}

static void splash_input(uint32_t pressed, uint32_t notes)
{
    uint32_t k, moved = 0;
    for (k = 0; k < NE; k++)
        moved |= panel_enc(k) != 0;
    if (splash_guide) {
        if ((pressed >> panel.btn[B_HOME]) & 1u) {
            splash_guide = 0;
            ui_prefs2 |= (uint8_t)(PREF_GUIDE_SEEN >> 16);
            settings_save();
            splash_end();
        } else if ((pressed >> panel.btn[B_OCTUP]) & 1u)
            splash_end();
        return;
    }
    if (pressed || notes || moved)
        splash_end();
}

static void first_boot_poll(void)
{
    if (!first_boot_pending || !ui.mode_ok || !ui.mix_ok || !ui.mset_ok)
        return;
    first_boot_pending = 0;
    duell_mode_req = DM_LAYER;
    {
        uint8_t keep = ui_prefs2;
        ui_prefs2 |= PREF_MODE_RECALL >> 16;
        project_load(0);
        ui_prefs2 = keep;
    }
    morph.target = MT_BOTH;
    settings_save();
}

static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), id, b, k;
#if BOARD_SMK37
    smk_ui_poll();
    pressed = smk_buttons(pressed);
#endif
    uint32_t home, rec, save;
    uint32_t oct;
    uint32_t lay, combo = 0, lytap, lkeys, kq = 0;
    int32_t s, ks[4] = {0, 0, 0, 0};
#if DUELL_BENCH
    if (bench_input(pressed, notes))
        return;
#endif
    fm6_poll();
    morph_poll();
    mac_settings();
    pc_poll();
    pl_poll();
    midi_moved_poll();
    mode_settings();
    scale_sync();
    midi_ch_sync();
    first_boot_poll();
    clock_poll();
#if DUELL_VELO
    sense_enable(keyvel_on());
    sense_at_enable(aftert_on());
    sense_vel_type_set(keyvel_type());
    sense_at_type_set(aftert_type());                        
#endif
#if SMK_SCREEN
    smk_pad_wait = (uint8_t)pad_wait_get();
    smk_pad_str = (uint8_t)pad_str_get();
#endif
    scope_mix = 0;
    rp_apply();
    cmp_sync();
    ms_sync();
    bm_sel = (uint8_t)(song.bm > 0 && song.bm <= (int16_t)BM_N ? song.bm : 0);
    mods_apply();
    if (!ui.menu)
        usb_serial_apply();
    if (scr_input(pressed, notes))
        return;
    if (splash_on) {
        splash_input(pressed, notes);
        return;
    }
    if (notice_on) {
        uint32_t k, moved = 0;
        for (k = 0; k < NE; k++)
            moved |= panel_enc(k) != 0;
        if (notice_drawn && (pressed || notes || moved))
            notice_end();
        return;
    }
    play_hold(now);
#if BOARD_SMK37
    home = btn_hold(&ui.home_t0, B_HOME, now, 0);
#else
    home = btn_hold(&ui.home_t0, B_HOME, now, 1);
#endif
    rec = btn_hold(&ui.rec_t0, B_REC, now, 0);
    if (ui.guide && guide_input(pressed, rec, now))
        return;
    if (ui.menu && (leave_pressed(pressed) || ((pressed >> panel.btn[B_SAVE]) & 1u))) {
        if (ui.confirm == CF_ERASE_ALL)
            ui_message("NOTHING ERASED");
        menu_close();
    }
    save = btn_hold(&ui.save_t0, B_SAVE, now, !ui.menu && !ui.confirm);
    if (!ui.menu && (ui.confirm || name_on()) && leave_pressed(pressed)) {
        if (name_on())
            name_close();
        ui.confirm = 0;
        ui.force = 1;
        ui_message("NOT SAVED");
    }
    layer_lock_input(pressed);
    layer_arm(pressed, now);
    if (((pressed >> panel.btn[B_REC]) & 1u) && ui.ly == LAYER_REC)
        ui.rec_t0 |= 2u;
    layer_oct_open(pressed);
    oct = oct_taps(pressed, (ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on) && !layer_glo_held());
    oct = layer_oct(pressed, oct);
    oct_rel(ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on);
    layer_masks();
    lay = layer_held();
    {
        static uint32_t kb_seen;
        lkeys = kb_layer & ~kb_seen;
        combo = lay && (lkeys || (notes && ly_keys(ui.ly)));
        kb_seen = kb_layer;
    }
    if (lay && ly_keys(ui.ly))
        lkeys |= notes & ~fm1_in.notes;
    notes &= ~kb_layer;
    perf_input(pressed, now, lay);
    notes &= ~(kb_perf | (perf_keys ? PF_WHITE : 0u));
    if (lay) {
        combo |= (pressed & ~ly_bit(ui.ly) &
                  ~(ui.ly == LAYER_REC ? 1u << panel.btn[B_PLAY] : 0u)) != 0u;
        notes = 0;
        if (pressed & (1u << panel.btn[B_SAVE]))
            ui.save_t0 |= 2u;
        if (pressed & (1u << panel.btn[B_HOME]))
            ui.home_t0 |= 2u;
        for (k = 0; k < 4u; k++)
            if ((ks[k] = panel_enc(EN_K1 + k)) != 0)
                combo = 1;
        panel_enc(EN_PRESET);
        panel_enc(EN_ALGO);
        panel_enc(EN_SELECT);
    } else if ((kq = (uint32_t)layer_knobs_quiet()) != 0) {
        for (k = 0; k < 4u; k++)
            if (panel_enc(EN_K1 + k) != 0)
                combo = 1;
    }
    lytap = layer_gesture(now, combo);
    layer_show();
    layer_keys(lkeys);
    for (k = 0; k < 4u; k++)
        if (ks[k]) {
            knob_rec_begin(k);
            layer_knob(k, ks[k]);
            knob_rec_end();
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    song.grid = (uint8_t)keys_mode();
    if (home == BT_TAP && ui.menu) {
        menu_close();
        home = BT_NONE;
    } else if (home == BT_HOLD) {
        if (ui.menu) {
            menu_close();
        } else {
            ui.menu = 6;
            ui.confirm = 0;
            name_close();
            ui.force = 1;
            song.seq_mode = 0;
        }
    }
    if (rec == BT_TAP && !ui.menu && !ui.confirm && !name_on())
        rec_tap();
    if (ui.menu) {
        if (!ui.confirm) {
            if ((pressed >> panel.btn[B_PLAY]) & 1u)
                play_press(now);
            if (rec == BT_TAP)
                rec_hold_tap();
        }
        if (ui.save_t0)
            ui.save_t0 |= 2u;
        ui.pg_down = 0;
        if (ui.confirm == CF_ML_CLEAR) {
            if (oct & 2u) {
                ui.confirm = 0;
                ml_act = 0;
                ui.force = 1;
                ui_message(ml_clear_all() ? "LEARN CLEARED" : "NOTHING LEARNED");
            } else if ((oct & 1u) || leave_pressed(pressed)) {
                ui.confirm = 0;
                ui.force = 1;
                ui_message("NOTHING CLEARED");
            }
            enc_drop();
            return;
        }
        if (ui.confirm == CF_ERASE_ALL) {
            if (oct & 2u) {
                int rc = erase_data_run();
                ui.confirm = 0;
                ui.force = 1;
                ui_message(rc == 0 ? "ERASED, RESTARTING" : rc == 3 ? "STOP TO ERASE" : "ERASE FAILED");
            } else if ((oct & 1u) || leave_pressed(pressed)) {
                ui.confirm = 0;
                ui.force = 1;
                ui_message("NOTHING ERASED");
            }
            enc_drop();
            return;
        }
        if (!ui.home_t0)
            menu_input(oct);
        return;
    }
    if ((ui.confirm || name_on()) && home == BT_TAP) {
        if (name_on())
            name_close();
        ui.confirm = 0;
        ui.force = 1;
        ui_message("NOT SAVED");
        home_tap();
        home = BT_NONE;
    }
    if (name_on() && !ui.confirm) {
        if (ui.save_t0)
            ui.save_t0 |= 2u;
        if (((pressed >> panel.btn[B_PLAY]) & 1u) && (song.playing || seq_counting()))
            transport_req = 2;
        ui.pg_down = 0;
        name_input(notes, oct);
        return;
    }
    if (save == BT_HOLD && !ui.confirm)
        patch_save_ask();
    else if (save == BT_TAP && !ui.confirm)
        open_family(FAM_SAVE);
    if (ui.confirm) {
        if (oct & 2u) {
            uint32_t kind = ui.confirm;
            ui.confirm = 0;
            ui.force = 1;
            if (kind == CF_OVR_PROJ) {
                name_open(NK_PROJ_SAVE, ui.confirm_trk % 16u);
            } else if (kind == CF_HOLD_PSLOT) {
                char tag[4], pn[13];
                pat_label(ui.confirm_trk % PS_SLOTS, tag, pn);
                pslot_save_ui(ui.confirm_trk % PS_SLOTS, pn);
            } else if (kind == CF_HOLD_MULTI) {
                char pn[13];
                project_name(ui.confirm_trk % MU_SLOTS, pn);
                project_save_as(ui.confirm_trk % MU_SLOTS, pn);
            } else if (kind == CF_RESTORE_ALL) {
                patch_restore_all_do();
            } else if (kind == CF_LOAD_PAT) {
                pat_load_ui(&trk[ui.confirm_trk % NTRK], pat_pick());
            } else if (kind == CF_CLEAR_MOTION) {
                track_t *t = &trk[ui.confirm_trk % NTRK];
                load_begin(t, UNDO_PAT); motion_clear(t); load_end(t); ui_message("PARAMETER LOCKS CLEARED");
            } else if (kind == CF_OVR_PSLOT) {
                name_open(NK_PATTERN, ui.confirm_trk % PS_SLOTS);
            } else if (kind == CF_SAVE_OVER) {
                patch_save_do(ui.confirm_trk >= 2u);
            } else if (kind == CF_INIT_SOUND) {
                init_sound(); ui_message("SOUND INIT");
            } else {
                track_t *t = &trk[ui.confirm_trk % NTRK];
                load_begin(t, UNDO_PAT);
                track_defaults_steps(t);
                load_end(t);
                t->nheld = 0;
                t->arp_phys = 0;
                if (kind != CF_CLEAR_TRK)
                    ui_message("PATTERN CLEARED");
            }
        } else if (oct & 1u) {
            ui.confirm = 0;
            ui.force = 1;
        }
        if (ui.confirm == CF_SAVE_OVER && ui.confirm_trk < 2u) {
            int32_t st = panel_enc(EN_K1);
            if (st) {
                int32_t d = (ui_prefs & PREF_ACCEL) ? accel(EN_K1, st, (int32_t)UP_SLOTS) : st > 0 ? 1 : -1;
                ui.svs = (uint8_t)((((int32_t)ui.svs + d) % (int32_t)UP_SLOTS + (int32_t)UP_SLOTS) % (int32_t)UP_SLOTS);
                ui.force = 1;
            }
            if (panel_enc(EN_K2)) {
                name_open(NK_SAVE_NAME, ui.confirm_trk);
                ui.confirm = 0;
            }
        }
        ui.pg_down = 0;
        enc_drop();
        return;
    }
    if (lytap)
        layer_tap(lytap);
    if (home == BT_TAP)
        home_tap();
    cursor_fix();
    for (id = 0; id < PANEL_NBTN; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            if (!layer_play())
                play_press(now);
            break;
        case B_SEQ:
        case B_REC:
        case B_SAVE:
        case B_GLO:
        case B_EDIT:
        case B_LFO:
        case B_ENV:
        case B_ARP:
        case B_HOME:
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if (layer_glo_oct(b))
                break;
            if (act_cols() || layer_set_open() || ui.ml.on)
                break;
            if ((fm1_in.buttons & both) == both) {
                song.octave = 0;
                oct_show_t0 = fm1_ms ? fm1_ms : 1u;
                ui.force = 1;
                oct_pend = 0;
            } else {
                oct_press_t0 = oct_pend ? oct_press_t0 : (fm1_ms ? fm1_ms : 1u);
                oct_pend |= (uint8_t)(b == B_OCTDN ? 1u : 2u);
            }
            break;
        }
        case B_FX:
            if (ui.perf || (ui.fx_t0 & 2u))
                break;
        default:
            if (!lay)
                ui.pg_down |= (uint16_t)(1u << id);
            break;
        }
    }
    b = ui.pg_down & ~fm1_in.buttons;
    ui.pg_down &= (uint16_t)~b;
    for (id = 0; b; id++, b >>= 1)
        if (b & 1u)
            page_tap(panel_btn_of(id));
    if (act_cols() && (oct & 2u)) {
        act_do();
    } else if (act_cols() && (oct & 1u)) {
        if (cur_page()->graph != GR_PATS && ui.act)
            ui.act = 0;
        else
            go_main();
    } else if (ui.ml.on && oct) {
        ml_oct(oct);
    }
    song.grid = (uint8_t)keys_mode();
    if (song.seq_mode && cur_page()->graph == GR_ROLL) {
        if (live_rec_sel() || !((song.rec >> song.sel) & 1u))
            ui.entry_open = 0;
        else
            seq_entry(notes);
    }

    kq |= lay;
    if (!lay && (s = panel_enc(EN_PRESET)) != 0) {
        presets_turn(s);
    }
    if (!lay && (s = panel_enc(EN_ALGO)) != 0)
        algo_input(s);
    if ((s = panel_enc(EN_SELECT)) != 0 && !lay) {
        if (ui.perf)
            perf_balance(s);
        else
            page_select(s);
    }
    for (k = 0; k < 4u && !kq; k++) {
        const page_t *pg = cur_page();
        int16_t *hv;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        if (kr_on[k]) {
            if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
                kr_t[k] = fm1_ms;
                continue;
            }
            kr_on[k] = 0;
        }
        if (off_module(pg)) {
            off_knob(k, s);
            continue;
        }
        if ((oct_pend & 1u) && ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u)) {
            knob_rec_begin(k);
            knob_reset(k);
            knob_rec_end();
            oct_mod = 1;
            kr_on[k] = 1;
            kr_t[k] = fm1_ms;
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (pg->scope == SC_STEP || page_desc(pg, k, &hv) ||
            (pg->scope == SC_MORPH && !(pg->graph == GR_MORPHSET && k == 3u)) || pg->scope == SC_MODE || pg->scope == SC_MIDI || pg->scope == SC_TEST || pg->scope == SC_PERF || pg->scope == SC_MODS || pg->scope == SC_MACRO || pg->graph == GR_GLO ||
            (k == DUCK_LINK_SLOT && duck_midi_page(pg)) || (pg->scope == SC_SCALE && k < 3u) || (pg->scope == SC_FXSUM && k < 3u) ||
            (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT) ||
            ((pg->graph == GR_MOD || pg->graph == GR_PATS) && k == 0u)
            || fop_page(pg->graph)) {
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        knob_rec_begin(k);
        edit_param(k, s);
        knob_rec_end();
    }
    ui_notices();
}

#define SETUP_IDLE_MS 30000u
#define SETUP_GIVE_UP(t0) (fm1_ms - (t0) > SETUP_IDLE_MS || fm1_in.notes != 0u)
static void setup_title(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
    {
        const char *t = "BUTTON MAP";
        int32_t x = (240 - (16 + 6 + text_w(&AF_M, t))) / 2;
        cv_begin(240, 24, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "calibration title centred");
        GFX_HOOK_ALIGN(0, HEAD_MY + AF_M_CAP_Y, 0, HEAD_MY + AF_M_CAP_Y + AF_M_CAP_H, AL_V | AL_PASS,
                       "header icon on its title's line");
        (void)x;
        cv_text(x + 22, HEAD_MY, &AF_M, t, T_TEXT);
        cv_blit(0, 5);
    }
    draw_text_box(0, 32, 240, &AF_S, "Teach each button and knob", T_MID, 1);
    draw_text_box(0, 206, 240, &AF_S, "ANY KEY: CANCEL", T_DIM, 1);
}
static void setup_show(const char *what, const char *name)
{
    draw_text_box(0, 80, 240, &AF_S, what, T_MID, 1);
    draw_text_box(0, 100, 240, &AF_L, name, T_THEME, 1);
}
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    setup_title();
    while (fm1_in.buttons) {
        fm1_wdt_feed();
        if (SETUP_GIVE_UP(t0))
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        setup_show("PRESS", B_NAME[i]);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (SETUP_GIVE_UP(t0))
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        setup_show("TURN RIGHT", E_NAME[i]);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (SETUP_GIVE_UP(t0))
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
    ui_message("SETUP CANCELLED");
}

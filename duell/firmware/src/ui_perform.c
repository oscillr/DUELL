/* SPDX-License-Identifier: GPL-3.0-only */
static const char *const PF_NAME[PF_KEYS] = {
    "1/8", "1/16", "1/32", "REV",
    "TAPE", "FREEZE", "OCT+", "OCT-",
    "FLG", "PHS", "DRV", "PUMP",
    "RND A", "RND B", "MUTE 1", "MUTE 2",
};
#define PF_SMALL ((1u << 5) | (1u << 14) | (1u << 15))

static uint8_t perf_nw_said;
static int perf_pump_ok(void) { return !clock_src() || song.playing || (clock_state() == 1u && !midi_clock.stopped); }
static int perf_can(uint32_t e) { return ((perf_avail() >> e) & 1u) && (e != PF_PUMP || perf_pump_ok()); }
static void perf_say_why(uint32_t e)
{
    static const char *const MIN_BPM[PF_REV + 1u] = {"TEMPO UNDER 81 BPM", "TEMPO UNDER 41 BPM", "TEMPO UNDER 21 BPM", "TEMPO UNDER 81 BPM"};
    if (e <= PF_REV)
        ui_message(MIN_BPM[e]);
    else if (e == PF_PUMP)
        ui_message(clock_state() == 2u ? "PUMP: NO CLOCK" : "PUMP: CLOCK STOPPED");
}
static uint32_t perf_places(void)
{
    uint32_t k, m = 0, h = kb_perf;
    for (k = 0; h && k < 27u; k++)
        if ((h >> k) & 1u) {
            m |= 1u << key_place(k);
            h &= ~(1u << k);
        }
    return m;
}

static void perf_enter(void)
{
    if (ui.perf)
        return;
    ui.perf = 1;
    song.seq_mode = 0;
    ui.entry_open = 0;
    ui.act = 0;
    ui.hot_t = 0;
    ui.perf_seen = 0;
    perf_fading = 0;
    perf_nw_said = 0;
    ui.force = 1;
}
static void perf_leave(void)
{
    perf_off();
    page_entered();
}

static void perf_input(uint32_t pressed, uint32_t now, uint32_t lay)
{
    uint32_t fxbit = 1u << panel.btn[B_FX], fx, k, held, fresh;
    int ok = layer_allowed();
    (void)pressed;
    fx = btn_hold(&ui.fx_t0, B_FX, now, ok && !lay);
    if (perf_fx_hit) {
        perf_fx_hit = 0;
        if (ok)
            perf_enter();
        ui.fx_t0 |= 2u;
        ui.pg_down &= (uint16_t)~fxbit;
    }
    if (fx == BT_HOLD) {
        ui.pg_down &= (uint16_t)~fxbit;
        if (ui.perf)
            perf_leave();
        else
            perf_enter();
    } else if (fx == BT_TAP && ui.perf && ok) {
        perf_leave();
    }
    perf_fxb = ok && !ui.perf && !lay && !(ui.fx_t0 & 2u) ? fxbit : 0u;
    perf_keys = (uint8_t)(ui.perf && ok && !lay);
#if BOARD_SMK37
    perf_fxb = 0;
    perf_keys = 0;
#endif
    perf_fade_step();
    if (!ok)
        perf_kill = 1;
    else if (!kb_perf)
        perf_kill = 0;
    for (k = 0; k < 2u; k++)
        while (ui.perf_rolls[k] != perf_roll_n[k]) {
            ui.perf_rolls[k]++;
            if (ok) {
                morph_roll_ovr = perf_roll_amt[k];
                morph_act(MQ_ROLL, morph_mask(song.sel), k, song.sel);
                morph_roll_ovr = 0xFFu;
            }
        }
    held = perf_places();
    fresh = held & ~ui.perf_seen;
    ui.perf_seen = held;
    for (k = 0; fresh && k < PF_KEYS; k++)
        if (((fresh >> k) & 1u) && !perf_can(k))
            perf_say_why(k);
}

static void perf_signed(char *v, int32_t x);
static void perf_kill_text(char *val, const char **unit, int32_t x);
static void space_turn(uint32_t role, int32_t s)
{
    if (mods_off & MODS_SENDS)
        return;
    perf_space = (int8_t)clamp(perf_space + accel(role, s, 200), -100, 100);
    perf_sp_live = ui.perf;
    if (ui.perf)
        perf_fading = 0;
    if (duell_mode == DM_SPLIT && !perf_nw_said) {
        perf_nw_said = 1;
        ui_message("DUEL: NO WIDTH");
    }
}
static void space_card(uint32_t col)
{
    char val[12];
    perf_signed(val, perf_space);
    if (mods_off & MODS_SENDS)
        draw_column_hide(col);
    else
        draw_column(col, "SPACE", val, "", VAL(col), (perf_space + 100) * 5, ICON_REVERB);
}

static void mac_part_put(uint32_t m, uint32_t mask, int32_t v)
{
    uint32_t pi;
    for (pi = 0; pi < NLIVE; pi++)
        if ((mask >> pi) & 1u)
            mac_v[pi][(m - MAC_TIMBRE) % MAC_NPART] = (int8_t)clamp(v, -100, 100);
}
static void mac_knob(uint32_t m, uint32_t role, int32_t s)
{
    switch (m) {
    case MAC_MORPH:
        morph_act(MQ_FADER, morph_mask(song.sel), (uint32_t)clamp((int32_t)morph_fader_of(song.sel) + accel(role, s, 127), 0, 127), song.sel);
        break;
    case MAC_SPACE:
        space_turn(role, s);
        break;
    case MAC_KILL:
        perf_fading = 0;
        perf_filt = (int8_t)clamp(perf_filt + accel(role, s, 200), -100, 100);
        break;
    case MAC_DEPTH:
        perf_depth = (int8_t)clamp(perf_depth + accel(role, s, 100), 0, 100);
        break;
    default:
        if (m >= MAC_TIMBRE && m <= MAC_MOTION)
            mac_part_put(m, morph_mask(song.sel), mac_v[song.sel % NLIVE][m - MAC_TIMBRE] + accel(role, s, 200));
        break;
    }
}
static void mac_reset(uint32_t m)
{
    if (m == MAC_MORPH)
        morph_act(MQ_FADER, morph_mask(song.sel), 0u, song.sel);
    else if (m == MAC_SPACE)
        perf_space = 0;
    else if (m == MAC_KILL)
        perf_filt = 0;
    else if (m == MAC_DEPTH)
        perf_depth = 100;
    else if (m >= MAC_TIMBRE && m <= MAC_MOTION)
        mac_part_put(m, morph_mask(song.sel), 0);
}
static void mac_cc(uint32_t m, uint32_t pi, uint32_t value)
{
    int32_t v = mac_from_cc(value);
    if (m == MAC_SPACE) {
        if (!(mods_off & MODS_SENDS))
            perf_space = (int8_t)v;
    } else if (m == MAC_KILL) {
        perf_fading = 0;
        perf_filt = (int8_t)v;
    } else if (m >= MAC_TIMBRE && m <= MAC_MOTION) {
        mac_part_put(m, pi == MQ_PART_ALL ? (1u << NLIVE) - 1u : morph_mask(pi), v);
    }
}
static void perf_signed(char *v, int32_t x);
static void perf_kill_text(char *val, const char **unit, int32_t x);
static int mac_lfo_routed(const track_t *t)
{
    const int16_t *p = t->p;
    uint32_t k;
    if (p[P_LD_PIT] || p[P_LD_FLT] || p[P_LD_SHP] || p[P_LD_AMP] || p[P_L2PIT] || p[P_L2FLT] || p[P_L2SHP] || XV(t, X_LFO1) || XV(t, X_LFO2))
        return 1;
    for (k = 0; k < NMSLOT; k++)
        if ((p[MSLOT_ID(k)] == MS_LFO || p[MSLOT_ID(k)] == MS_LFO2) && p[MSLOT_ID(k) + 1u] && p[MSLOT_ID(k) + 2u])
            return 1;
    return 0;
}
static void mac_card(uint32_t col, uint32_t m)
{
    static const uint8_t ICON[MAC_N + 1u] = {ICON_MIX, ICON_SHAPE, ICON_ENV, ICON_CUTOFF, ICON_DRIVE, ICON_LFO_WAVE, ICON_REVERB, ICON_CUTOFF, ICON_LEVEL};
    char val[12];
    int32_t x;
    if (m == MAC_MORPH) {
        uint32_t f = morph_fader_of(song.sel);
        if (f == 0u || f == 127u)
            str_cpy(val, f ? "B" : "A", sizeof val);
        else
            fmt_int(val, (int32_t)f);
        draw_column(col, "MORPH", val, "", VAL(col), (int32_t)f * 1000 / 127, ICON_MIX);
    } else if (m == MAC_SPACE) {
        space_card(col);
    } else if (m == MAC_KILL) {
        const char *u;
        x = perf_filt;
        perf_kill_text(val, &u, x);
        draw_column(col, "KILL", val, u, VAL(col), (x + 100) * 5, ICON_CUTOFF);
    } else if (m == MAC_DEPTH) {
        fmt_int(val, perf_depth);
        draw_column(col, "DEPTH", val, "%", VAL(col), perf_depth * 10, ICON_LEVEL);
    } else if (m == MAC_MOTION && !mac_lfo_routed(&trk[song.sel % NLIVE])) {
        draw_column(col, MAC_NAME[m], "NO LFO ROUTE", "", T_DIM, -1, ICON[m]);
    } else {
        x = mac_v[song.sel % NLIVE][(m - MAC_TIMBRE) % MAC_NPART];
        perf_signed(val, x);
        card_ctr_next = 1;
        draw_column(col, MAC_NAME[m % (MAC_N + 1u)], val, "", VAL(col), (x + 100) * 5, ICON[m % (MAC_N + 1u)]);
    }
}
static uint32_t mac_sig(void)
{
    uint32_t pi, m, h = 0;
    for (pi = 0; pi < NLIVE; pi++)
        for (m = 0; m < MAC_NPART; m++)
            h = (h ^ (uint8_t)mac_v[pi][m]) * 16777619u;
    return h;
}

static void perf_knob(uint32_t slot, int32_t s)
{
    mac_knob(mac_pick(slot & 3u), EN_K1 + (slot & 3u), s);
}
static void perf_kill_text(char *val, const char **unit, int32_t x)
{
    int32_t m = x < 0 ? -x : x;
    const char *u = "";
    if (!m) {
        str_cpy(val, "OFF", PV_LEN);
        *unit = u;
        return;
    }
    str_cpy(val, x < 0 ? "LP " : "HP ", PV_LEN);
    if (m <= PF_KILL) {
        int32_t k = m << 8, q = x > 0 ? (k * PF_UHR) >> 16 : PF_ULO - ((k * PF_ULR) >> 16);
        ru_hz(val + 3, &u, (20u * ru_pow2((uint32_t)q << 5) + 8192u) >> 14);
    } else if (m < 100) {
        ru_num(val + 3, ru_db10((uint32_t)(100 - m), 100u - PF_KILL), 1, 0);
        u = "dB";
    } else {
        str_cpy(val + 3, "SILENT", PV_LEN - 3);
    }
    *unit = u;
}
static void perf_signed(char *v, int32_t x)
{
    v[0] = x < 0 ? '-' : '+';
    fmt_int(v + (x != 0), x < 0 ? -x : x);
}
static void perf_cards(void)
{
    uint32_t c;
    for (c = 0; c < 4u; c++)
        mac_card(c, mac_pick(c));
}
static int perf_foot(char *l, char *r)
{
    if (!ui.perf || cur_page()->scope != SC_PERF)
        return 0;
    str_cpy(l, "SELECT = BALANCE", 24);
    str_cpy(r, "ALGORITHM = ", 24);
    str_cpy(r + str_len(r), morph.target == MT_BOTH ? "BOTH" : song.sel ? "PART 2" : "PART 1", 24 - str_len(r));
    return 1;
}
static uint32_t perf_sig(void)
{
    uint32_t h = perf_places() * 2654435761u ^ perf_act * 40503u, k;
    for (k = 0; k < PF_KEYS; k++)
        h = (h ^ (uint32_t)perf_can(k)) * 16777619u;
    return (h ^ ((uint32_t)(uint8_t)perf_space | (uint32_t)(uint8_t)perf_filt << 8 | (uint32_t)(uint8_t)perf_depth << 16) * 0x9E3779B1u) + mac_sig() * 31u + mac_pick(0) + mac_pick(1) * 9u + mac_pick(2) * 81u + mac_pick(3) * 729u;
}
static void graph_perf(void)
{
    box_t b[PF_KEYS];
    uint32_t p, held = perf_places();
    for (p = 0; p < PF_KEYS; p++) {
        b[p].name = PF_NAME[p];
        b[p].key = 0;
        b[p].big = (uint8_t)!((PF_SMALL >> p) & 1u);
        b[p].state = (uint8_t)(!perf_can(p) ? LS_DIM : !((held >> p) & 1u) ? LS_OFF
                             : (PF_Q >> p) & 1u && !((perf_act >> p) & 1u) ? LS_WAIT : LS_HELD);
    }
    box_grid(UT_BOX_PF_Y0, 4u, 4u, UT_BOX_PF_DY, UT_BOX_PF_H, b);
}
static uint32_t perf_key_leds(uint32_t *mid)
{
    uint32_t k, lit = kb_perf | (((fm1_in.notes & ~kb_layer) | play_leds()) & ~PF_WHITE), m = 0;
    if (mid) {
        for (k = 0; k < 27u; k++)
            if (((PF_WHITE >> k) & 1u) && key_place(k) < PF_KEYS && !(key_place(k) & 3u))
                m |= 1u << k;
        *mid = m & ~lit;
    }
    return lit;
}

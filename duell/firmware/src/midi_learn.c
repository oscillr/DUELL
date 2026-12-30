/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define ML_N MAP_LEARN_MAX
static volatile uint8_t *const ml_io = ui.ml.io;

static uint32_t map_pk(uint32_t l)
{
    uint32_t r = MAP_RULE(l);
    if (MAP_WHO(l) == MAP_W_LEARNED)
        return r + 1u;
    return r == MAP_R_PART1 ? 1u : r == MAP_R_PART2 ? 2u : 0u;
}
static void map_put(uint32_t cc, uint32_t l)
{
    (void)map_line(cc);
    fm1_irq_off();
    midi_map[cc] = (uint16_t)l;
    fm1_irq_on();
}
static uint32_t map_default(uint32_t cc) { return cc < MAP_N ? MIDI_MAP_DEFAULTS[cc] : MAP_EMPTY; }
static uint32_t map_find(uint32_t code, uint32_t pk, uint32_t skip)
{
    uint32_t cc, l;
    for (cc = 0; cc < MAP_N; cc++)
        if (cc != skip && !MAP_IS_EMPTY(l = map_line(cc)) && !MAP_IS_LOCKED(l) && MAP_TARGET(l) == code && map_pk(l) == pk)
            return cc;
    return MAP_N;
}
static uint8_t ml_act;
static uint32_t ml_count(void)
{
    uint32_t cc, n = 0;
    for (cc = 0; cc < MAP_N; cc++)
        n += MAP_WHO(map_line(cc)) == MAP_W_LEARNED && !MAP_IS_EMPTY(map_line(cc));
    return n;
}
static uint32_t ml_nth(uint32_t n)
{
    uint32_t cc;
    for (cc = 0; cc < MAP_N; cc++)
        if (MAP_WHO(map_line(cc)) == MAP_W_LEARNED && !MAP_IS_EMPTY(map_line(cc)) && !n--)
            return cc;
    return MAP_N;
}
static uint32_t ml_cc_of(uint32_t k, uint32_t id)
{
    uint32_t cc = map_find(id, k + 1u, MAP_N);
    return cc < MAP_N ? cc + 1u : 0u;
}
static void map_unmap(uint32_t cc, uint32_t restore)
{
    uint32_t d = map_default(cc);
    if (restore && !MAP_IS_EMPTY(d) && !MAP_IS_LOCKED(d) && map_find(MAP_TARGET(d), map_pk(d), cc) >= MAP_N) {
        map_put(cc, d);
        return;
    }
    map_put(cc, MAP_EMPTY | (MAP_IS_EMPTY(d) ? 0u : MAP_CLEARED));
}

static const char *const MAP_ACT_NAME[MAP_T_ACT_END - MAP_T_MORPH] = {
    "MORPH", "ROLL A", "ROLL B", "UNDO", "ROLL", "MORPH AMOUNT", "MORPH TARGET", "MORPH SMART", "MORPH ARP", "MORPH PITCH", "MODE", "-", "XFADE",
    "SPLIT NOTE", "CUTOFF", "RESONANCE",
    "TIMBRE", "ENV MACRO", "FILTER MACRO", "CHARACTER", "MOTION", "SPACE", "KILL"};
static const char *const MAP_X_NAME[NX] = {"ROUTE", "LINK", "TWIN KEY TRK", "ENV TO TWIN CUTOFF", "LFO 1 TO TWIN CUTOFF", "LFO 2 TO TWIN CUTOFF", "SUB LEVEL",
                                           "SUB OCTAVE", "SUB WAVE", "ANALOG DRIFT", "CYCLE MODE", "CYCLE RISE", "CYCLE FALL", "CYCLE CURVE",
                                           "CYCLE SYNC", "AMP ENV TO SATURATION", "FILTER ENV TO FILTER BLEND", "FILTER ENV TO FILTER DRIVE", "FILTER ENV TO MULTI RES", "CYCLE TO TWIN CUTOFF", "CYCLE TO PAN", "CYCLE TO PITCH",
                                           "LFO 2 TO TWIN RES", "LFO 2 TO MULTI MODE", "LFO 2 TO FILTER BLEND", "LFO 1 LEVEL", "LFO 2 LEVEL", "STRUM", "SUB CLEAN", "BASS GUARD", "UNISON",
                                           "-", "OSC 1 WAVE", "OSC 2 WAVE", "OSC 3 WAVE", "SYNC / RING", "DRIVE", "NOISE COLOR", "NOISE LEVEL",
                                           "SLOT 9 SOURCE", "SLOT 9 DESTINATION", "SLOT 9 AMOUNT", "SLOT 10 SOURCE", "SLOT 10 DESTINATION", "SLOT 10 AMOUNT",
                                           "SLOT 11 SOURCE", "SLOT 11 DESTINATION", "SLOT 11 AMOUNT", "SLOT 12 SOURCE", "SLOT 12 DESTINATION", "SLOT 12 AMOUNT"};
static void map_name(uint32_t l, char *b)
{
    uint32_t code = MAP_TARGET(l), k = MAP_WHO(l) == MAP_W_LEARNED ? MAP_RULE(l) : MAP_RULE(l) == MAP_R_PART1 ? 0u : MAP_RULE(l) == MAP_R_PART2 ? 1u : trk_index(TSEL);
    const char *s = 0;
    b[0] = 0;
    if (MAP_WHO(l) == MAP_W_LEARNED) {
        b[0] = 'T';
        b[1] = (char)('1' + k);
        b[2] = ' ';
        b[3] = 0;
    }
    if (code < P_COUNT) {
        s = code == P_TWTYPE ? "TWIN TYPE" : code == P_CUT2 ? "TWIN CUTOFF" : code == P_RES2 ? "TWIN RES" : code == P_DRV2 ? "DRIVE" : code == P_BLEND ? "BLEND" : 0;
        if (s)
            str_cpy(b + str_len(b), s, 40u - str_len(b));
        else
            ev_name(&trk[k % NTRK], code, b + str_len(b));
    } else if (code >= XW_BASE && code < XW_BASE + NX) {
        str_cpy(b + str_len(b), MAP_X_NAME[code - XW_BASE], 40u - str_len(b));
    } else if (code >= MAP_T_MORPH && code < MAP_T_ACT_END) {
        str_cpy(b + str_len(b), MAP_ACT_NAME[code - MAP_T_MORPH], 40u - str_len(b));
    } else if (code >= MAP_T_G0 && code < MAP_T_G0 + G_COUNT) {
        desc_said(&GP[code - MAP_T_G0], b + str_len(b), 40u - str_len(b));
    } else {
        str_cpy(b + str_len(b), "-", 40u - str_len(b));
    }
}

static int map_code_ok(uint32_t code)
{
    return code < P_COUNT || (code >= XW_BASE && code < XW_BASE + NX) || (code >= MAP_T_MORPH && code < MAP_T_ACT_END && code != MAP_T_SPARE_BAL) ||
           (code >= MAP_T_G0 && code < MAP_T_G0 + G_COUNT);
}
static int map_rule_ok(uint32_t code, uint32_t rule)
{
    if ((code >= MAP_T_MODE && code <= MAP_T_SPLIT) || code == MAP_T_SPACE || code == MAP_T_KILL || code >= MAP_T_G0)
        return rule == MAP_R_GLOBAL;
    if (code >= MAP_T_TARGET && code <= MAP_T_PITCH)
        return rule == MAP_R_CHANNEL || rule == MAP_R_GLOBAL;
    return rule != MAP_R_GLOBAL;
}
static int card_hidden_vp(const int16_t *vp);
static void map_target_info(uint32_t code, const track_t *t, map_info_t *r)
{
    r->kind = MAP_K_CONTINUOUS;
    r->saved = MAP_S_PATCH;
    r->automation = r->inert = 0;
    if (code < P_COUNT) {
        const param_desc_t *d = track_desc(t, code);
        r->kind = d->max - d->min == 1 || d->names == N_ORDER ? MAP_K_SWITCH : d->fmt == F_ENUM ? MAP_K_STEPPED : MAP_K_CONTINUOUS;
        r->saved = code == P_LEVEL || code == P_PAN || code == P_MUTE ? MAP_S_MULTI : MAP_S_PATCH;
        r->automation = (uint8_t)motion_param(code);
        r->inert = d->max <= d->min || !d->label || d->label[0] == '-' || code == P_DKSRC ||
                   ((code == P_IA || code == P_IB || code == P_IC || code == P_IMIX) && !t->p[P_ITYPE]) || card_hidden_vp(&t->p[code]);
        if (code == P_TWTYPE || code == P_CUT2 || code == P_RES2 || code == P_DRV2 || code == P_BLEND) {
            r->kind = code == P_TWTYPE ? MAP_K_STEPPED : MAP_K_CONTINUOUS;
            r->inert = (code != P_TWTYPE && !t->p[P_TWTYPE]) || (code == P_BLEND && !XV(t, X_ROUTE));
        }
    } else if (code >= XW_BASE && code < XW_BASE + NX) {
        uint32_t k = code - XW_BASE;
        r->kind = k == X_ROUTE || k == X_LINK || k == X_CYMODE || k == X_CYSYNC || k == X_BGUARD ? MAP_K_SWITCH : k == X_SUBOCT || k == X_SUBWAVE || k == X_UNI || (k >= X_OW1 && k <= X_OSYNC) ? MAP_K_STEPPED : MAP_K_CONTINUOUS;
        r->inert = k >= NX || (k <= X_LFO2 && !t->p[P_TWTYPE]) || (k == X_E2BLD || k == X_E2DRV || k == X_CYCUT2 || k == X_L2RES2 || k == X_L2BLD ? !t->p[P_TWTYPE] : 0) || (((k >= X_SUBOCT && k <= X_SUBWAVE) || k == X_SUBCLEAN) && !XV(t, X_SUBLVL)) || (X_ANALOG(k) && ENGINES[eng_idx(t->eng_req)] != &ENG_ANALOG) ||
                   (k == X_NCOL && !XV(t, X_NLVL)) || card_hidden_vp(&XV(t, k));
    } else if (code >= MAP_T_G0 && code < MAP_T_G0 + G_COUNT) {
        const param_desc_t *d = &GP[code - MAP_T_G0];
        r->kind = d->fmt == F_ENUM ? MAP_K_STEPPED : MAP_K_CONTINUOUS;
        r->saved = MAP_S_MULTI;
        r->inert = (uint8_t)card_hidden_vp(&song.g[code - MAP_T_G0]);
    } else {
        r->saved = code >= MAP_T_TARGET && code <= MAP_T_PITCH ? MAP_S_DEVICE : MAP_S_MULTI;
        r->kind = code == MAP_T_ROLL_A || code == MAP_T_ROLL_B || code == MAP_T_UNDO || code == MAP_T_ROLL ? MAP_K_ACTION :
                  code == MAP_T_TARGET || code == MAP_T_MODE ? MAP_K_STEPPED : code >= MAP_T_SMART && code <= MAP_T_PITCH ? MAP_K_SWITCH : MAP_K_CONTINUOUS;
        if (code == MAP_T_CUTOFF_SMART || code == MAP_T_RES_SMART) {
            r->saved = MAP_S_PATCH;
            r->automation = 1;
            r->inert = !(MIDI_CC_ENG[eng_idx(t->eng_req)] >> (code == MAP_T_CUTOFF_SMART ? 4 : 0) & 15u);
        } else if (code == MAP_T_XFADE || code == MAP_T_SPLIT) {
            r->inert = duell_mode != DM_LAYER;
        }
    }
}

static uint32_t map_set(uint32_t cc, uint32_t code, uint32_t rule, uint32_t who, uint32_t force, char *name)
{
    uint32_t l, cur, j, pk, n, cc2;
    if (cc >= MAP_N || (who != MAP_W_TYPED && who != MAP_W_LEARNED) || !map_code_ok(code) || rule > 3u)
        return MAP_E_BAD;
    if (who == MAP_W_LEARNED ? (rule >= NTRK || code >= MAP_T_MORPH) : !map_rule_ok(code, rule))
        return MAP_E_BAD;
    if (MAP_LOCKED_CC(cc))
        return MAP_E_LOCKED;
    l = MAP_LINE(code, rule, who);
    pk = map_pk(l);
    cur = map_line(cc);
    if (!MAP_IS_EMPTY(cur) && !(MAP_TARGET(cur) == code && map_pk(cur) == pk) && !force) {
        if (name)
            map_name(cur, name);
        return MAP_E_CONFLICT;
    }
    j = map_find(code, pk, cc);
    if (who == MAP_W_LEARNED) {
        for (n = cc2 = 0; cc2 < MAP_N; cc2++)
            n += cc2 != cc && cc2 != j && MAP_WHO(map_line(cc2)) == MAP_W_LEARNED && !MAP_IS_EMPTY(map_line(cc2));
        if (n >= ML_N)
            return MAP_E_FULL;
    }
    if (j < MAP_N)
        map_unmap(j, MAP_WHO(map_line(j)) == MAP_W_LEARNED);
    map_put(cc, l);
    return MAP_OK;
}
static uint32_t map_clear(uint32_t cc)
{
    uint32_t l;
    if (cc >= MAP_N)
        return MAP_E_BAD;
    if (MAP_LOCKED_CC(cc))
        return MAP_E_LOCKED;
    l = map_line(cc);
    if (!MAP_IS_EMPTY(l))
        map_put(cc, MAP_EMPTY | MAP_CLEARED);
    return MAP_OK;
}
static void map_reset(void)
{
    uint32_t cc;
    for (cc = 0; cc < MAP_N; cc++)
        map_put(cc, MIDI_MAP_DEFAULTS[cc]);
}
static void map_sanitize(void)
{
    uint32_t cc, l, n = 0;
    for (cc = 0; cc < MAP_N; cc++) {
        l = midi_map[cc];
        if (MAP_LOCKED_CC(cc)) {
            l = MAP_LINE(MAP_T_LOCKED, 0, MAP_W_LOCKED);
        } else if (MAP_WHO(l) == MAP_W_LOCKED || !(map_code_ok(MAP_TARGET(l)) &&
                   (MAP_WHO(l) == MAP_W_LEARNED ? MAP_RULE(l) < NTRK && MAP_TARGET(l) < MAP_T_MORPH : map_rule_ok(MAP_TARGET(l), MAP_RULE(l))))) {
            l = MAP_EMPTY | (l & MAP_CLEARED);
        } else if (map_find(MAP_TARGET(l), map_pk(l), cc) < cc) {
            l = MAP_EMPTY | MAP_CLEARED;
        }
        if (MAP_WHO(l) == MAP_W_LEARNED && !MAP_IS_EMPTY(l) && ++n > ML_N)
            l = MAP_EMPTY | MAP_CLEARED;
        midi_map[cc] = (uint16_t)l;
    }
    midi_map_ready = 1;
}
static uint8_t map_old;
static void map_analog(const uint8_t *was)
{
    static const uint8_t TO[7] = {XW_BASE + X_OW1, P_E3, P_E4, XW_BASE + X_NLVL, P_E7, P_E5, XW_BASE + X_ODRV};
    uint32_t cc, l, k, w;
    for (cc = 0; map_old && cc < MAP_N; cc++) {
        l = midi_map[cc];
        k = MAP_TARGET(l) - P_E0;
        w = was[MAP_WHO(l) == MAP_W_LEARNED ? MAP_RULE(l) & 1u : MAP_RULE(l) == MAP_R_PART2];
        if (k < 7u && !MAP_IS_LOCKED(l) && (w == ENGI_ANALOG + 1u || (w == ENGI_TRIO + 1u && !k)))
            midi_map[cc] = (uint16_t)((l & ~0x3FFu) | TO[k]);
    }
    map_old = 0;
}
static void map_merge_new(void)
{
    uint32_t cc, d;
    for (cc = 0; cc < MAP_N; cc++)
        if (MAP_IS_EMPTY(midi_map[cc]) && !(midi_map[cc] & MAP_CLEARED) && !MAP_IS_EMPTY(d = map_default(cc)) && !MAP_IS_LOCKED(d) &&
            map_find(MAP_TARGET(d), map_pk(d), cc) >= MAP_N)
            midi_map[cc] = (uint16_t)d;
}

static uint32_t ml_row_code, ml_row_rule;
static uint8_t ml_row_on;
static uint8_t ml_conflict_cc;
static char ml_conflict_txt[56];
static uint32_t ml_learn_f(uint32_t cc, uint32_t k, uint32_t id, uint32_t force, char *name)
{
    uint32_t r;
    if (k >= NTRK || !(id < P_COUNT || (id >= XW_BASE && id < XW_BASE + NX)))
        return 2;
    r = map_set(cc, id, k, MAP_W_LEARNED, force, name);
    return r == MAP_OK ? 1u : r == MAP_E_FULL ? 0u : r == MAP_E_CONFLICT ? 3u : 2u;
}
static uint32_t ml_learn(uint32_t cc, uint32_t k, uint32_t id) { return ml_learn_f(cc, k, id, 0, 0); }
#define ML_NOCC 0x80u
static int ml_drop(uint32_t cc, uint32_t k, uint32_t id)
{
    uint32_t i, l, gone = 0;
    for (i = 0; i < MAP_N; i++)
        if (MAP_WHO(l = map_line(i)) == MAP_W_LEARNED && !MAP_IS_EMPTY(l) && (i == cc || (MAP_TARGET(l) == id && MAP_RULE(l) == k))) {
            map_unmap(i, 1);
            gone = 1;
        }
    return gone;
}

static int ml_clear_all(void)
{
    uint32_t i, n = 0, l;
    for (i = 0; i < MAP_N; i++)
        if (MAP_WHO(l = map_line(i)) == MAP_W_LEARNED && !MAP_IS_EMPTY(l)) {
            map_unmap(i, 1);
            n++;
        }
    if (n) {
        ui.foot_sig = 0;
        settings_save();
    }
    return n != 0u;
}
static void ml_off(void)
{
    ui.ml.on = ui.ml.pick = 0;
    ml_arm = 0;
    ml_heard = 0;
    ml_row_on = 0;
    ml_conflict_cc = 0;
    ui.foot_sig = 0;
}
static void ml_toggle(void)
{
    if (ui.ml.on) {
        ml_off();
        ui_message("LEARN DONE");
        return;
    }
    ui.ml.on = 1;
    ui.ml.pick = 0;
    ml_heard = 0;
    ui_message("MIDI LEARN ON");
}
static void ml_knob(const track_t *t, uint32_t id)
{
    if (!ui.ml.on || id >= EXT_P_LEN)
        return;
    ml_row_on = 0;
    ml_conflict_cc = 0;
    ui.ml.trk = (uint8_t)trk_index(t);
    ui.ml.id = (uint8_t)id;
    ui.ml.pick = 1;
    ml_heard = 0;
    ml_arm = 1;
}
static void ml_arm_row(uint32_t code, uint32_t rule)
{
    ml_row_on = 1;
    ml_row_code = code;
    ml_row_rule = rule;
    ui.ml.on = ui.ml.pick = 1;
    ui.ml.trk = (uint8_t)(rule == MAP_R_PART2 ? 1u : 0u);
    ui.ml.id = (uint8_t)(code < P_COUNT ? code : 0u);
    ml_heard = 0;
    ml_arm = 1;
    ui.foot_sig = 0;
}
static void ml_name(char *b)
{
    if (ml_row_on) {
        map_name(MAP_LINE(ml_row_code, ml_row_rule, MAP_W_TYPED), b);
        return;
    }
    b[0] = 'T';
    b[1] = (char)('1' + ui.ml.trk);
    b[2] = ' ';
    if (ui.ml.id >= XW_BASE)
        map_name(MAP_LINE(ui.ml.id, ui.ml.trk, MAP_W_LEARNED), b);
    else
        ev_name(&trk[ui.ml.trk % NTRK], ui.ml.id, b + 3);
}
static void ml_refused(uint32_t cc, const char *owner)
{
    char a[12];
    a[0] = 'C';
    a[1] = 'C';
    fmt_int(a + 2, (int32_t)cc);
    str_cpy(a + str_len(a), " IS ", 5);
    ui_say(a, owner);
    ml_conflict_cc = (uint8_t)(cc + 1u);
    str_cpy(ml_conflict_txt, a, sizeof ml_conflict_txt);
    str_cpy(ml_conflict_txt + str_len(ml_conflict_txt), owner, sizeof ml_conflict_txt - str_len(ml_conflict_txt));
    ui.foot_sig = 0;
}
static void ml_poll(void)
{
    uint32_t cc = ml_heard, r;
    char a[12], b[40];
    if (!cc)
        return;
    ml_heard = 0;
    if (!ui.ml.on || !ui.ml.pick)
        return;
    cc--;
    if (ml_row_on) {
        r = map_set(cc, ml_row_code, ml_row_rule, MAP_W_TYPED, 0, b);
        if (r == MAP_E_CONFLICT) {
            ml_refused(cc, b);
            return;
        }
        if (r != MAP_OK) {
            ui_message("CC NOT LEARNABLE");
            return;
        }
    } else {
        r = ml_learn_f(cc, ui.ml.trk, ui.ml.id, 0, b);
        if (r == 3u) {
            ml_refused(cc, b);
            return;
        }
        if (r != 1u) {
            ui_message(r ? "CC NOT LEARNABLE" : "LEARN FULL");
            return;
        }
    }
    a[0] = 'C';
    a[1] = 'C';
    fmt_int(a + 2, (int32_t)cc);
    str_cpy(a + str_len(a), " -> ", 5);
    ml_name(b);
    ui_say(a, b);
    ui.ml.pick = 0;
    ml_arm = 0;
    if (ml_row_on)
        ml_off();
    ui.foot_sig = 0;
    ml_conflict_cc = 0;
    settings_save();
}
static void ml_oct(uint32_t oct)
{
    char b[40];
    if (oct & 2u) {
        ml_off();
        ui_message("LEARN DONE");
    } else if (oct & 1u) {
        if (!ui.ml.pick || ml_row_on || !ml_drop(ML_NOCC, ui.ml.trk, ui.ml.id)) {
            ui_message(ui.ml.pick ? "NO CC TO CLEAR" : "TURN A KNOB");
            return;
        }
        ml_name(b);
        ui_say(b, " CC CLEARED");
        ml_conflict_cc = 0;
        ui.foot_sig = 0;
        settings_save();
    }
}
static void ml_line(char *b)
{
    uint32_t cc;
    if (!ui.ml.pick) {
        str_cpy(b, "LEARN: TURN A KNOB", 24);
        return;
    }
    if (ml_conflict_cc) {
        str_cpy(b, ml_conflict_txt, 56);
        return;
    }
    ml_name(b);
    cc = ml_row_on ? 0u : ml_cc_of(ui.ml.trk, ui.ml.id);
    if (!cc) {
        str_cpy(b + str_len(b), ": SEND A CC", 16);
        return;
    }
    str_cpy(b + str_len(b), " = CC", 6);
    fmt_int(b + str_len(b), (int32_t)cc - 1);
}

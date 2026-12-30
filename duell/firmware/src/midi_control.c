/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI control contribution by ChanceTheMaker (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
typedef struct {
    int16_t bend;
    uint8_t wheel, pedal, targets;
    uint8_t owned[NTRK];
    uint8_t ready, semis, cents;
    uint8_t rpn_msb, rpn_lsb;
    uint8_t bank_msb, bank_lsb;
} midi_channel_t;
static midi_channel_t midi_ch[16];
static uint8_t midi_sel_on[16][64];
_Static_assert(NPART < 8, "midi_control.c: a key's track + 1 is 3 bits");
static uint32_t midi_note_get(uint32_t ch, uint32_t note) { return (midi_sel_on[ch][note >> 1] >> ((note & 1u) << 2)) & 15u; }
static void midi_note_put(uint32_t ch, uint32_t note, uint32_t v)
{
    uint32_t sh = (note & 1u) << 2;
    midi_sel_on[ch][note >> 1] = (uint8_t)((midi_sel_on[ch][note >> 1] & ~(15u << sh)) | (v & 15u) << sh);
}
#define MIDI_OWNER(v) ((v) & 7u)
static uint16_t midi_owners[NTRK];
#define MIDI_PEDAL_NOTE 8u

static midi_channel_t *midi_channel(uint32_t ch)
{
    midi_channel_t *c = &midi_ch[ch];
    if (!c->ready) {
        c->semis = 2;
        c->rpn_msb = c->rpn_lsb = 127;
        c->ready = 1;
    }
    return c;
}

static uint32_t midi_targets(uint32_t ch)
{
    return midi_channel(ch)->targets | (1u << trk_index(midi_track(ch)));
}

static void midi_expression_1(track_t *t, const midi_channel_t *c)
{
    int32_t range = ((int32_t)c->semis * 100 + c->cents) * 256 / 100;
    midi_bend_target[trk_index(t)] = (int32_t)c->bend * range / (c->bend < 0 ? 8192 : 8191);
    mod_bend[trk_index(t)] = c->bend;
}
static void midi_expression(track_t *t, const midi_channel_t *c)
{
    midi_expression_1(t, c);
    if (duell_mode == DM_LAYER && t == trk)
        midi_expression_1(&trk[1], c);
}

static void __attribute__((noinline)) midi_sus(uint32_t ch, uint32_t on)
{
    uint32_t i, mask = on ? midi_targets(ch) : 0u;
    if (duell_mode == DM_LAYER && (mask & 1u))
        mask |= 2u;
    for (i = 0; i < NTRK; i++)
        mod_sus[i] = (uint16_t)((mod_sus[i] & ~(1u << ch)) | ((mask >> i) & 1u) << ch);
}
static void midi_expression_channel(uint32_t ch)
{
    uint32_t i, mask = midi_targets(ch);
    for (i = 0; i < NPART; i++)
        if (mask & (1u << i))
            midi_expression(&trk[i], midi_channel(ch));
}

static int midi_note_held(const track_t *t, uint32_t note)
{
    uint32_t ch, id = trk_index(t) + 1u, own = duell_mode == DM_LAYER && id == 2u ? 1u : id;
    for (ch = 0; ch < 16u; ch++)
        if (MIDI_OWNER(midi_note_get(ch, note)) == own && !mchord_of(ch, note, id))
            return 1;
    return mchord_held(id, note);
}

static int midi_local_held(const track_t *t, uint32_t note)
{
    uint32_t k, i;
    for (k = 0; k < 27u; k++) {
        if (kb_chn[k] && kb_trk[k] == trk_index(t))
            for (i = 0; i < kb_chn[k]; i++)
                if (kb_chord[k][i] == note)
                    return 1;
        if (t == &trk[1] && kb_chn2[k])
            for (i = 0; i < kb_chn2[k]; i++)
                if (kb_chord2[k][i] == note)
                    return 1;
    }
    return 0;
}

static void midi_release(uint32_t ch, uint32_t note)
{
    uint32_t id = MIDI_OWNER(midi_note_get(ch, note));
    midi_note_put(ch, note, 0);
    if (id) {
        midi_owners[id - 1u]--;
        if (!--midi_ch[ch].owned[id - 1u])
            midi_ch[ch].targets &= (uint8_t)~(1u << (id - 1u));
    }
    if (id) {
        mchord_t *m = mchord_of(ch, note, id);
        uint8_t nn[CHORD_MAX];
        uint32_t n = 1, i;
        nn[0] = (uint8_t)note;
        if (m) {
            n = m->n;
            for (i = 0; i < n; i++)
                nn[i] = m->note[i];
            m->id = 0;
        }
        for (i = 0; i < n; i++)
            if (!midi_local_held(&trk[id - 1u], nn[i]))
                input_off(&trk[id - 1u], nn[i]);
        if (duell_mode == DM_LAYER && id == 1u) {
            mchord_t *m2 = mchord_of(ch, note, 2u);
            n = 1;
            nn[0] = (uint8_t)note;
            if (m2) {
                n = m2->n;
                for (i = 0; i < n; i++)
                    nn[i] = m2->note[i];
                m2->id = 0;
            }
            for (i = 0; i < n; i++)
                if (!midi_local_held(&trk[1], nn[i]))
                    input_off(&trk[1], nn[i]);
        }
    }
}

static void mchord_tone(mchord_t *m, uint32_t i)
{
    track_t *t = &trk[(m->id - 1u) % NTRK];
    uint32_t x = m->note[i];
    if (!midi_note_held(t, x) && !midi_local_held(t, x)) {
        if (duell_mode == DM_LAYER)
            lay_input(t, x, m->vel);
        else
            input_on(t, x, m->vel);
    }
    m->n = (uint8_t)(i + 1u);
}

static uint32_t midi_trans(const track_t *t, uint32_t note)
{
    return (uint32_t)clamp((int32_t)note + t->p[P_TRANS], 0, 127);
}
static void midi_play(track_t *t, uint32_t ch, uint32_t note, uint32_t vel)
{
    uint8_t nn[CHORD_MAX];
    uint32_t n = chord_build(t, midi_trans(t, note), nn), i, f = 0, lay, rt, sb;
    if (n > 1u || nn[0] != note)
        for (f = 0; f < MCHORD_N && mchord[f].id; f++)
            ;
    if (f == MCHORD_N) {
        n = 1;
        nn[0] = (uint8_t)note;
    }
    lay = duell_mode == DM_LAYER && t == trk;
    rt = lay ? lay_route(note) : 3u;
    sb = n > 1u ? strum_blocks(t) : 0u;
    if ((rt & 1u) && sb) {
        mchord_t *m = &mchord[f];
        m->ch = (uint8_t)ch;
        m->src = (uint8_t)note;
        m->n = 0;
        m->tot = (uint8_t)n;
        m->vel = (uint8_t)vel;
        for (i = 0; i < n; i++)
            m->note[i] = nn[i];
        m->id = (uint8_t)(trk_index(t) + 1u);
        mchord_tone(m, 0);
        m->wait = (uint8_t)sb, strum_on = 1;
    } else if (rt & 1u) {
        for (i = 0; i < n; i++)
            if (!midi_note_held(t, nn[i]) && !midi_local_held(t, nn[i])) {
                if (lay)
                    lay_input(t, nn[i], vel);
                else
                    input_on(t, nn[i], vel);
            }
        if (n > 1u || nn[0] != note) {
            mchord_t *m = &mchord[f];
            m->ch = (uint8_t)ch;
            m->src = (uint8_t)note;
            m->n = m->tot = (uint8_t)n;
            m->wait = 0;
            m->vel = (uint8_t)vel;
            for (i = 0; i < n; i++)
                m->note[i] = nn[i];
            m->id = (uint8_t)(trk_index(t) + 1u);
        }
    }
    if (lay && (rt & 2u)) {
        track_t *t2 = &trk[1];
        n = chord_build(t2, midi_trans(t2, note), nn);
        f = 0;
        if (n > 1u || nn[0] != note)
            for (f = 0; f < MCHORD_N && mchord[f].id; f++)
                ;
        if (f == MCHORD_N) {
            n = 1;
            nn[0] = (uint8_t)note;
        }
        sb = n > 1u ? strum_blocks(t2) : 0u;
        if (sb) {
            mchord_t *m = &mchord[f];
            m->ch = (uint8_t)ch;
            m->src = (uint8_t)note;
            m->n = 0;
            m->tot = (uint8_t)n;
            m->vel = (uint8_t)vel;
            for (i = 0; i < n; i++)
                m->note[i] = nn[i];
            m->id = 2u;
            mchord_tone(m, 0);
            m->wait = (uint8_t)sb, strum_on = 1;
            return;
        }
        for (i = 0; i < n; i++)
            if (!midi_note_held(t2, nn[i]) && !midi_local_held(t2, nn[i]))
                lay_input(t2, nn[i], vel);
        if (n > 1u || nn[0] != note) {
            mchord_t *m = &mchord[f];
            m->ch = (uint8_t)ch;
            m->src = (uint8_t)note;
            m->n = m->tot = (uint8_t)n;
            m->wait = 0;
            m->vel = (uint8_t)vel;
            for (i = 0; i < n; i++)
                m->note[i] = nn[i];
            m->id = 2u;
        }
    }
}

static void midi_note_event(uint32_t ch, uint32_t note, uint32_t vel)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t id = MIDI_OWNER(midi_note_get(ch, note));
    if (vel) {
        track_t *t = midi_track(ch);
        if (id)
            midi_release(ch, note);
        midi_expression(t, c);
        if (t != TSEL && duell_mode != DM_LAYER)
            midi_hint = (uint8_t)(trk_index(t) + 1u);
        c->targets |= (uint8_t)(1u << trk_index(t));
        midi_play(t, ch, note, vel);
        midi_note_put(ch, note, trk_index(t) + 1u);
        midi_owners[trk_index(t)]++;
        c->owned[trk_index(t)]++;
    } else if (id) {
        if (c->pedal)
            midi_note_put(ch, note, midi_note_get(ch, note) | MIDI_PEDAL_NOTE);
        else
            midi_release(ch, note);
    }
}

static void midi_pedal_up(uint32_t ch)
{
    uint32_t note;
    midi_channel(ch)->pedal = 0;
    midi_sus(ch, 0);
    for (note = 0; note < 128u; note++)
        if (midi_note_get(ch, note) & MIDI_PEDAL_NOTE)
            midi_release(ch, note);
}

static void __attribute__((noinline)) midi_forget_track(uint32_t track)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        if (!(midi_ch[ch].targets & (1u << track)))
            continue;
        for (note = 0; note < 128u; note++)
            if (MIDI_OWNER(midi_note_get(ch, note)) == track + 1u)
                midi_note_put(ch, note, 0);
        midi_ch[ch].targets &= (uint8_t)~(1u << track);
        midi_ch[ch].owned[track] = 0;
    }
    midi_owners[track] = 0;
    mchord_forget(track);
    midi_bend_q8[track] = midi_bend_target[track] = 0;
    mod_bend[track] = 0;
}

static void midi_silence_track(uint32_t track)
{
    track_t *t = &trk[track];
    uint32_t i;
    trk_all_off(t);
    t->nheld = t->arp_phys = t->rh_n = 0;
    arp_forget(t);
    t->seq_n = t->seq_hold = t->slide_glide = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active)
            voice_kill(&t->v[i]);
    midi_forget_track(track);
}

static int midi_track_held(uint32_t track)
{
    uint32_t k;
    if (midi_owners[track])
        return 1;
    for (k = 0; k < 27u; k++)
        if ((fm1_in.notes & (1u << k)) && kb_trk[k] == track)
            return 1;
    return 0;
}

#include "midi_map.h"
#include "midi_map_defaults.h"
static uint16_t midi_map[MAP_N] __attribute__((section(".pool")));
static uint8_t midi_map_ready;
static void map_defaults(void)
{
    memcpy(midi_map, MIDI_MAP_DEFAULTS, sizeof midi_map);
    midi_map_ready = 1;
}
static uint32_t map_line(uint32_t cc)
{
    if (!midi_map_ready)
        map_defaults();
    return midi_map[cc & 127u];
}
#define MCC_UF 0xFFu
static const uint8_t MIDI_CC_ENG[NENGINES] = {
    MCC_UF, 0x00, MCC_UF, MCC_UF, 0x00, MCC_UF, MCC_UF, MCC_UF,
    0x00, MCC_UF, 0x00, MCC_UF, MCC_UF,
    0x00,
    MCC_UF,
};
#define MOVED_NEW 0x8000u
static volatile uint16_t midi_moved;
static void midi_moved_set(uint32_t code, uint32_t pi) { midi_moved = (uint16_t)(code | (pi & 31u) << 10 | MOVED_NEW); }
static void midi_cc_set(track_t *t, uint32_t id, uint32_t value)
{
    const param_desc_t *d = param_desc_of(eng_idx(t->eng_req), id);
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    if (id == P_AORDER)
        v = t->p[P_AMODE] == AM_SEQ_ID ? (t->p[id] & 1) | (int32_t)(value >> 5) << 1 : (t->p[id] & ~1) | (value > 63u);
    if (d->max <= d->min || t->p[id] == v || id == P_DKSRC)
        return;
    t->p[id] = (int16_t)v;
    midi_moved_set(id, trk_index(t));
    (void)motion_capture(t, id, (int16_t)v);
}
static const int8_t MAP_XRANGE[NX][2] = {
    {0, 1}, {0, 1}, {-63, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {0, 127}, {0, 2}, {0, 3}, {0, 127}, {0, 1}, {0, 127}, {0, 127}, {-64, 63}, {0, 1},
    {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {-64, 63}, {0, 127}, {0, 127}, {0, 100}, {0, 127}, {0, 1}, {0, 3},
    {0, 0}, {0, 8}, {0, 8}, {0, 8}, {0, 3}, {0, 127}, {0, 127}, {0, 127},
#define MSL {0, NELEM(N_MSRC) - 1}, {0, NELEM(N_MDST) - 1}, {-64, 63}
    MSL, MSL, MSL, MSL,
#undef MSL
};
static void midi_xv_set(track_t *t, uint32_t slot, uint32_t value)
{
    int32_t lo = MAP_XRANGE[slot][0], hi = MAP_XRANGE[slot][1], v = lo + ((int32_t)value * (hi - lo) + 63) / 127;
    if (hi > lo && XV(t, slot) != v) {
        XV(t, slot) = (int16_t)v;
        midi_moved_set(XW_BASE + slot, trk_index(t));
    }
}
static void midi_glob_put(uint32_t g, int32_t v)
{
    if (song.g[g] != v) {
        song.g[g] = (int16_t)v;
        midi_moved_set(MAP_T_G0 + g, 0u);
    }
}
static __attribute__((noinline)) void midi_glob_late(void)
{
    uint32_t k;
    for (k = 0; k < MG_NB; k++)
        if ((mod_glate_m >> k) & 1u)
            midi_glob_put(MG_ID[k], mod_glate[k]);
    mod_glate_m = 0;
}
static void midi_glob_set(uint32_t g, uint32_t value)
{
    const param_desc_t *d = &GP[g];
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    uint32_t k;
    if (d->max <= d->min)
        return;
    for (k = 0; k < MG_NB && mgs.on; k++)
        if (MG_ID[k] == g) {
            mod_glate[k] = (int16_t)v;
            mod_glate_m |= (uint8_t)(1u << k);
            return;
        }
    midi_glob_put(g, v);
}

static volatile uint8_t *const ml_io;
#define ml_arm (ml_io[0])
#define ml_heard (ml_io[1])
#define ml_free_cc(cc) (!MAP_LOCKED_CC(cc))

#define MQ_PART_ALL 0x7Fu
static uint8_t midi_morph_fired[16];
static void __attribute__((noinline)) midi_morph(uint32_t ch, uint32_t pi, uint32_t code, uint32_t value)
{
    uint32_t b;
    if (pi >= NSHOWN)
        return;
    if (code == MAP_T_MORPH) {
        morph_push(MQ_FADER, pi, value);
    } else if (code == MAP_T_AMOUNT) {
        morph_push(MQ_AMOUNT, pi, (value * 100u + 63u) / 127u);
    } else if (code == MAP_T_TARGET) {
        morph_push(MQ_TARGET, pi, value < 43u ? 0u : value < 86u ? 1u : 2u);
    } else if (code == MAP_T_ROLL) {
        uint32_t za = 1u << (MAP_T_ROLL - MAP_T_ROLL_A), zb = za << 1;
        if (value >= 43u)
            midi_morph_fired[ch] &= (uint8_t)~za;
        else if (!(midi_morph_fired[ch] & za)) {
            midi_morph_fired[ch] |= (uint8_t)za;
            morph_push(MQ_ROLL, pi, 0u);
        }
        if (value < 85u)
            midi_morph_fired[ch] &= (uint8_t)~zb;
        else if (!(midi_morph_fired[ch] & zb)) {
            midi_morph_fired[ch] |= (uint8_t)zb;
            morph_push(MQ_ROLL, pi, 1u);
        }
    } else if (code >= MAP_T_SMART) {
        morph_push(code == MAP_T_SMART ? MQ_SMART : code == MAP_T_ARP ? MQ_ARP : MQ_PITCH, pi, value >= 64u);
    } else {
        b = 1u << (code - MAP_T_ROLL_A);
        if (code == MAP_T_UNDO) {
            if (!value) {
                midi_morph_fired[ch] &= (uint8_t)~b;
            } else if (!(midi_morph_fired[ch] & b)) {
                midi_morph_fired[ch] |= (uint8_t)b;
                morph_push(MQ_UNDO, pi, value >= 64u);
            }
        } else if (value < 64u) {
            midi_morph_fired[ch] &= (uint8_t)~b;
        } else if (!(midi_morph_fired[ch] & b)) {
            midi_morph_fired[ch] |= (uint8_t)b;
            morph_push(MQ_ROLL, pi, code == MAP_T_ROLL_B);
        }
    }
}

static void mode_apply(void);
static int __attribute__((noinline)) midi_glob_act(uint32_t code, uint32_t value)
{
    if (code >= MAP_T_G0 && code < MAP_T_G0 + G_COUNT)
        midi_glob_set(code - MAP_T_G0, value);
    else if (code == MAP_T_XFADE)
        mix_xf = (uint8_t)((value * 100u + 63u) / 127u);
    else if (code == MAP_T_SPLIT)
        mix_split = (uint8_t)(value ? value + 1u : 0u);
    else if (code == MAP_T_MODE) {
        duell_mode_req = (uint8_t)(value < 43u ? DM_SPLIT : value < 86u ? DM_STEREO : DM_LAYER);
        mode_apply();
    } else if (code == MAP_T_SPACE || code == MAP_T_KILL)
        morph_push(MQ_MAC0 + code - MAP_T_TIMBRE, 0u, value);
    else
        return 0;
    if (code >= MAP_T_MODE && code <= MAP_T_SPLIT)
        midi_moved_set(code, 0u);
    return 1;
}
static int __attribute__((noinline)) midi_map_global(uint32_t cc, uint32_t value)
{
    uint32_t l = map_line(cc);
    if (MAP_RULE(l) != MAP_R_GLOBAL || MAP_WHO(l) == MAP_W_LOCKED || MAP_WHO(l) == MAP_W_LEARNED || (ml_io && ml_arm))
        return 0;
    return midi_glob_act(MAP_TARGET(l), value);
}

static void __attribute__((noinline)) midi_map_cc(uint32_t ch, track_t *ct, uint32_t cc, uint32_t value)
{
    uint32_t l = map_line(cc), code = MAP_TARGET(l), rule = MAP_RULE(l), id, e;
    track_t *t;
    if (MAP_IS_LOCKED(l))
        return;
    if (ml_io && ml_arm) {
        if (!ml_heard)
            ml_heard = (uint8_t)(cc + 1u);
        return;
    }
    if (MAP_IS_EMPTY(l))
        return;
    if (MAP_WHO(l) == MAP_W_LEARNED)
        t = &trk[rule];
    else if (rule == MAP_R_PART1 || rule == MAP_R_PART2)
        t = &trk[rule - MAP_R_PART1];
    else
        t = ct;
    if (code < P_COUNT) {
        midi_cc_set(t, code, value);
    } else if (code >= XW_BASE && code < XW_BASE + NX) {
        midi_xv_set(t, code - XW_BASE, value);
    } else if (code == MAP_T_CUTOFF_SMART || code == MAP_T_RES_SMART) {
        e = MIDI_CC_ENG[eng_idx(t->eng_req)] >> (code == MAP_T_CUTOFF_SMART ? 4 : 0) & 15u;
        if (!e)
            return;
        id = e == 15u ? (code == MAP_T_CUTOFF_SMART ? P_FREEA : P_FREEB) : P_E0 + e - 1u;
        midi_cc_set(t, id, value);
    } else if (code >= MAP_T_MORPH && code <= MAP_T_PITCH) {
        midi_morph(ch, trk_index(t), code, value);
    } else if (code >= MAP_T_TIMBRE && code <= MAP_T_MOTION) {
        morph_push(MQ_MAC0 + code - MAP_T_TIMBRE, trk_index(t), value);
    } else {
        (void)midi_glob_act(code, value);
    }
}

enum { MPRE_STANDARD, MPRE_CIRCUIT, MPRE_MPC, MPRE_N };
static const char *const MPRE_NAME[MPRE_N] = {"STANDARD", "CIRCUIT TRACKS", "MPC/FORCE"};
static volatile uint8_t midi_preset;
static uint8_t midi_note_up;
typedef struct { uint8_t cc; uint16_t code; } mpre_line_t;
static const mpre_line_t MPRE_LINES[MPRE_N - 1u][11] = {
    {{1, MAP_T_TIMBRE}, {2, MAP_T_MORPH}, {5, MAP_T_ENVELOPE}, {11, P_E2FLT}, {12, MAP_T_FILTER}, {13, P_FREEB}, {71, MAP_T_MOTION}, {74, MAP_T_CHARACTER}, {0, 0}},
    {{11, MAP_T_MORPH}, {1, MAP_T_FILTER}, {73, P_FREEB}, {75, MAP_T_CHARACTER}, {72, MAP_T_ENVELOPE}, {74, MAP_T_MOTION}, {67, MAP_T_TIMBRE}, {66, P_BLEND}, {65, MAP_T_KILL}, {64, MAP_T_SPACE}, {0, 0}},
};
static __attribute__((noinline)) int midi_preset_cc(uint32_t ch, uint32_t cc, uint32_t value)
{
    const mpre_line_t *l;
    track_t *t;
    if (midi_preset == MPRE_STANDARD || midi_preset >= MPRE_N || (ml_io && ml_arm))
        return 0;
    for (l = MPRE_LINES[midi_preset - 1u]; l->code && l->cc != cc; l++)
        ;
    if (!l->code)
        return 0;
    t = midi_track(ch);
    if (l->code < P_COUNT)
        midi_cc_set(t, l->code, value);
    else if (l->code == MAP_T_MORPH)
        midi_morph(ch, trk_index(t), MAP_T_MORPH, value);
    else
        morph_push(MQ_MAC0 + l->code - MAP_T_TIMBRE, l->code >= MAP_T_SPACE ? 0u : trk_index(t), value);
    return 1;
}
static void midi_control(uint32_t ch, uint32_t cc, uint32_t value)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t i, mask;
    if (midi_preset && midi_preset_cc(ch, cc, value))
        return;
    switch (cc) {
    case 1:
        c->wheel = (uint8_t)value;
        if (trk_index(midi_track(ch)) < NSHOWN)
            morph_push(MQ_FADER, duell_mode == DM_LAYER ? MQ_PART_ALL : trk_index(midi_track(ch)), value);
        break;
    case 0:
        c->bank_msb = (uint8_t)value;
        break;
    case 32:
        c->bank_lsb = (uint8_t)value;
        break;
    case 120:
        mask = midi_targets(ch);
        if (duell_mode == DM_LAYER && (mask & 1u))
            mask |= 2u;
        for (i = 0; i < NTRK; i++)
            if (mask & (1u << i))
                midi_silence_track(i);
        break;
    case 123:
        mask = midi_targets(ch);
        for (i = 0; i < 128u; i++)
            if (midi_note_get(ch, i))
                midi_note_event(ch, i, 0);
        for (i = 0; i < NTRK; i++)
            if ((mask & (1u << i)) && !midi_track_held(i)) {
                trk_all_off(&trk[i]);
                trk[i].nheld = trk[i].arp_phys = trk[i].rh_n = 0;
                arp_forget(&trk[i]);
            }
        break;
    case 121:
        c->bend = 0;
        c->wheel = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_morph_fired[ch] = 0;
        midi_expression_channel(ch);
        midi_pedal_up(ch);
        break;
    case 64:
        if (value >= 64u) {
            c->pedal = 1;
            midi_sus(ch, 1);
        } else
            midi_pedal_up(ch);
        break;
    case 101: c->rpn_msb = (uint8_t)value; break;
    case 100: c->rpn_lsb = (uint8_t)value; break;
    case 99: case 98:
        c->rpn_msb = c->rpn_lsb = 127;
        break;
    case 6: case 38:
        if (!c->rpn_msb && !c->rpn_lsb) {
            if (cc == 6u)
                c->semis = (uint8_t)(value > 24u ? 24u : value);
            else
                c->cents = (uint8_t)(value > 99u ? 99u : value);
            midi_expression_channel(ch);
        }
        break;
    default:
        midi_map_cc(ch, midi_track(ch), cc, value);
        break;
    }
}

#define PCQ_N 8u
#define PCQ_MULTI 0xFFu
static volatile uint32_t pcq_buf[PCQ_N];
static volatile uint8_t pcq_w, pcq_r;
static void __attribute__((noinline)) midi_pc(uint32_t ch, uint32_t prog)
{
    const midi_channel_t *c = midi_channel(ch);
    uint32_t bank = (uint32_t)c->bank_msb << 7 | c->bank_lsb, pi = trk_index(midi_track(ch)), w = pcq_w;
    if (duell_mode == DM_LAYER) {
        if (bank || prog >= MU_SLOTS)
            return;
        pi = PCQ_MULTI;
    } else if (pi >= NSHOWN || bank > 1u || (bank && prog >= UP_SLOTS)) {
        return;
    }
    if ((uint8_t)(w - pcq_r) >= PCQ_N)
        return;
    pcq_buf[w % PCQ_N] = pi | prog << 8 | bank << 16;
    pcq_w = (uint8_t)(w + 1u);
}

static void __attribute__((noinline)) midi_route_block(void)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        midi_channel_t *c = midi_channel(ch);
        if (midi_in_block(ch)) {
            midi_expression(midi_track(ch), c);
            continue;
        }
        for (note = 0; note < 128u; note++)
            if (midi_note_get(ch, note))
                midi_release(ch, note);
        c->pedal = c->wheel = 0;
        midi_sus(ch, 0);
        c->bend = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_morph_fired[ch] = 0;
    }
}

static void __attribute__((noinline)) midi_event(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    if (st == 0xB0u && midi_map_global(d1, d2))
        return;
    if ((st == 0x90u || st == 0x80u) &&
        duck_note(ch, d1, st == 0x90u && d2, song.g[G_ROUTE] == 1 ? 1u : duell_mode == DM_LAYER ? ch == midi_pch[0] : (uint32_t)midi_in_block(ch)))
        return;
    if (song.g[G_ROUTE] != 1 && !midi_in_block(ch))
        return;
    if (duell_mode == DM_LAYER && song.g[G_ROUTE] != 1 && ch != midi_pch[0])
        return;
    if (st == 0x90u || st == 0x80u) {
        uint32_t i;
        for (i = 0; i < NTRK && !midi_owners[i]; i++)
            ;
        if (i == NTRK)
            midi_note_up = midi_preset == MPRE_MPC ? 24u : 0u;
        if (d1 + midi_note_up > 127u)
            return;
        midi_note_event(ch, d1 + midi_note_up, st == 0x90u ? d2 : 0);
    } else if (st == 0xE0u) {
        midi_channel(ch)->bend = (int16_t)((int32_t)(d1 | (d2 << 7)) - 8192);
        midi_expression_channel(ch);
    } else if (st == 0xB0u) {
        mod_midi(midi_track(ch), st, d1, d2);
        if (duell_mode == DM_LAYER)
            mod_midi(&trk[1], st, d1, d2);
        midi_control(ch, d1, d2);
    } else if (st == 0xC0u) {
        midi_pc(ch, d1);
    } else if (st == 0xD0u) {
        mod_midi(midi_track(ch), st, d1, d2);
        if (duell_mode == DM_LAYER)
            mod_midi(&trk[1], st, d1, d2);
    }
}

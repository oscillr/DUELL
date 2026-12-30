/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* * MIT: phys_dsp.c) and Rings' sympathetic strings (Emilie Gillet; MIT: phys_symp.c); this file is the */
#include "phys_dsp.c"
#include "phys_symp.c"

enum { PM_MODAL, PM_STRING, PM_MEMB, PM_SYMP, PM_COUNT };
#define PHYS_POLY 3
static const int32_t PHYS_GAIN[PM_COUNT] = {28000, 12000, 90000, 12000};

typedef struct {
    uint8_t model;
    uint16_t o_exc;
    union {
        px_modal_t m;
        px_string_t s;
        px_symp_t y;
    } u;
} phys_slot_t;

ENG_MEM_FITS("PHYS", sizeof(phys_slot_t) * PHYS_POLY);

static const char *const N_PHYS_MODEL[] = {"MODAL", "STRING", "MEMB", "SYMP"};
static const char *const N_PHYS_CHORD[] = {"OCT", "5TH", "4TH", "MAJ", "MIN", "SUS", "7TH", "ROOT", 0};
static const param_desc_t PHYS_D_HARM = {"HARM", F_PCT, 0, 127, 64, 0, 0};
static const param_desc_t PHYS_D_BEND = {"BEND", F_PDROP, 0, 127, 0, 0, 0};
static const param_desc_t PHYS_D_CHRD = {"CHRD", F_INT, 0, 127, 64, N_PHYS_CHORD, 0};
static const param_desc_t PHYS_D_SYMP = {"SYMP", F_PCT, 0, 127, 20, 0, 0};
static const param_desc_t PHYS_D_BUZZ = {"BUZZ", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t *const PHYS_DESC[PM_COUNT][8] = {
    [PM_MEMB] = {0, &PHYS_D_HARM, 0, 0, 0, 0, &PHYS_D_BEND, 0},
    [PM_SYMP] = {0, &PHYS_D_CHRD, 0, 0, &PHYS_D_SYMP, 0, &PHYS_D_BUZZ, 0},
};

static const param_desc_t *phys_desc(const track_t *t, uint32_t k)
{
    return k < 8u ? PHYS_DESC[(uint32_t)t->p[P_E0] % PM_COUNT][k] : 0;
}

static const int16_t PHYS_CHORDS[7][PX_NSYMP] = {
    {-1200, 1200, 2400}, {700, 1200, 1900}, {500, 1200, 1700}, {400, 700, 1200},
    {300, 700, 1200}, {200, 700, 1400}, {400, 700, 1000},
};
static const int8_t PHYS_DETUNE[PX_NSYMP] = {1, -1, 0};

static phys_slot_t *phys_slot_of(track_t *t, voice_t *v)
{
    uint32_t i;
    if (t < &trk[0] || t >= &trk[NLIVE])
        return 0;
    i = VOX_IX(t, v);
    return i < PHYS_POLY ? (phys_slot_t *)ENG_MEM(TRK_IX(t)) + i : 0;
}

static void phys_reset(phys_slot_t *S, uint32_t md, uint32_t seed)
{
    memset(&S->u, 0, sizeof S->u);
    S->model = (uint8_t)md;
    S->o_exc = 0;
    seed |= 1u;
    switch (md) {
    case PM_STRING:
    case PM_SYMP:
        S->u.s.rng = seed;
        S->u.s.src = 1u << 30;
        break;
    default:
        S->u.m.rng = seed;
        break;
    }
}

static void phys_note_on(track_t *t, voice_t *v)
{
    phys_slot_t *S = phys_slot_of(t, v);
    uint32_t md = (uint32_t)t->p[P_E0] % PM_COUNT;
    if (!S)
        return;
    if ((!v->env && !v->env_out) || S->model != md)
        phys_reset(S, md, rng());
    switch (md) {
    case PM_MODAL:
    case PM_MEMB:
        S->u.m.trig = 1;
        break;
    default:
        S->u.s.trig = 1;
        break;
    }
}

static __attribute__((noinline)) void phys_symp_pitches(const track_t *t, const vmod_t *m, uint32_t *f)
{
    uint32_t c = (uint32_t)m->p[P_E1] >> 4, k;
    for (k = 0; k < PX_NSYMP; k++) {
        int32_t p16 = PHYS_DETUNE[k];
        p16 += c < 7u ? m->pitch16 + ((PHYS_CHORDS[c][k] * 41) >> 8)
                      : (48 + root_of(t) + (k == 1u ? 7 : k == 2u ? 12 : 0)) * 16;
        f[k] = pitch_inc(clamp(p16, 0, 2047));
    }
}

static void phys_pre(track_t *t, voice_t *v)
{
    phys_slot_t *S = phys_slot_of(t, v);
    uint32_t md = (uint32_t)t->p[P_E0] % PM_COUNT;
    if (S && S->model != md)
        phys_reset(S, md, part_rand(t, &t->rngs));
}

static void phys_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    phys_slot_t *S = phys_slot_of(t, v);
    uint32_t md = (uint32_t)p[P_E0] % PM_COUNT, i, f0 = m->inc;
    int32_t y[CTL], ax[CTL];
    union { px_modal_blk_t m; px_string_blk_t s; } B;
    int32_t sh = m->shape - (64 << 8);
    int32_t strc = (clamp((p[P_E1] << 8) + sh, 0, 127 << 8) * 516) >> 8, brit = clamp(p[P_E2] * 516, 0, 65536);
    int32_t damp = p[P_E3] * 516, pos = p[P_E4], exc = p[P_E7] * 258;
    int32_t bow = p[P_E6] * 206;
    int32_t acc = clamp(p[P_E5] * v->vel * 4 + m->cutoff * 2, 0, 65536);    
    int32_t g = PHYS_GAIN[md], e0;
    if (!S)
        return;
    if (n > CTL)
        n = CTL;
    if (S->model != md)
        phys_reset(S, md, part_rand(t, &t->rngs));
    switch (md) {
    case PM_MODAL: {
        px_modal_block(&B.m, &S->u.m, f0, strc, brit, damp, acc, pos * 129, bow);
        px_modal_key(&S->u.m, strc, brit, damp, pos);
        px_modal_run(&B.m, &S->u.m, y, ax, n);
        break;
    }
    case PM_MEMB: {
        px_memb_block(&B.m, &S->u.m, f0, strc, brit, damp, acc, pos * 516, p[P_E6] * 6192);
        px_modal_key(&S->u.m, strc, brit, damp, pos);
        px_modal_run(&B.m, &S->u.m, y, ax, n);
        break;
    }
    case PM_STRING: {
        px_string_block(&B.s, &S->u.s, f0, strc, brit, damp, acc, bow, pos * 516);
        px_string_excite(&B.s, &S->u.s, ax, n);
        px_string_run(&B.s, &S->u.s, ax, y, n);
        break;
    }
    default: {
        uint32_t f[PX_NSYMP];
        phys_symp_pitches(t, m, f);
        px_string_block(&B.s, &S->u.y.s, f0, 16384 - ((clamp((p[P_E6] << 8) + sh, 0, 127 << 8) * 129) >> 8), brit, damp, acc,
                        0, 0);
        px_string_excite(&B.s, &S->u.y.s, ax, n);
        px_string_run(&B.s, &S->u.y.s, ax, y, n);
        {
            px_symp_cf_t o = S->u.y.cf;
            px_symp_block(&S->u.y, f, brit, damp, pos * 516);
            px_symp_run(&S->u.y, o.on ? &o : &S->u.y.cf, y, y, n);
        }
        break;
    }
    }
    e0 = S->o_exc ? S->o_exc - 1 : exc;
    S->o_exc = (uint16_t)(exc + 1);
    AMP_RAMP(m);
    for (i = 0; i < n; i++) {
        int32_t s = px_m(y[i] + px_m(ax[i], e0 + (exc - e0) * (int32_t)(i + 1u) / (int32_t)n, 15), g, 20), a = s < 0 ? -s : s;
        if (a > 24000) {
            a = 24000 + (softclip(clamp(a - 24000, 0, 1 << 20) * 2) >> 1);
            s = s < 0 ? -a : a;
        }
        out[i] += voice_amp_r(s, AMP_NEXT()) << 1;
    }
}

static const preset_t PHYS_PRESETS[] = {
    {"BELL TREE", {PM_MODAL, 70, 100, 106, 12, 100, 0, 6}, {0, 100, 127, 96}, 0, 0, FX(0, 20, 30, 60), PAT(7)},
    {"MARIMBA", {PM_MODAL, 116, 38, 40, 24, 90, 0, 30}, {0, 90, 127, 52}, 0, 0, FX(0, 0, 15, 30), PAT(6)},
    {"PLUCK", {PM_STRING, 56, 72, 84, 40, 96, 0, 0}, {0, 100, 127, 58}, 0, 0, FX(0, 10, 30, 30), PAT(3)},
    {"BOWED METAL", {PM_MODAL, 98, 70, 112, 10, 80, 90, 0}, {60, 90, 127, 90}, 0, 0, FX(0, 40, 20, 70), PAT(5)},
    {"KALIMBA", {PM_MODAL, 34, 16, 56, 100, 90, 0, 48}, {0, 100, 127, 60}, 0, 0, FX(0, 10, 20, 40), PAT(7)},
    {"HAND DRUM", {PM_MEMB, 112, 76, 56, 44, 100, 14, 24}, {0, 100, 127, 64}, 0, 0, FX(0, 0, 10, 30), PAT(6)},
    {"TOMS", {PM_MEMB, 0, 52, 40, 30, 100, 40, 30}, {0, 100, 127, 70}, 0, 0, FX(0, 0, 0, 40), PAT(2)},
    {"DRONE STRING", {PM_SYMP, 127, 80, 88, 64, 100, 92, 0}, {0, 100, 127, 90}, 0, 0, FX(0, 10, 20, 50), PAT(3)},
    {"HARP", {PM_SYMP, 8, 62, 74, 60, 90, 0, 0}, {0, 100, 127, 80}, 0, 0, FX(0, 20, 20, 60), PAT(3)},
};

static const engine_t ENG_PHYS = {
    .name = "PHYS",
    .page_title = {"BODY", "EXCT"},
    .edit = {
        {"MODEL", F_ENUM, 0, PM_COUNT - 1, 0, N_PHYS_MODEL, 0},
        {"STRC", F_PCT, 0, 127, 64, 0, 0},
        {"BRIT", F_PCT, 0, 127, 80, 0, 0},
        {"DAMP", F_PCT, 0, 127, 80, 0, 0},
        {"POS", F_PCT, 0, 127, 20, 0, 0},
        {"ACC", F_PCT, 0, 127, 90, 0, 0},
        {"BOW", F_PCT, 0, 127, 0, 0, 0},
        {"EXC", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = PHYS_PRESETS,
    .npresets = NELEM(PHYS_PRESETS),
    .note_on = phys_note_on,
    .render = phys_render,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = PHYS_POLY,
    .desc = phys_desc,
    .mem = sizeof(phys_slot_t) * PHYS_POLY,
    .ufilt = 1,
};

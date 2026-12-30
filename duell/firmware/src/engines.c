/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "dsp.c"

#define ENG_MEM_PART 12888u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} eng_mem[NLIVE] __attribute__((section(".pool")));
static uint8_t eng_mem_owner[NPART];
#define ENG_MEM(p) ((uint32_t)(p) < NLIVE ? (void *)eng_mem[(uint32_t)(p)].b : (void *)0)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#include "eng_analog.c"
#include "eng_phase.c"
#include "eng_lofi.c"
#include "eng_formant.c"
#include "eng_wheel.c"
#include "eng_phys.c"           /* PHYS: DaisySP physical models (phys_dsp.c, MIT) */
#include "eng_noise.c"
#include "eng_fm6.c"            /* FM6: 6-operator FM, msfa ported (fm6_core.c, Apache-2.0) */
#include "eng_wave.c"

static void retired_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }
static void retired_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
#define RETIRED_E {"-", F_INT, -64, 127, 0, 0, 0}
static const engine_t ENG_RETIRED = {
    .name = "-",
    .page_title = {"-", "-"},
    .edit = {RETIRED_E, RETIRED_E, RETIRED_E, RETIRED_E, RETIRED_E, RETIRED_E, RETIRED_E, RETIRED_E},
    .note_on = retired_note_on,
    .render = retired_render,
    .knob = {P_E4, P_E5, P_E6, P_REL},
};
#undef RETIRED_E

static const engine_t *const ENGINES[NENGINES] = {
    &ENG_ANALOG,                 /* 0 */
    &ENG_RETIRED,                /* 1 */
    &ENG_PHASE,                  /* 2 */
    &ENG_LOFI,                   /* 3 */
    &ENG_RETIRED,                /* 4 */
    &ENG_FORMANT,                /* 5 */
    &ENG_RETIRED,                /* 6 */
    &ENG_WHEEL,                  /* 7 */
    &ENG_RETIRED,                /* 8 */
    &ENG_PHYS,                   /* 9 */
    &ENG_RETIRED,                /* 10 */
    &ENG_NOISE,                  /* 11 */
    &ENG_FM6,                    /* 12 */
    &ENG_RETIRED,                /* 13 */
    &ENG_WAVE,                   /* 14 */
};

static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }

static void eng_mem_claim(const track_t *t)
{
    uint32_t p = TRK_IX(t), e, n;
    if (p >= NLIVE)
        return;
    e = eng_idx(t->engine);
    n = ENGINES[e]->mem;
    if (!n || eng_mem_owner[p] == e + 1u)
        return;
    memset(ENG_MEM(p), 0, (n + 3u) & ~3u);
    eng_mem_owner[p] = (uint8_t)(e + 1u);
}

static uint8_t snd_said[NTRK];
static int eng_gone_on(const track_t *t, uint32_t *code)
{
    uint32_t e = t->eng_req % NENGINES;
    if (!ENGI_RETIRED(e))
        return 0;
    *code = e + 1u;
    return 1;
}

static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
    0,
    12,
    2, 3, 5, 7, 9,
    11,
    14,
};

static int eng_ok(uint32_t e)
{
    return e < NENGINES && !ENGI_RETIRED(e);
}
static uint32_t eng_safe(uint32_t e)
{
    return e % NENGINES;
}
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    if (!eng_ok(e))
        e = 0u;
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}

#include "sounds.c"

#define ROOT 60
#define O(x) (((x) + 13) * 5)
#define T_ 4
#define A_ 1
#define S_ 2
#define NPAT_STEPS 32u
static const struct {
    const char *name;
    uint8_t len, div;
    uint8_t st[NPAT_STEPS];
} PATTERNS[] = {
    {"MORODER OCT", 16, 2, {O(0) + A_, O(12), O(0), O(12), O(0) + A_, O(12), O(0), O(12), O(0) + A_, O(12), O(0), O(12), O(0) + A_, O(12), O(7), O(10)}},
    {"ACID LINE", 16, 2, {O(0) + A_, O(0), O(12) + (A_ | S_), O(0), O(3) + S_, 0, O(0), O(10) + (A_ | S_), O(0), 0, O(12) + A_, O(7) + S_, O(0), O(3), 0, O(5) + S_}},
    {"OFFBEAT", 16, 2, {0, 0, O(0) + A_, 0, 0, 0, O(0), 0, 0, 0, O(0) + A_, 0, 0, 0, O(12), 0}},
    {"TECHNO RUMBL", 16, 2, {0, O(0) + A_, O(0), O(0), 0, O(0) + A_, O(0), O(0), 0, O(0) + A_, O(0), O(0), 0, O(0) + A_, O(0), O(-2)}},
    {"TRANCE ROLL", 16, 2, {O(0) + A_, O(0), O(12), O(0), O(0), O(0), O(12), O(0), O(0) + A_, O(0), O(12), O(0), O(0), O(0), O(12), O(10)}},
    {"8TH PULSE", 16, 2, {O(0) + A_, 0, O(0), 0, O(0) + A_, 0, O(0), 0, O(0) + A_, 0, O(0), 0, O(0) + A_, 0, O(7), 0}},
    {"GLASS LOOP", 16, 2, {O(0) + A_, O(7), O(3), O(7), O(0), O(7), O(3), O(7), O(0), O(8), O(3), O(8), O(0), O(8), O(3), O(8)}},
    {"BERLIN RUN", 16, 2, {O(0) + A_, O(7), O(0), O(10), O(0) + A_, O(12), O(0), O(10), O(0) + A_, O(7), O(0), O(3), O(0) + A_, O(5), O(0), O(3)}},
    {"DETROIT STAB", 16, 2, {O(0) + A_, 0, 0, O(3), 0, 0, O(7) + A_, 0, 0, 0, O(0), 0, 0, O(3), 0, 0}},
    {"FUNK 16TH", 16, 2, {O(0) + A_, 0, O(0), O(12) + A_, 0, O(0), 0, O(10), 0, O(0), 0, O(0), O(12) + A_, 0, O(7), O(5)}},
    {"DUB HALFTIME", 16, 2, {O(0) + A_, T_, T_, T_, T_, T_, T_, 0, 0, 0, 0, 0, O(-5), T_, T_, 0}},
    {"SKANK", 16, 2, {0, 0, 0, 0, 0, 0, O(0) + A_, 0, 0, 0, 0, O(7), 0, 0, O(0) + A_, 0}},
    {"GALLOP", 16, 2, {O(0) + A_, 0, O(0), O(0), O(0) + A_, 0, O(0), O(0), O(0) + A_, 0, O(0), O(0), O(3) + A_, 0, O(3), O(3)}},
    {"PENTA RIFF", 16, 2, {O(0) + A_, 0, O(3), O(5) + S_, 0, O(7) + A_, 0, O(5), O(3), 0, O(0) + A_, 0, O(-2), 0, O(0), 0}},
    {"BOOGIE BASS", 16, 2, {O(0) + A_, O(0), O(4), O(4), O(7) + A_, O(7), O(9), O(9), O(10) + A_, O(10), O(9), O(9), O(7) + A_, O(7), O(4), O(4)}},
    {"DOTTED HOOK", 16, 2, {O(12) + A_, 0, 0, O(10), 0, 0, O(7), 0, 0, O(5) + A_, 0, 0, O(7), 0, 0, 0}},
    {"SUB DROP", 16, 2, {O(0) + A_, T_, T_, T_, T_, T_, T_, 0, 0, 0, 0, 0, O(-12) + (A_ | S_), T_, T_, T_}},
    {"TUMBAO", 16, 2, {0, 0, 0, 0, 0, 0, O(0) + A_, 0, 0, 0, 0, 0, O(7), 0, O(12) + A_, O(7)}},
    {"MOTORIK", 16, 2, {O(0) + A_, 0, O(0), 0, O(12) + A_, 0, O(0), 0, O(0) + A_, 0, O(0), 0, O(12) + A_, 0, O(0), 0}},
    {"WALK LINE", 8, 1, {O(0) + A_, O(3), O(5), O(6), O(7) + A_, O(5), O(3), O(2)}},
    {"2-STEP SUB", 16, 2, {O(0) + A_, 0, 0, O(0), 0, 0, O(7) + A_, 0, 0, 0, O(0) + A_, 0, 0, O(3), 0, O(5)}},
    {"GHOST FUNK", 16, 2, {O(0) + A_, 0, 0, O(12), 0, 0, 0, O(0), 0, 0, O(10), 0, 0, O(0), 0, 0}},
    {"TRIPLET SWAY", 12, 4, {O(0) + A_, 0, O(7), O(3) + A_, 0, O(7), O(0) + A_, 0, O(7), O(5) + A_, 0, O(7)}},
    {"TRANCE GATE", 16, 2, {O(0) + A_, 0, 0, O(0), 0, 0, O(0), 0, 0, O(0) + A_, 0, O(0), 0, O(0), 0, 0}},
    {"RAVE STABS", 16, 2, {O(7) + A_, 0, 0, O(7), 0, 0, 0, O(10) + A_, 0, 0, 0, 0, O(7) + A_, 0, 0, O(12) + A_}},
    {"EP COMP", 16, 2, {O(0) + A_, T_, 0, 0, O(7), T_, 0, 0, O(3) + A_, 0, 0, 0, O(10), T_, 0, 0}},
    {"NEON HOOK", 16, 2, {O(12) + A_, 0, O(10), 0, O(7), 0, O(10), 0, O(12) + A_, T_, T_, 0, O(15), 0, O(12), 0}},
    {"NIGHT CALL", 32, 2, {O(7) + A_, 0, O(7), O(10), 0, O(12), 0, O(10), O(7) + A_, T_, 0, 0, 0, 0, 0, 0, O(5) + A_, 0, O(5), O(8), 0, O(10), 0, O(8), O(3) + A_, T_, T_, T_, 0, 0, 0, 0}},
    {"PAD BREATH", 16, 2, {O(0) + A_, T_, T_, T_, T_, T_, T_, T_, O(7) + A_, T_, T_, T_, T_, T_, T_, T_}},
    {"DX OSTINATO", 16, 2, {O(0), 0, O(12), 0, O(7), 0, O(12), 0, O(3), 0, O(12), 0, O(5), 0, O(12), 0}},
    {"DX BELLS", 16, 2, {O(12) + A_, 0, 0, 0, O(19), 0, 0, 0, O(16) + A_, 0, 0, 0, O(24), T_, 0, 0}},
    {"SEVEN EIGHT", 14, 2, {O(0) + A_, 0, O(0), 0, O(7), 0, O(3) + A_, 0, O(0), 0, O(10), 0, O(7), 0}},
};
#undef S_
#undef A_
#undef T_
#undef O
static uint32_t pat_note(uint32_t k, uint32_t i)
{
    uint32_t v = i < NPAT_STEPS ? PATTERNS[k].st[i] / 5u : 0;
    return v ? v + (ROOT - 13u) : 0;
}
static uint32_t pat_flags(uint32_t k, uint32_t i) { return i < NPAT_STEPS ? PATTERNS[k].st[i] % 5u : 0; }
#undef ROOT
#define NPATTERNS (sizeof PATTERNS / sizeof PATTERNS[0])

static const uint8_t TRK_DEF[NPART][3] = {{0, 4, 0}, {ENGI_FM6, 4, 0}
#if NPART > 2
                                          , {3, 0, 0}, {0, 0, 0}
#endif
};
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }

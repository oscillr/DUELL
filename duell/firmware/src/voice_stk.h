/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
typedef struct { uint32_t ph[3]; int32_t s[8]; } stk_t;
#define STK_LOW 8u
_Static_assert(__builtin_offsetof(voice_t, ph) + 2u * sizeof(stk_t) <= __builtin_offsetof(voice_t, lastc) && NVOICE == 2u * STK_LOW, "voice_stk.h: two copies fit an idle slot");
static uint32_t stk_rnd = 0x9E3779B9u;
static uint8_t stk_c[NLIVE][NVOICE];
static uint8_t stk_s[NLIVE][STK_LOW];
#define STK_I(t, v) VOX_IX(t, v)
#define STK_N(t, v) (STK_I(t, v) < STK_LOW ? 1u + stk_c[TRK_IX(t)][STK_I(t, v)] : 1u)
static uint32_t stk_want(const track_t *t, uint32_t eng)
{
    uint32_t u = uni_of(t->p, eng);
    return u >= UNI_5X ? 1u : u + 1u;
}
static uint32_t stk_ceil(const track_t *t)
{
    uint32_t i, pi = TRK_IX(t);
    if (pi >= NLIVE)
        return NVOICE;
    if (stk_want(t, t->engine) > 1u)
        return STK_LOW;
    for (i = 0; i < STK_LOW; i++)
        if (stk_c[pi][i] && t->v[i].active)
            return STK_LOW;
    return NVOICE;
}
static inline stk_t *stk_at(track_t *t, uint32_t slot, uint32_t k) { return (stk_t *)(void *)t->v[slot].ph + k; }
static uint32_t stk_slot(const track_t *t, uint32_t vi)
{
    uint32_t s, j, pi = TRK_IX(t);
    for (s = STK_LOW; s < NVOICE; s++) {
        if (t->v[s].active)
            continue;
        for (j = 0; j < STK_LOW && (j == vi || !t->v[j].active || !stk_c[pi][j] || stk_s[pi][j] != s); j++)
            ;
        if (j == STK_LOW)
            return s;
    }
    return 0;
}
static void stk_clean(track_t *t, voice_t *v)
{
    uint32_t vi = STK_I(t, v), pi = TRK_IX(t);
    if (pi < NLIVE && vi >= STK_LOW && stk_c[pi][vi]) {
        memset(v->ph, 0, 2u * sizeof(stk_t));
        stk_c[pi][vi] = 0;
    }
}
static inline void stk_swap(voice_t *v, stk_t *c)
{
    uint32_t i;
    for (i = 0; i < 3u; i++) { uint32_t x = v->ph[i]; v->ph[i] = c->ph[i]; c->ph[i] = x; }
    for (i = 0; i < 8u; i++) { int32_t x = v->s[i]; v->s[i] = c->s[i]; c->s[i] = x; }
}
static __attribute__((noinline)) void stk_start(const engine_t *e, track_t *t, voice_t *v, int sounding)
{
    uint32_t pi = TRK_IX(t), vi = STK_I(t, v), n = stk_want(t, t->engine) - 1u, was, k, i, slot;
    if (pi >= NLIVE || vi >= STK_LOW)
        return;
    was = sounding ? stk_c[pi][vi] : 0u;
    slot = was ? stk_s[pi][vi] : n ? stk_slot(t, vi) : 0u;
    if (n && !slot)
        n = 0;
    if (n) {
        stk_s[pi][vi] = (uint8_t)slot;
        stk_c[pi][slot] = 1;
    }
    for (k = 0; k < n; k++) {
        stk_t *c = stk_at(t, slot, k), o;
        if (k >= was && sounding)
            for (i = 0; i < 8u; i++) { if (i < 3u) c->ph[i] = v->ph[i]; c->s[i] = v->s[i]; }
        if (!sounding)
            memset(c, 0, sizeof *c);
        o = *c;
        stk_swap(v, c);
        v->fine += (int32_t)(k + 1u) * 64;
        e->note_on(t, v);
        v->fine -= (int32_t)(k + 1u) * 64;
        if (sounding && !e->sampled) {
            for (i = 0; i < 3u; i++) v->ph[i] = o.ph[i];
            for (i = 0; i < 8u; i++) if (e->keep >> i & 1u) v->s[i] = o.s[i];
        } else {
            stk_rnd = stk_rnd * 1664525u + 1013904223u;
            for (i = 0; i < (e == &ENG_NOISE ? 1u : e == &ENG_PHASE ? 2u : 3u); i++) v->ph[i] += stk_rnd;
        }
        stk_swap(v, c);
    }
    if (e == &ENG_FORMANT)
        for (k = was; k < n; k++)
            formant_og[pi][slot] = (int32_t)(((uint32_t)formant_og[pi][slot] & ~(0xFFu << (8u * k))) | ((uint32_t)formant_og[pi][vi] >> 24) << (8u * k));
    stk_c[pi][vi] = (uint8_t)n;
}
static __attribute__((noinline)) void stk_render(const engine_t *e, track_t *t, voice_t *v, int32_t *raw, uint32_t n, vmod_t *mu)
{
    uint32_t pi = TRK_IX(t), vi = STK_I(t, v), c = stk_c[pi][vi], slot = stk_s[pi][vi], k, i;
    const uint32_t inc = mu->inc;
    const int32_t fine = mu->fine, p16 = mu->pitch16, vf = v->fine;
    int32_t *og = e == &ENG_FORMANT ? &formant_og[pi][vi] : 0, og0 = og ? *og : 0, *oc = &formant_og[pi][slot];
    uint32_t ov = (uint32_t)og0 >> 24;
    int32_t g = c == 1u ? 23170 : 18919;
    for (k = 0; k <= c; k++) {
        int32_t d = ((int32_t)(2u * k) - (int32_t)c) * 7 * t->p[P_DETUNE] * 56 / (c == 1u ? 889 : 1778);
        mu->fine = fine + d;
        mu->inc = inc + (uint32_t)((int32_t)(inc >> 12) * d);
        if (e == &ENG_LOFI)
            mu->pitch16 = clamp(p16 + (d * 277 + (d < 0 ? -2048 : 2048)) / 4096, 0, 2047);
        v->fine = vf + d;
        if (k) stk_swap(v, stk_at(t, slot, k - 1u));
        if (og && k)
            *og = og0 ? (int32_t)(((uint32_t)og0 & 0xFFFFFFu) | (((uint32_t)*oc >> (8u * (k - 1u))) & 0xFFu) << 24) : 0;
        e->render(t, v, raw, n, mu);
        if (og && k)
            *oc = (int32_t)(((uint32_t)*oc & ~(0xFFu << (8u * (k - 1u)))) | ((uint32_t)*og >> 24) << (8u * (k - 1u)));
        else if (og)
            ov = (uint32_t)*og >> 24;
        if (k) stk_swap(v, stk_at(t, slot, k - 1u));
    }
    v->fine = vf;
    if (og)
        *og = (int32_t)(((uint32_t)*og & 0xFFFFFFu) | ov << 24);
    for (i = 0; i < n; i++)
        raw[i] = mulq16(raw[i], (uint32_t)g << 1);
}

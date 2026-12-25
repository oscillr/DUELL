/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* * Design follows klattsch by Tony Gies (MIT, design reference only, no code */
#define FMT_FOLOW 30
#define FMT_TALK_MASK 0x01FFFFFF

static const uint16_t VOWEL_F[5][3] = {
    {768, 1333, 2522}, {580, 1799, 2605}, {342, 2322, 3000}, {497, 910, 2459}, {378, 997, 2343},
};
static const uint8_t VOWEL_B[5][3] = {
    {90, 100, 160}, {70, 100, 170}, {50, 120, 200}, {70, 80, 150}, {60, 80, 150},
};
static const uint32_t SEMI_Q16[13] = {
    65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072,
};

static uint32_t fmt_ratio(int32_t st16)
{
    int32_t o, k;
    uint32_t r;
    st16 = clamp(st16, -4 * 192, 4 * 192 - 1) + 4 * 192;
    o = (st16 * 2731) >> 19;
    k = st16 - o * 192;
    r = SEMI_Q16[k >> 4] + (((SEMI_Q16[(k >> 4) + 1] - SEMI_Q16[k >> 4]) * (uint32_t)(k & 15)) >> 4);
    return o >= 4 ? r << (o - 4) : r >> (4 - o);
}

static void vowel_at(int32_t pos, int32_t *f, int32_t *b)
{
    int32_t x = (clamp(pos, 0, 127 << 8) * 33027) >> 20, i = x >> 8, fr = x & 255, j;
    if (i >= 4) {
        i = 3;
        fr = 256;
    }
    for (j = 0; j < 3; j++) {
        f[j] = (VOWEL_F[i][j] << 4) + (((VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr) >> 4);
        b[j] = (VOWEL_B[i][j] << 4) + (((VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) >> 4);
    }
}

typedef struct { int32_t a, b, c; } fres_t;
#define FORMANT_SEED_A 0x2545F491
#define FORMANT_SEED_B 0x6C8E9CF5
static int32_t formant_nz[NLIVE];
static int32_t formant_og[NLIVE][NVOICE];
static int32_t formant_nzv[NLIVE][NVOICE];
static uint8_t formant_used;

static void fres_coef(fres_t *r, uint32_t f16, uint32_t bw16)
{
    int32_t s = sine_i(f16 * 3044u);
    int32_t x = (int32_t)(bw16 * 4781u);
    int32_t x2 = (int32_t)(((int64_t)x * x) >> 30), x3 = (int32_t)(((int64_t)x2 * x) >> 30);
    int32_t x4 = (int32_t)(((int64_t)x3 * x) >> 30);
    int32_t e = (1 << 30) - x + (x2 >> 1) - (int32_t)(((int64_t)x3 * 178956971) >> 30)
                + (int32_t)(((int64_t)x4 * 44739243) >> 30);
    int32_t cs = (1 << 30) - 2 * s * s;
    r->b = (int32_t)(((int64_t)e * cs) >> 29);
    r->c = -(int32_t)(((int64_t)e * e) >> 30);
    r->a = (1 << 30) - r->b - r->c;
}

static void formant_note_on(track_t *t, voice_t *v)
{
    int32_t *nz = &formant_nz[PART_OF(t)];
    if (!*nz) {
        *nz = formant_used ? FORMANT_SEED_B : FORMANT_SEED_A;
        formant_used = 1;
    }
    v->s[7] = (int32_t)((noise32(nz) >> 25) << 25);
    if (!v->env && !v->env_out) {
        uint32_t i;
        v->ph[0] = 0;
        v->ph[1] = v->ph[2] = 0;
        formant_og[PART_OF(t)][VOX_IX(t, v)] = 0;
        for (i = 0; i < 7u; i++)
            v->s[i] = 0;
    }
}

static void formant_pre(track_t *t, voice_t *v, uint32_t n)
{
    uint32_t pt = PART_OF(t), i;
    int32_t nst = formant_nz[pt] ? formant_nz[pt] : FORMANT_SEED_A;
    formant_nzv[pt][VOX_IX(t, v)] = nst;
    if (t->p[P_E5])
        for (i = 0; i < n; i++)
            noise32(&nst);
    formant_nz[pt] = nst;
}

static __attribute__((noinline)) void formant_gain(int32_t *gp, int32_t q, int32_t pitch, int32_t k, int32_t *o)
{
    int32_t og = 13000 - ((q - 64) * 50), g, g0, k0;
    og = (int32_t)(((int64_t)og * fmt_ratio((60 * 16 - pitch) / 4)) >> 16);
    g = *gp ? *gp & 0xFFFFFF : og << 6 | k;
    g0 = g >> 6;
    k0 = (g0 >> 2) * (g & 63);
    *gp = (*gp & ~0xFFFFFF) | og << 6 | k;
    o[0] = g0 << 10;
    o[1] = k0 << 10;
    o[2] = (og - g0) * 32;
    o[3] = ((og >> 2) * k - k0) * 32;
}

static void formant_shape(uint32_t sh, uint32_t *w)
{
    uint32_t oq = 58982u - ((sh * 284u) >> 1);
    w[0] = oq << 16;
    w[1] = (w[0] >> 8) * 166u;
    w[2] = (1u << 30) / ((w[1] >> 16) | 1u);
    w[3] = (1u << 30) / (((w[0] - w[1]) >> 16) | 1u);
}

static void formant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    fres_t r1, r2, r3, r4;
    int32_t fa[3], ba[3], fb[3], bb[3], k, j, buzz, tilt, *gp, gv, gn, og, ogk, dg, dk, gg[4];
    uint32_t inc = m->inc, i, w[4], bz, sh, ratio, bws, f0;
    uint32_t ph = v->ph[0];
    int32_t y1 = v->s[0], y2 = v->s[1], y3 = v->s[2], y4 = v->s[3], y5 = v->s[4], y6 = v->s[5];
    int32_t y7 = (int32_t)v->ph[1], y8 = (int32_t)v->ph[2], lp = v->s[6], nst = formant_nzv[PART_OF(t)][VOX_IX(t, v)] ? formant_nzv[PART_OF(t)][VOX_IX(t, v)] : FORMANT_SEED_A;

    k = 0;
    if (p[P_E2]) {
        uint32_t g = ((uint32_t)v->s[7] & FMT_TALK_MASK) + ENV_LIN[p[P_E2] & 127];
        g = g > (1u << 24) ? 1u << 24 : g;
        v->s[7] = (int32_t)(((uint32_t)v->s[7] & ~(uint32_t)FMT_TALK_MASK) | g);
        k = (int32_t)(g >> 9);
        k = (k * (65536 - k)) >> 15;
    }
    {
        int32_t rv = (int32_t)(((uint32_t)v->s[7] >> 25) << 8), v0 = p[P_E0] << 8, v1 = p[P_E1] << 8;
        v0 += ((rv - v0) * p[P_E7] * 258) >> 15;
        v1 += ((rv - v1) * p[P_E7] * 258) >> 15;
        vowel_at(v0, fa, ba);
        vowel_at(v1, fb, bb);
    }
    ratio = fmt_ratio(p[P_E3] * 16 + ((FMT_FOLOW * (v->pitch_cur - 60 * 16) * 516) >> 16));
    bws = fmt_ratio((64 - p[P_E6]) * 4);
    f0 = (uint32_t)(((uint64_t)inc * 705600u) >> 32);
    for (j = 0; j < 3; j++) {
        int32_t f = fa[j] + (((fb[j] - fa[j]) * k) >> 15), b = ba[j] + (((bb[j] - ba[j]) * k) >> 15);
        f = (int32_t)(((int64_t)f * ratio) >> 16);
        b = (int32_t)(((((int64_t)b * ratio) >> 16) * bws) >> 16);
        if (j == 0 && (uint32_t)f < f0 + (f0 >> 4) && f > 0) {
            b = (int32_t)(((int64_t)b * (int32_t)(f0 + (f0 >> 4))) / f);
            f = (int32_t)(f0 + (f0 >> 4));
        }
        fa[j] = clamp(f, 60 * 16, 7000 * 16);
        ba[j] = clamp(b, 20 * 16, 1500 * 16);
    }
    fres_coef(&r1, (uint32_t)fa[0], (uint32_t)ba[0]);
    fres_coef(&r2, (uint32_t)fa[1], (uint32_t)ba[1]);
    fres_coef(&r3, (uint32_t)fa[2], (uint32_t)ba[2]);
    fres_coef(&r4, (uint32_t)clamp((int32_t)((3300u * 16u * (uint64_t)ratio) >> 16), 60 * 16, 7000 * 16),
              (uint32_t)clamp((int32_t)((((250u * 16u * (uint64_t)ratio) >> 16) * bws) >> 16), 20 * 16, 1500 * 16));

    buzz = clamp((p[P_E4] << 8) + m->shape - (64 << 8) + (v->vel - 96) * 40, 0, 127 << 8);
    bz = (uint32_t)buzz >> 7;
    gp = &formant_og[PART_OF(t)][VOX_IX(t, v)];
    sh = *gp ? (uint32_t)*gp >> 24 : bz;
    formant_shape(sh, w);
    tilt = 2500 + (int32_t)((sh * 109u) >> 1);
    gv = 32767 - p[P_E5] * p[P_E5] * 2;
    gn = p[P_E5] * 258;
    formant_gain(gp, p[P_E6], v->pitch_cur, 4 + (buzz >> 10) + (m->cutoff >> 11), gg);
    og = gg[0], ogk = gg[1], dg = gg[2], dk = gg[3];

    for (i = 0; i < n; i++) {
        int32_t e, x, a, s;
        if (ph < w[1])
            e = (sine_i(((ph >> 16) * w[2]) << 1) * 17644) >> 15;
        else if (ph < w[0])
            e = -sine_i(((ph - w[1]) >> 16) * w[3]);
        else
            e = 0;
        e += blep(ph - w[0], inc) >> 1;
        lp += ((e - lp) * tilt) >> 14;
        x = (lp * gv) >> 15;
        if (gn) {
            int32_t nz = (((int32_t)(noise32(&nst) >> 16) - 32768) * gn) >> 15;
            x += ph < w[0] ? nz : nz >> 1;
        }
        a = (int32_t)(((int64_t)r1.a * (x << 6) + (int64_t)r1.b * y1 + (int64_t)r1.c * y2 + (1 << 29)) >> 30);
        y2 = y1;
        y1 = a;
        a = (int32_t)(((int64_t)r2.a * a + (int64_t)r2.b * y3 + (int64_t)r2.c * y4 + (1 << 29)) >> 30);
        y4 = y3;
        y3 = a;
        a = (int32_t)(((int64_t)r3.a * a + (int64_t)r3.b * y5 + (int64_t)r3.c * y6 + (1 << 29)) >> 30);
        y6 = y5;
        y5 = a;
        a = (int32_t)(((int64_t)r4.a * a + (int64_t)r4.b * y7 + (int64_t)r4.c * y8 + (1 << 29)) >> 30);
        y8 = y7;
        y7 = clamp(a, -(1 << 28), 1 << 28);
        og += dg;
        ogk += dk;
        s = soft_knee(clamp((int32_t)(((int64_t)y7 * (og >> 10) + (int64_t)(y7 - y8) * (ogk >> 10)) >> 21), -200000, 200000), 24000);
        ph += inc;
        if (ph < inc && sh != bz)
            formant_shape(sh = bz, w), tilt = 2500 + (int32_t)((sh * 109u) >> 1);
        out[i] += voice_amp(s, m, i) << 1;
    }
    *gp = (int32_t)(((uint32_t)*gp & 0xFFFFFFu) | sh << 24);
    v->ph[0] = ph;
    v->ph[1] = (uint32_t)y7;
    v->ph[2] = (uint32_t)y8;
    v->s[0] = y1;
    v->s[1] = y2;
    v->s[2] = y3;
    v->s[3] = y4;
    v->s[4] = y5;
    v->s[5] = y6;
    v->s[6] = lp;
}

static const preset_t FORMANT_PRESETS[] = {
    {"CHOIR AAH", {0, 0, 0, 0, 40, 22, 60, 0}, {85, 90, 115, 95}, 0, 0, FX(0, 70, 15, 90), PAT(5)},
    {"VOX LEAD", {32, 0, 0, 2, 90, 8, 72, 0}, {6, 70, 105, 55}, 0, 1, FX(0, 20, 45, 40), PAT(4)},
    {"WOW BASS", {95, 0, 68, 0, 100, 0, 80, 0}, {0, 70, 70, 30}, 0, 1, FX(10, 0, 10, 10), PAT(8)},
    {"WHISPER", {0, 95, 88, 3, 50, 120, 50, 0}, {50, 90, 110, 90}, 0, 0, FX(0, 40, 30, 70), PAT(5)},
};

static const engine_t ENG_FORMANT = {
    .name = "VOICE",
    .page_title = {"VOWL", "TONE"},
    .edit = {
        {"VOWL 1", F_INT, 0, 127, 0, 0, 0},
        {"VOWL 2", F_INT, 0, 127, 64, 0, 0},
        {"TALK", F_OFFTIME, 0, 127, 0, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 64, 0, 0},
        {"BRTH", F_PCT, 0, 127, 10, 0, 0},
        {"Q", F_PCT, 0, 127, 64, 0, 0},
        {"RAND", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = FORMANT_PRESETS,
    .npresets = NELEM(FORMANT_PRESETS),
    .note_on = formant_note_on,
    .render = formant_render,
    .knob = {P_E0, P_E4, P_E5, P_E2},
    .poly = 0,
    .ufilt = 1,
};

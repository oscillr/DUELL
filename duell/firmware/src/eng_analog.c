/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static const char *const N_ANALOG_WAVE[] = {"SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB", "WAVEFOLD"};
enum { AW_SYNC = 5, AW_SUB = 6, AW_FOLD = 7 };
static const param_desc_t ANALOG_SYNC = {"SYNC", F_SYNCST, 0, 127, 10, 0, 0};
static const param_desc_t ANALOG_SUB = {"SUB", F_PCT, 0, 127, 64, 0, 0};

static const param_desc_t *analog_desc(const track_t *t, uint32_t k)
{
    if (k == 1u && t->p[P_E0] == AW_SYNC)
        return &ANALOG_SYNC;
    if (k == 2u && t->p[P_E0] == AW_SUB)
        return &ANALOG_SUB;
    return 0;
}

static __attribute__((noinline)) int32_t mx_line(int32_t *st, uint32_t *a, uint32_t *b, int32_t *w)
{
    uint32_t o = (uint32_t)*st, oa = o >> 16 & 63u, ob = o >> 22 & 63u;
    int32_t ow = (int32_t)(o & 0xFFFFu), x = *w;
    if (!x)
        *b = *a;
    *st = (int32_t)(1u << 31 | *b << 22 | *a << 16 | (uint32_t)x);
    if (!o)
        return x;
    if (x) {
        if (oa == *a && (ob == *b || !ow))
            return ow;
        return !ow && oa == *b ? 32768 : x;
    }
    if (ow && (oa == *a || ob == *a)) {
        *w = oa == *a ? 0 : 32768;
        *a = oa, *b = ob;
        return ow;
    }
    return 0;
}
static int32_t (*volatile const mx_line_x)(int32_t *, uint32_t *, uint32_t *, int32_t *) = mx_line;

static void analog_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->ph[1] = v->ph[0] + 0x40000000u;
    if (!v->s[2])
        v->s[2] = 0x1234567 + (int32_t)v->age;
    v->s[3] = 0;
    v->s[5] = 0;
    v->s[6] = 0;
    v->s[0] = v->s[1] = v->s[4] = 0;
}

static uint32_t atg_osc_b(const vmod_t *m)
{
    return (m->amask & 2u) ? atg_inc(m) : m->inc;
}
static __attribute__((noinline)) void atg_analog(const vmod_t *m, int32_t det, uint32_t *inc1, uint32_t *inc2,
                                                 int32_t *m1, int32_t *m2)
{
    if (m->amask & 1u) {
        *inc1 = atg_inc(m);
        *m1 = mulq15(*m1, m->again);
    }
    *inc2 = det ? cents_inc(atg_pitch(m, 1), det, m->fine) : atg_osc_b(m);
    if (m->amask & 2u)
        *m2 = mulq15(*m2, m->again);
}

static void analog_lvl(voice_t *v, int32_t *mul, int32_t *dmul)
{
    uint32_t o = (uint32_t)v->s[4], k;
    v->s[4] = (int32_t)(1u << 31 | (uint32_t)mul[1] << 16 | (uint32_t)mul[0]);
    for (k = 0; k < 2u; k++) {
        int32_t z = mul[k], a = o ? (int32_t)(o >> (16u * k) & 0x7FFFu) : z;
        mul[k] = a * 256;
        dmul[k] = (z - a) * (256 / (int32_t)CTL);
    }
}
static __attribute__((noinline)) void analog_out(voice_t *v, const int32_t *x, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t nz = m->p[P_E3] * 200, d = m->p[P_E6], nst = v->s[2], o = v->s[0], nz0 = o ? o & 0xFFFF : nz, d0 = o ? o >> 16 & 127 : d;
    int32_t w = d0 ? 32 : 0, dw = (d ? 32 : 0) - w, g, dg, nq = nz0 * 32, dn = nz - nz0;
    uint32_t i;
    v->s[0] = (int32_t)(1u << 31 | (uint32_t)d << 16 | (uint32_t)nz);
    g = (32768 + (d0 ? d0 : d) * 512) << 5;
    dg = d0 && d ? (d - d0) * 512 : 0;
    w *= 32;
    for (i = 0; i < n; i++) {
        int32_t s = x[i], y;
        nq += dn;
        if (nq)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nq >> 5);
        if (d | d0) {
            g += dg;
            w += dw;
            y = softclip(((s >> 2) * (g >> 7)) >> 11);
            s = w >= 1024 ? y : s + (((y - s) * w) >> 10);
        }
        out[i] += voice_amp(s, m, i) << 1;
    }
    v->s[2] = nst;
}

static __attribute__((noinline)) void analog_render_x(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                      const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t sub = p[P_E0] == AW_SUB, i;
    int32_t det = p[P_E1], mul[2], dm[2], sa[CTL];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc1 = m->inc, inc2;
    int32_t jl = v->s[3];
    int32_t pb = m->pitch16;
    mul[1] = p[P_E2] * 258;
    mul[0] = 32767 - mul[1];
    if (m->amask) {
        pb = atg_pitch(m, 1);
        atg_analog(m, 0, &inc1, &inc2, &mul[0], &mul[1]);
    }
    analog_lvl(v, mul, dm);
    if (sub) {
        inc2 = (det ? cents_inc(pb, det, m->fine) : atg_osc_b(m)) >> 1;
    } else {
        inc2 = pitch_inc(clamp(pb + det * 3 + (((m->shape - (64 << 8)) * 3) >> 8), 0, 2047));
        if (m->fine)
            inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
    }
    for (i = 0; i < n; i++) {
        int32_t a = osc_saw(ph0, inc1), b;
        if (sub) {
            b = osc_pulse(ph1, inc2, 0x80000000u);
        } else {
            int32_t bl = blep(ph1, inc2);
            if (jl) {
                bl = (bl * ((jl - 1) >> 1)) >> 15;
                jl = 0;
            }
            b = (int32_t)(ph1 >> 16) - 32768 - bl;
            if (ph0 > 0xFFFFFFFFu - inc1)
                b -= (blep(ph0, inc1) * (int32_t)(ph1 >> 17)) >> 15;
        }
        ph0 += inc1;
        ph1 += inc2;
        if (!sub && ph0 < inc1) {
            uint32_t f = ph0 / ((inc1 >> 16) | 1u);
            uint32_t at = ph1 - f * (inc2 >> 16);
            jl = (int32_t)(at >> 16) + 1;
            ph1 = f * (inc2 >> 16);
        }
        mul[0] += dm[0], mul[1] += dm[1];
        sa[i] = mulq15(a, mul[0] >> 8) + mulq15(b, mul[1] >> 8);
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[3] = jl;
    analog_out(v, sa, out, n, m);
}

static inline __attribute__((always_inline)) int32_t analog_fold(int32_t x, int32_t g)
{
    int32_t u = (((x * g) >> 8) + 32768) & 0x1FFFF;
    return u < 65536 ? u - 32768 : 98304 - u;
}
static inline __attribute__((always_inline)) uint32_t analog_pw(const vmod_t *m, const int16_t *p)
{
    int64_t o = ((int64_t)(m->shape - (64 << 8)) << 15) + ((int64_t)p[P_E4] << 24);
    return 0x80000000u + (uint32_t)(int32_t)(o > 0x73333333 ? 0x73333333 : o < -0x73333333 ? -0x73333333 : o);
}

static __attribute__((noinline)) uint32_t analog_pw_line(voice_t *v, const vmod_t *m, const int16_t *p, int32_t *dw)
{
    uint32_t b = analog_pw(m, p) & ~(uint32_t)(CTL - 1u), a = v->s[5] ? (uint32_t)v->s[5] : b;
    v->s[5] = (int32_t)b;
    *dw = ((int32_t)(b >> CTL_LOG2) - (int32_t)(a >> CTL_LOG2));
    return a;
}

static inline __attribute__((always_inline)) void analog_osc(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                             const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t wave = (uint32_t)p[P_E0], i;
    int32_t det = p[P_E1], mix = p[P_E2], noise = p[P_E3];
    int32_t drive = 32768 + p[P_E6] * 512;
    uint32_t inc1 = m->inc;
    uint32_t inc2 = det ? cents_inc(m->pitch16, det, m->fine) : inc1;
    int32_t dw;
    uint32_t pw = analog_pw_line(v, m, p, &dw);
    if (wave == 1u)
        pw = 0x80000000u, dw = 0;
    int32_t m2 = mix * 258, m1 = 32767 - m2;
    if (m->amask)
        atg_analog(m, det, &inc1, &inc2, &m1, &m2);
    int32_t nz = noise * 200, drv = p[P_E6];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1];
    int32_t nst = v->s[2];
    for (i = 0; i < n; i++) {
        int32_t a, b, s;
        switch (wave) {
        case 1:
        case 4:
            pw += (uint32_t)dw;
            a = osc_pulse(ph0, inc1, pw);
            b = osc_pulse(ph1, inc2, pw);
            break;
        default:
            a = osc_saw(ph0, inc1);
            b = osc_saw(ph1, inc2);
            break;
        }
        ph0 += inc1;
        ph1 += inc2;
        s = mulq15(a, m1) + mulq15(b, m2);
        if (nz)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
        if (drv)
            s = softclip(((s >> 2) * (drive >> 2)) >> 11);
        out[i] += voice_amp(s, m, i) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[2] = nst;
}
typedef struct { uint32_t pw; int32_t g, dg, dw; } analog_wv_t;
static __attribute__((noinline)) void analog_wave_add(int32_t *d, uint32_t n, uint32_t wave, uint32_t ph, uint32_t inc, int32_t mul, int32_t dm, const analog_wv_t *w)
{
    int32_t *e = d + n, g = w->g;
    uint32_t pw = wave == 1u ? 0x80000000u : w->pw, dw = wave == 1u ? 0u : (uint32_t)w->dw;
    switch (wave) {
    case 1:
    case 4:
        for (; d < e; d++, ph += inc)
            pw += dw, *d += mulq15(osc_pulse(ph, inc, pw), (mul += dm) >> 8);
        break;
    case 2:
        for (; d < e; d++, ph += inc)
            *d += mulq15(osc_tri(ph), (mul += dm) >> 8);
        break;
    case 3:
        for (; d < e; d++, ph += inc)
            *d += mulq15(osc_sine(ph), (mul += dm) >> 8);
        break;
    case AW_FOLD:
        for (; d < e; d++, ph += inc) {
            g += w->dg;
            *d += mulq15(analog_fold(osc_tri(ph), 256 + ((g >> 8) * 903 >> 14)), (mul += dm) >> 8);
        }
        break;
    default:
        for (; d < e; d++, ph += inc)
            *d += mulq15(osc_saw(ph, inc), (mul += dm) >> 8);
        break;
    }
}
static __attribute__((noinline)) void analog_render_m(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t wa = (uint32_t)p[P_E0], own = wa >= AW_FOLD, wb = MXF(t).b[MX_E0], i, o;
    int32_t ww = own || !MXF(t).on ? 0 : MXF(t).w[MX_E0], w0 = mx_line(&v->s[1], &wa, &wb, &ww), det = p[P_E1];
    uint32_t inc[2] = {m->inc, det ? cents_inc(m->pitch16, det, m->fine) : m->inc};
    int32_t mul[2], dm[2], sa[CTL], sb[CTL];
    analog_wv_t w;
    int32_t a1 = clamp((p[P_E5] << 8) + m->shape - (64 << 8), 0, 127 << 8), a0 = v->s[6] ? v->s[6] - 1 : a1;
    mul[1] = p[P_E2] * 258;
    mul[0] = 32767 - mul[1];
    if (m->amask)
        atg_analog(m, det, &inc[0], &inc[1], &mul[0], &mul[1]);
    analog_lvl(v, mul, dm);
    w.pw = analog_pw_line(v, m, p, &w.dw);
    w.g = a0 << 8;
    w.dg = n ? ((a1 - a0) * 256) / (int32_t)n : 0;
    for (i = 0; i < n; i++)
        sa[i] = sb[i] = 0;
    for (o = 0; o < 2u; o++) {
        uint32_t ph = v->ph[o];
        analog_wave_add(sa, n, wa, ph, inc[o], mul[o], dm[o], &w);
        if (ww | w0)
            analog_wave_add(sb, n, wb, ph, inc[o], mul[o], dm[o], &w);
        v->ph[o] = ph + inc[o] * n;
    }
    if (ww | w0)
        for (i = 0; i < n; i++)
            sa[i] += (((sb[i] - sa[i]) >> 1) * (w0 + (((ww - w0) * (int32_t)(i + 1u)) >> CTL_LOG2))) >> 14;
    analog_out(v, sa, out, n, m);
    if (own)
        v->s[6] = a1 + 1;
}

static void analog_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t w = (uint32_t)p[P_E0], mix = (uint32_t)p[P_E2] * 258u;
    if (w == AW_SYNC || w == AW_SUB)
        analog_render_x(t, v, out, n, m);
    else if (w >= AW_FOLD || w == 2u || w == 3u || m->amask || (MXF(t).on && MXF(t).w[MX_E0]) || (uint32_t)v->s[1] != (1u << 31 | w << 22 | w << 16) ||
             (uint32_t)v->s[4] != (1u << 31 | mix << 16 | (32767u - mix)) || (uint32_t)v->s[0] != (1u << 31 | (uint32_t)p[P_E6] << 16 | (uint32_t)p[P_E3] * 200u))
        analog_render_m(t, v, out, n, m);
    else
        analog_osc(t, v, out, n, m);
}

static const preset_t ANALOG_PRESETS[] = {
    {"SAW LEAD", {0, 12, 64, 0, 0, 64, 10, 0}, {4, 70, 100, 50}, 20, 1, FX(0, 10, 45, 30), PAT(4)},
    {"SOFT PAD", {0, 20, 64, 4, 0, 64, 0, 0}, {80, 90, 110, 95}, 10, 0, FX(0, 60, 20, 70), PAT(5)},
    {"SQR BASS", {1, 0, 0, 0, 0, 64, 40, 0}, {0, 60, 40, 30}, 30, 1, FX(5, 0, 10, 10), PAT(2)},
    {"PWM STR", {4, 8, 40, 0, 0, 64, 0, 0}, {60, 80, 110, 85}, 8, 0, FX(0, 50, 20, 60), PAT(5)},
    {"ACID", {0, 0, 0, 0, 0, 64, 25, 0}, {0, 55, 20, 30}, 48, 1, FX(20, 0, 45, 15), PAT(1)},
    {"SINE KEY", {3, 6, 50, 0, 0, 64, 0, 0}, {2, 80, 30, 70}, 0, 0, FX(0, 30, 25, 40), PAT(6)},
    {"RAVE", {4, 30, 64, 0, 0, 64, 30, 0}, {20, 80, 110, 60}, 10, 1, FX(30, 40, 30, 30), PAT(13)},
    {"SUB BASS", {3, 0, 0, 0, 0, 64, 20, 0}, {0, 60, 100, 20}, 0, 1, FX(0, 0, 0, 10), PAT(8)},
    {"PLUCK", {0, 8, 50, 0, 0, 64, 0, 0}, {0, 88, 0, 60}, 55, 0, FX(0, 20, 50, 30), PAT(3)},
    {"BRASS", {0, 10, 64, 0, 0, 64, 10, 0}, {35, 70, 90, 45}, 40, 0, FX(0, 20, 20, 40), PAT(6)},
    {"WIND", {0, 0, 0, 90, 0, 64, 0, 0}, {60, 90, 60, 80}, 50, 0, FX(0, 30, 30, 70), PAT(5)},
    {"STRINGS", {0, 25, 64, 0, 0, 64, 0, 0}, {70, 90, 115, 90}, 5, 0, FX(0, 60, 20, 70), PAT(5)},
};

static const uint8_t ANALOG_UIORD[8] = {0, 1, 2, 3, 6, 4, 5, 7};

static const engine_t ENG_ANALOG = {
    .name = "ANALOG",
    .keep = 0x73,
    .page_title = {"OSC", "FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 7, 0, N_ANALOG_WAVE, 0},
        {"DTN", F_INT, 0, 127, 10, 0, "ct"},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"PW", F_PW, -64, 63, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 64, 0, 0},
        {"DRV", F_ADRVDB, 0, 127, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .presets = ANALOG_PRESETS,
    .npresets = NELEM(ANALOG_PRESETS),
    .note_on = analog_note_on,
    .render = analog_render,
    .desc = analog_desc,
    .knob = {P_FREEA, P_FREEB, P_ATK, P_REL},
    .uiord = ANALOG_UIORD,
    .atgt = ATG_ANALOG,
    .ufilt = 1,
};

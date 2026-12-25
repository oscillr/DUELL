/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static const char *const N_NOISE_MODE[] = {"ANALOG", "DUST", "DIGITAL", "METAL"};
enum { NZ_ANLG, NZ_DUST, NZ_LFSR, NZ_META };
static const char *const N_NOISE_LONG[] = {"23 BIT", "20 BIT", "17 BIT", "15 BIT", "13 BIT", "11 BIT", "9 BIT", "7 BIT", 0};
static const char *const N_NOISE_META[] = {"127 A", "127 B", "93", "63 A", "63 B", "31", "15", "7", 0};
static const param_desc_t NOISE_LONG = {"LENGTH", F_INT, 0, 127, 0, N_NOISE_LONG, 0};
static const param_desc_t NOISE_META = {"LENGTH", F_INT, 0, 127, 0, N_NOISE_META, 0};
static const param_desc_t NOISE_CLK = {"PITCH", F_INT, 0, 127, 0, 0, "st"};

static const uint32_t NOISE_TAPS[8] = {0x420000u, 0x90000u, 1u << 16 | 1u << 13, 0x6000u, 0x100Du, 0x500u, 0x110u, 0x60u};

static const struct { uint32_t w[4]; uint8_t len; int16_t hi, lo; } NOISE_SEQ[8] = {
    {{0xD13C50C1u, 0x91C2F95Cu, 0xA58DED6Cu, 0x01FD533Bu}, 127, 16128, -16384},
    {{0xDBD165F1u, 0x9E46A1FDu, 0x84C15692u, 0x019B1CEBu}, 127, 16128, -16384},
    {{0x41008001u, 0x00492402u, 0x00824824u, 0x00000000u}, 93, 16384, -3404},
    {{0x27179461u, 0x03F566EDu, 0x00000000u, 0x00000000u}, 63, 15872, -16384},
    {{0x75A6C487u, 0x02FCA8CFu, 0x00000000u, 0x00000000u}, 63, 15872, -16384},
    {{0x05763E69u, 0x00000000u, 0x00000000u, 0x00000000u}, 31, 15360, -16384},
    {{0x00000F59u, 0x00000000u, 0x00000000u, 0x00000000u}, 15, 14336, -16384},
    {{0x0000001Du, 0x00000000u, 0x00000000u, 0x00000000u}, 7, 12288, -16384},
};

static const param_desc_t *noise_desc(const track_t *t, uint32_t k)
{
    int32_t mode = t->p[P_E0];
    if (k == 5u && mode >= NZ_LFSR)
        return mode == NZ_LFSR ? &NOISE_LONG : &NOISE_META;
    if (k == 7u && mode >= NZ_LFSR)
        return &NOISE_CLK;
    return 0;
}

static uint32_t noise_inc(int32_t p)
{
    uint32_t sh = 0, inc;
    while (p > 2047) {
        p -= 192;
        sh++;
    }
    inc = pitch_inc((uint32_t)clamp(p, 0, 2047));
    return sh && inc >= 0x80000000u >> (sh - 1u) ? 0xFFFFFFFFu : inc << sh;
}

static uint32_t isqrt32(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}

static void noise_note_on(track_t *t, voice_t *v)
{
    uint32_t seed = (v->note + 1u) * 0x9E3779B9u ^ (uint32_t)v->fine * 0x85EBCA6Bu;
    (void)t;
    v->s[0] = v->s[1] = 0;
    v->s[2] = (int32_t)(seed ? seed : 1u);
    v->s[3] = 0;
    v->s[4] = v->s[5] = v->s[6] = v->s[7] = 0;
    v->ph[0] = 0;
    v->ph[1] = 0;
    v->ph[2] = 0;
}

static void noise_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = m->p;
    uint32_t mode = (uint32_t)p[P_E0] & 3u, sel = ((uint32_t)p[P_E5] >> 4) & 7u, i;
    int32_t drft = p[P_E6], crsh = mode < NZ_LFSR ? p[P_E7] : 0;
    int32_t rng = v->s[2], b0 = v->s[4], b1 = v->s[5], b2 = v->s[6], br = v->s[7];
    uint32_t ph = v->ph[0], reg = v->ph[1];
    int32_t drift = (int32_t)v->ph[2], d16 = 0, gain = 32767, gq, dg, colr, dcol, cut, cf, thr = 0, sh = 0, wand = 0, brn;
    uint32_t inc = 0, taps = NOISE_TAPS[sel];
    if (drft) {
        int32_t tg = v->s[3] >> 16, cnt = v->s[3] & 0xFFFF;
        if (--cnt <= 0) {
            uint32_t r = noise32(&rng);
            tg = (int32_t)(r >> 16) - 32768;
            cnt = 1024 + (int32_t)(r & 3071u);
        }
        v->s[3] = (int32_t)((uint32_t)tg << 16 | (uint32_t)cnt);
        drift += ((tg << 4) - drift) >> 10;
        d16 = ((drift >> 11) * drft * drft) >> 14;
        gain = 32767 - ((((32767 - (drift >> 4)) >> 1) * drft) >> 8);
    }
    colr = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8);
    brn = colr > (64 << 8);
    cf = colr <= (64 << 8) ? colr << 1 : ((colr - (64 << 8)) * 520) >> 8;
    cut = clamp(40 + ((m->ucn * 99) >> 6), 0, 127 << 8);
    if (d16 && (p[P_FREEA] < (int16_t)UF_STEPS || p[P_FREEC] > 0))
        wand = (d16 * 3093) >> 8;
    {
        int32_t wf = 32767 - ((colr * 230) >> 8), mk = (((((127 << 8) - cut) >> 8) * 7) * wf) >> 15;
        mk += 214 + (mode == NZ_DUST ? 512 : 0);
        if (mk > 1279)
            mk = 1279;
        gq = (4096 + ((mk & 255) << 4)) << (mk >> 8);
        gq = (gq * (gain >> 3)) >> 12;
        if (gq > 65535)
            gq = 65535;
    }
    {
        uint32_t o = (uint32_t)v->s[1];
        int32_t g0 = o ? (int32_t)(o & 0xFFFFu) : gq, c0 = o ? (int32_t)(o >> 16 & 0x7FFFu) : colr;
        v->s[1] = (int32_t)(1u << 31 | (uint32_t)colr << 16 | (uint32_t)gq);
        while (((g0 > gq ? g0 : gq) >> sh) > 4096)
            sh++;
        dg = gq - g0;
        gq = g0 << 5;
        dcol = colr - c0;
        if (dcol)
            colr = c0 << 5;
    }
    if (mode <= NZ_DUST && p[P_E5]) {
        uint32_t e = (uint32_t)p[P_E5] * 22u, r = 1u << (e >> 8);
        r += (r * (e & 255u)) >> 8;
        thr = (int32_t)((r * 97391u) >> 16);
    }
    if (mode == NZ_LFSR) {
        uint32_t mask = taps;
        inc = noise_inc(m->pitch16 + p[P_E7] * 16 + d16);
        mask = 0xFFFFFFFFu >> __builtin_clz(mask);
        if (!(reg & mask))
            reg = (uint32_t)rng | 1u;
        reg &= mask;
    } else if (mode == NZ_META) {
        inc = p[P_E7] || d16 ? noise_inc(m->pitch16 + p[P_E7] * 16 + d16) : m->inc;
    }
    for (i = 0; i < n; i++) {
        int32_t w, x, y;
        switch (mode) {
        case NZ_DUST:
        case NZ_ANLG: {
            uint32_t r = noise32(&rng);
            w = mode == NZ_ANLG ? (int32_t)(r >> 17) - 16384 : 0;
            if ((int32_t)(r & 0xFFFFu) < thr) {
                int32_t a = 8192 + (int32_t)((r >> 18) & 0x7FFFu);
                w += (r & 0x20000u) ? a : -a;
            }
            break;
        }
        case NZ_LFSR: {
            uint32_t o = ph;
            ph += inc;
            if (ph < o)
                reg = (reg >> 1) ^ (-(reg & 1u) & taps);
            w = (reg & 1u) ? 12000 : -12000;
            break;
        }
        default: {
            uint32_t j = ((ph >> 16) * NOISE_SEQ[sel].len) >> 16;
            ph += inc;
            w = (NOISE_SEQ[sel].w[j >> 5] >> (j & 31u)) & 1u ? NOISE_SEQ[sel].hi : NOISE_SEQ[sel].lo;
            break;
        }
        }
        x = w;
        gq += dg;
        if (dcol) {
            int32_t c = (colr += dcol) >> 5;
            cf = c << 1, brn = c > (64 << 8);
            if (brn)
                cf = ((c - (64 << 8)) * 520) >> 8;
        }
        if (colr) {
            int32_t pk;
            b0 = clamp(((b0 * 32690) >> 15) + ((w * 3245) >> 15), -65535, 65535);
            b1 = clamp(((b1 * 31555) >> 15) + ((w * 9716) >> 15), -65535, 65535);
            b2 = ((b2 * 18678) >> 15) + ((w * 17247) >> 14);
            pk = (b0 + b1 + b2 + ((w * 6055) >> 15)) >> 2;
            if (!brn) {
                x = w + mulq15(pk - w, cf);
            } else {
                br = clamp(((br * 32580) >> 15) + ((w * 3480) >> 15), -65535, 65535);
                x = pk + mulq15(br - pk, cf);
            }
        }
        y = soft_knee(((x >> 4) * (gq >> 5)) >> (8 + sh), 48000);
        if (mode == NZ_META) {
            reg += (uint32_t)(((y << (8 + sh)) - (int32_t)reg) >> 9);
            y = clamp(y - ((int32_t)reg >> (8 + sh)), -65535, 65535);
        }
        if (crsh) {
            if ((int32_t)--ph <= 0 || ph > 16u) {
                ph = 1u + (uint32_t)crsh / 8u;
                reg = (uint32_t)(y >> (crsh / 11) << (crsh / 11) << sh);
            }
            y = (int32_t)reg >> sh;
        }
        out[i] += voice_amp(y, m, i) << sh;
    }
    v->s[0] = wand;
    v->s[2] = rng;
    v->s[4] = b0;
    v->s[5] = b1;
    v->s[6] = b2;
    v->s[7] = br;
    v->ph[0] = ph;
    v->ph[1] = reg;
    v->ph[2] = (uint32_t)drift;
}

static const preset_t NOISE_PRESETS[] = {
    {"WIND", {NZ_ANLG, 64, 0, 0, 0, 0, 70, 0}, {90, 90, 110, 90}, 0, 0, FX(0, 30, 20, 80), PAT(5)},
    {"RAIN", {NZ_DUST, 30, 0, 0, 0, 105, 40, 0}, {10, 90, 127, 70}, 0, 0, FX(0, 0, 20, 70), PAT(5)},
    {"ARCADE", {NZ_LFSR, 0, 0, 0, 0, 112, 0, 84}, {0, 80, 0, 50}, 0, 0, FX(0, 0, 10, 20), PAT(3)},
    {"METAL", {NZ_META, 0, 0, 0, 0, 32, 0, 0}, {0, 75, 40, 60}, 10, 0, FX(0, 20, 30, 45), PAT(7)},
};

static const uint8_t NOISE_UIORD[8] = {0, 1, 5, 6, 7, 2, 3, 4};

static const engine_t ENG_NOISE = {
    .name = "NOISE",
    .page_title = {"SRC", "MOVE"},
    .edit = {
        {"MODE", F_ENUM, 0, 3, 0, N_NOISE_MODE, 0},
        {"COLR", F_PCT, 0, 127, 64, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"DENS", F_NDENS, 0, 127, 0, 0, 0},
        {"DRFT", F_NDRFT, 0, 127, 0, 0, 0},
        {"CRSH", F_CRHZ, 0, 127, 0, 0, 0},
    },
    .presets = NOISE_PRESETS,
    .npresets = NELEM(NOISE_PRESETS),
    .note_on = noise_note_on,
    .render = noise_render,
    .knob = {P_FREEA, P_FREEB, P_E1, P_REL},
    .keep = 0xF3,
    .desc = noise_desc,
    .uiord = NOISE_UIORD,
    .ufilt = 1,
};

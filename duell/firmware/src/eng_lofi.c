/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static const char *const N_BITS[] = {"4BIT", "4B/2", "8BIT", "1BIT", "STEP"};
static const char *const N_RWAVE[] = {"PLS", "TRI", "SAW", "NOISE", "SIN", "SAW 2", "BASS 1", "BASS 2",
                                      "ORGAN", "HOLLOW", "AH", "OH", "EE", "BUZZ", "STAIR"};
static const char *const N_RARP[] = {"OFF", "OCT", "MAJ", "MIN"};
enum { BITS_4BIT, BITS_4B2, BITS_8BIT, BITS_1BIT, BITS_STEP };
enum { RW_PLS, RW_TRI, RW_SAW, RW_NOIS, RW_SINE, RW_SAW2, RW_BAS1, RW_BAS2, RW_ORGN, RW_HOLW, RW_VOXA, RW_VOXO, RW_VOXE,
       RW_BUZZ, RW_STAIR, RW_NWAVE };

static const uint8_t WRAM[11][16] = {
    {0x89, 0xAC, 0xDE, 0xEF, 0xFF, 0xEE, 0xDC, 0xA9, 0x86, 0x53, 0x21, 0x10, 0x00, 0x11, 0x23, 0x56},
    {0x01, 0x12, 0x33, 0x45, 0x56, 0x77, 0x89, 0x9A, 0x56, 0x67, 0x88, 0x9A, 0xAB, 0xCC, 0xDE, 0xEF},
    {0xEE, 0xEF, 0xFF, 0xFF, 0xFF, 0xEE, 0xED, 0xDC, 0x11, 0x10, 0x00, 0x00, 0x00, 0x11, 0x12, 0x23},
    {0xCE, 0xFF, 0xED, 0xBA, 0x9A, 0xBD, 0xEF, 0xFE, 0xC9, 0x64, 0x21, 0x00, 0x00, 0x01, 0x24, 0x69},
    {0x8B, 0xEF, 0xED, 0xBA, 0x9A, 0xAA, 0x98, 0x77, 0x88, 0x87, 0x65, 0x55, 0x65, 0x42, 0x10, 0x14},
    {0x8D, 0xFE, 0xDD, 0xDD, 0xCD, 0xDD, 0xDE, 0xFD, 0x82, 0x01, 0x22, 0x22, 0x32, 0x22, 0x21, 0x02},
    {0x8F, 0xFC, 0xA7, 0x67, 0x89, 0x88, 0x88, 0x87, 0x88, 0x77, 0x77, 0x76, 0x78, 0x98, 0x53, 0x00},
    {0x8F, 0xEE, 0xFD, 0xDB, 0x98, 0x66, 0x66, 0x77, 0x88, 0x89, 0x99, 0x97, 0x64, 0x22, 0x01, 0x10},
    {0x7F, 0x96, 0xCF, 0xBB, 0xCC, 0xBB, 0xAA, 0x98, 0x77, 0x65, 0x54, 0x43, 0x34, 0x40, 0x39, 0x60},
    {0xF3, 0x00, 0x12, 0x22, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22},
    {0xFF, 0xFF, 0xFF, 0xFF, 0xAA, 0xAA, 0xAA, 0xAA, 0x55, 0x55, 0x55, 0x55, 0x00, 0x00, 0x00, 0x00},
};
#define Q4 2184

static const char *const N_DCY[] = {"CONST", "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10",
                                    "D11", "D12", "D13", "D14", "D15", "L1", "L2", "L3", "L4", "L5", "L6", "L7",
                                    "L8", "L9", "L10", "L11", "L12", "L13", "L14", "L15", 0};
static const param_desc_t LOFI_DCY = {"DCY", F_DCYMS, 0, 127, 0, N_DCY, 0};

static const param_desc_t LOFI_STEPPW = {"PULSE WIDTH", F_LPWS, 0, 127, 64, 0, 0};
static const param_desc_t LOFI_HALF = {"CRSH", F_CRHZ2, 0, 127, 0, 0, 0};

static const param_desc_t *lofi_desc(const track_t *t, uint32_t k)
{
    if (k == 3u && t->p[P_E0] == BITS_STEP)
        return &LOFI_DCY;
    if (k == 2u && t->p[P_E0] == BITS_STEP)
        return &LOFI_STEPPW;
    if (k == 3u && t->p[P_E0] == BITS_4B2)
        return &LOFI_HALF;
    return 0;
}

#define FRAME_Q16 ((240u * CTL * 65536u) / FS)
static int32_t step_period(int32_t b) { return b <= 16 ? b - 1 : b - 16; }

static void lofi_note_on(track_t *t, voice_t *v)
{
    v->s[0] = 0;
    v->s[1] = 0;
    v->s[2] = 0x7FFF;
    v->s[3] = 0;
    v->s[4] = 0;
    v->s[5] = 0;
    v->s[6] = 15 | (step_period(t->p[P_E3] >> 2) & 15) << 4;
    v->s[7] = 0;
}

#define LOFI_CUT 12
static __attribute__((noinline)) int32_t lofi_lvl(voice_t *v, int32_t vol, int32_t div, int32_t cut, int32_t g)
{
    int32_t to = cut == 1 ? 0 : vol * Q4 * g / (LOFI_CUT * LOFI_CUT * LOFI_CUT), l = v->s[6] >> 27 & 1 ? v->s[6] >> 12 & 32767 : to, d = to - l;
    l = d > -16 && d < 16 ? to : l + d / 2;
    v->s[6] = vol | div << 4 | cut << 8 | l << 12 | 1 << 27;
    return l;
}
static int32_t lofi_amp(track_t *t, voice_t *v, int32_t adsr)
{
    int32_t b = t->p[P_E3] >> 2, vol = v->s[6] & 15, div = (v->s[6] >> 4) & 15, cut = (v->s[6] >> 8) & 15;
    if (t->p[P_E0] != BITS_STEP)
        return adsr;
    if (!v->active)
        return 0;
    if (v->stage == 3u) {
        if (cut || v->env < (1 << 24) / 100) {
            cut = cut > 1 ? cut - 1 : cut ? 1 : LOFI_CUT;
            v->env = 1 << 16;
        }
        if ((cut == 1 || (b >= 1 && b <= 16 && !vol)) && (v->s[6] >> 12 & 32767) < 16) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
            return 0;
        }
    } else {
        v->env = 1 << 24;
    }
    cut = v->stage == 3u && cut ? cut : 0;
    const int32_t g = cut ? cut * cut * (3 * LOFI_CUT - 2 * cut) : LOFI_CUT * LOFI_CUT * LOFI_CUT;
    if (!b)
        return lofi_lvl(v, 15, div, cut, g);
    v->s[7] += (int32_t)FRAME_Q16;
    while (v->s[7] >= 65536) {
        v->s[7] -= 65536;
        if (div) {
            div--;
        } else {
            div = step_period(b);
            if (vol)
                vol--;
            else if (b > 16)
                vol = 15;
        }
    }
    return lofi_lvl(v, vol, div, cut, g);
}

static inline int32_t lofi_basic(uint32_t wave, uint32_t ph0, uint32_t duty, uint32_t stepc)
{
    if (wave == RW_TRI) {
        uint32_t k = ph0 >> 27;
        return stepc ? (int32_t)(k < 16u ? 15u - k : k - 16u) * (2 * Q4) - 15 * Q4 : osc_tri(ph0);
    }
    if (wave == RW_SAW)
        return (int32_t)(ph0 >> 16) - 32768;
    return ph0 < duty ? 32767 : -32768;
}
static inline __attribute__((always_inline)) void lofi_body(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                            const vmod_t *m, const int xf)
{
    static const uint8_t STEP_DUTY[4] = {1, 2, 4, 6};
    const int16_t *p = m->p;
    uint32_t chip = (uint32_t)p[P_E0], wave = (uint32_t)p[P_E1], i;
    uint32_t stepc = chip == BITS_STEP;
    uint32_t duty = stepc ? 0x20000000u * STEP_DUTY[(p[P_E2] / 32) & 3]
                          : 0x20000000u * (1u + (uint32_t)p[P_E2] / 32u);
    int32_t crush = stepc ? 0 : p[P_E3];
    int32_t bits = chip == BITS_8BIT ? 8 : chip == BITS_1BIT ? 1 : 4;
    int32_t hold = 1 + crush / 8 + (chip == 1u ? 1 : 0);
    int32_t lpk = 3000 + (p[P_E7] << 8) + (m->cutoff > 0 ? m->cutoff : 0);
    static const int8_t ARPS[4][3] = {{0, 0, 0}, {0, 12, 0}, {0, 4, 7}, {0, 3, 7}};
    int32_t ar = p[P_E6];
    uint32_t xs = 1u << 31 | wave << 22 | wave << 16;
    int32_t pitch, held = v->s[0], cnt = (int8_t)v->s[1], lp = v->s[4];
    uint32_t inc, ph0 = v->ph[0], lfsr = (uint32_t)v->s[2] & 0x7FFFu, dw0 = (uint32_t)v->s[2] >> 16;
    int32_t dd, ww = 0, dw = 0;
    uint32_t wo = 0;
    if (xf) {
        uint32_t o = (uint32_t)v->s[1] >> 8;
        int32_t st = (int32_t)(o ? 1u << 31 | (o >> 19 & 15u) << 22 | (o >> 15 & 15u) << 16 | (o & 0x7FFFu) : 0u), w1 = MXF(t).on && wave <= RW_SAW ? MXF(t).w[MX_E0 + 1u] : 0;
        wo = MXF(t).b[MX_E0 + 1u];
        ww = mx_line_x(&st, &wave, &wo, &w1);
        dw = w1 - ww;
        ww <<= CTL_LOG2;
        xs = (uint32_t)st;
    }
    const uint8_t *wr = WRAM[(wave >= RW_SINE && wave < RW_NWAVE ? wave - RW_SINE : 0u)];
    int32_t wdc = 0;
    if (m->shape != (64 << 8)) {
        int64_t d = (int64_t)duty + (int64_t)(m->shape - (64 << 8)) * 32768;
        duty = (uint32_t)(d < 0x10000000 ? 0x10000000 : d > 0xF0000000LL ? 0xF0000000LL : d);
    }
    v->s[2] = (int32_t)(duty & 0xFFFF0000u);
    dd = dw0 ? ((int32_t)(duty >> 16) - (int32_t)dw0) * (65536 / (int32_t)CTL) : 0;
    if (dd)
        duty = dw0 << 16;
    if (wave >= RW_SINE) {
        int32_t sum = 0;
        for (i = 0; i < 16u; i++)
            sum += bits == 1 ? ((wr[i] >> 7) + ((wr[i] >> 3) & 1)) * 2 - 2 : (wr[i] >> 4) + (wr[i] & 15) - 15;
        wdc = bits == 1 ? sum * 32767 / 32 : sum * 2 * Q4 / 32;
    }
    if (v->s[3] < 4096)
        v->s[3] += p[P_E4] / 8;
    v->s[5]++;
    pitch = m->pitch16 - v->s[3] + ARPS[ar & 3][(v->s[5] / 28) % 3] * 16;
    inc = pitch_inc(clamp(pitch, 0, 2047));
    inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
    if (p[P_E5])
        inc += (uint32_t)(((int32_t)(inc >> 12) * (((osc_sine(v->ph[1]) >> 8) * p[P_E5]) >> 4)) >> 4);
    v->ph[1] += 0x01000000u;
    if (lpk > 32767)
        lpk = 32767;
    AMP_RAMP(m);
    for (i = 0; i < n; i++) {
        int32_t s, pdc = 0;
        duty += (uint32_t)dd;
        ww += dw;
        if (--cnt <= 0) {
            uint32_t q = bits < 16;
            cnt = hold;
            switch (wave >= RW_SINE ? (uint32_t)RW_SINE : wave) {
            case RW_TRI:
                if (stepc) {
                    uint32_t k = ph0 >> 27;
                    s = (int32_t)(k < 16u ? 15u - k : k - 16u) * (2 * Q4) - 15 * Q4;
                    q = 0;
                } else {
                    s = osc_tri(ph0);
                }
                break;
            case RW_SAW:
                s = (int32_t)(ph0 >> 16) - 32768;
                break;
            case RW_NOIS: {
                uint32_t l = lfsr;
                if ((ph0 + inc * (uint32_t)hold) < ph0 || chip == 3u)
                    l = (l >> 1) | (((l ^ (l >> 1)) & 1u) << 14);
                lfsr = l;
                s = (l & 1u) ? 32767 : -32768;
                break;
            }
            case RW_SINE: {
                uint32_t k = ph0 >> 27, b = wr[k >> 1];
                b = (k & 1u) ? b & 15u : b >> 4;
                s = (bits == 1 ? (b >= 8u ? 32767 : -32767) : ((int32_t)b * 2 - 15) * Q4) - wdc;
                q = 0;
                break;
            }
            default:
                s = ph0 < duty ? 32767 : -32768;
                pdc = (int32_t)(duty >> 16) - 32768;
                break;
            }
            if (xf && (ww | dw)) {
                const int32_t od = wo == RW_PLS ? (int32_t)(duty >> 16) - 32768 : 0;
                pdc += (int32_t)(((int64_t)(od - pdc) * (ww >> CTL_LOG2)) >> 15);
                s += (int32_t)(((int64_t)(lofi_basic(wo, ph0, duty, stepc) - s) * (ww >> CTL_LOG2)) >> 15);
            }
            if (q)
                s = ((s + (1 << (15 - bits))) >> (16 - bits)) << (16 - bits);
            if (crush > 64)
                s = (s >> 12) << 12;
            held = s - pdc;
        }
        ph0 += inc;
        lp += mulq15(clamp(held - lp, -65536, 65536), lpk);
        out[i] += voice_amp_r(lp, AMP_NEXT());
    }
    v->ph[0] = ph0;
    v->s[0] = held;
    v->s[1] = (int32_t)((uint32_t)(cnt & 255) | (1u << 23 | (xs >> 22 & 15u) << 19 | (xs >> 16 & 15u) << 15 | (xs & 0x7FFFu)) << 8);
    v->s[2] |= (int32_t)lfsr;
    v->s[4] = lp;
}
static __attribute__((noinline)) void lofi_render_m(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    lofi_body(t, v, out, n, m, 1);
}
static __attribute__((noinline)) void lofi_go(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m) { lofi_render_m(t, v, out, n, m); }
static void lofi_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if ((MXF(t).on && MXF(t).w[MX_E0 + 1u]) || ((uint32_t)v->s[1] >> 8 & 0x7FFFu))
        lofi_go(t, v, out, n, m);
    else
        lofi_body(t, v, out, n, m, 0);
}

static const preset_t LOFI_PRESETS[] = {
    {"PULSE LD", {0, 0, 32, 0, 0, 20, 0, 127}, {0, 60, 90, 30}, 0, 1, FX(0, 0, 40, 20), PAT(4)},
    {"WAVE BASS", {1, 1, 0, 0, 0, 0, 0, 90}, {0, 50, 70, 20}, 0, 1, FX(0, 0, 10, 0), PAT(2)},
    {"ARP 8BIT", {2, 0, 96, 0, 0, 0, 2, 110}, {0, 60, 80, 40}, 0, 0, FX(0, 0, 30, 20), PAT(13)},
    {"WAVE LEAD", {0, 10, 64, 0, 0, 18, 0, 110}, {0, 70, 90, 30}, 0, 1, FX(0, 0, 40, 25), PAT(3)},
    {"STEP LEAD", {4, 0, 40, 34, 0, 16, 0, 127}, {0, 64, 127, 55}, 0, 1, FX(0, 0, 40, 20), PAT(4)},
};

static const engine_t ENG_LOFI = {
    .name = "LOFI",
    .page_title = {"LOFI", "MOTN"},
    .edit = {
        {"BITS", F_ENUM, 0, 4, 0, N_BITS, 0},
        {"WAVE", F_ENUM, 0, RW_NWAVE - 1, 0, N_RWAVE, 0},
        {"PULSE WIDTH", F_LPW, 0, 127, 64, 0, 0},
        {"CRSH", F_CRHZ, 0, 127, 0, 0, 0},
        {"SWP", F_SWEEP, 0, 127, 0, 0, 0},
        {"VIB", F_VIBCT, 0, 127, 0, 0, 0},
        {"ARP", F_ENUM, 0, 3, 0, N_RARP, 0},
        {"TONE", F_TONEHZ, 0, 127, 127, 0, 0},
    },
    .presets = LOFI_PRESETS,
    .npresets = NELEM(LOFI_PRESETS),
    .note_on = lofi_note_on,
    .render = lofi_render,
    .knob = {P_E1, P_E2, P_E3, P_REL},
    .keep = 0x17,
    .amp = lofi_amp,
    .desc = lofi_desc,
    .ufilt = 1,
};

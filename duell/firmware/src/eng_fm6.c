/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* * (Apache-2.0); this file is the Felucca engine around it. */
#include "fm6_core.c"
#include "felucca_fm6.h"

#define ENGI_FM6 12u
#define FM6_POLY 12
#define FM6_POLY_COMB 6
#define FM6_OWN FM6_NDEFAULT
#define FM6_NBANK 32u
#define FM6_XBASE (FM6_OWN + FM6_NBANK + 1u)
#define FM6_PACKED 128u

static uint8_t fm6_patch[NTRK][FP_SIZE + 1u];
static volatile uint8_t fm6_pgen[NTRK];
static uint8_t fm6_slot[NTRK];
static uint8_t fm6_own[NTRK][FM6_PACKED] __attribute__((section(".pool")));
static uint8_t fm6_own_ok;
static struct {
    uint8_t p[FP_SIZE + 1u];
    uint8_t gen, alg, fb, ok;
    int16_t e[7];
    int16_t env[4];
    uint32_t mk;
    int32_t dt[6];
} fm6_eff[NLIVE];
static uint32_t (*fm6_morph)(uint32_t tr, uint8_t *p);
static fm6_lfo_t fm6_lfo[NLIVE];
static int32_t fm6_lfo_v[NLIVE], fm6_lfo_d[NLIVE];
ENG_MEM_FITS("FM6", sizeof(fm6_note_t) * FM6_POLY);
static uint8_t fm6_comb[NLIVE];
static uint32_t fm6_bank_used __attribute__((section(".pool")));
static int (*fm6_bank_read)(uint32_t k, uint8_t *pk) __attribute__((section(".pool")));

static int32_t fm6_bank_slot(int32_t s)
{
    return s > (int32_t)FM6_OWN && s <= (int32_t)(FM6_OWN + FM6_NBANK) ? s - (int32_t)FM6_OWN - 1 : -1;
}
static int32_t fm6_xslot(int32_t s)
{
    return s >= (int32_t)FM6_XBASE && s < (int32_t)(FM6_XBASE + FM6_NXF) ? s - (int32_t)FM6_XBASE : -1;
}
static int fm6_slot_ok(int32_t s)
{
    int32_t k = fm6_bank_slot(s);
    return k < 0 ? (s >= 0 && s <= (int32_t)FM6_OWN) || fm6_xslot(s) >= 0 : (int)((fm6_bank_used >> k) & 1u);
}

static uint32_t fm6_max(uint32_t i)
{
    static const uint8_t OPMAX[21] = {99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14};
    static const uint8_t VMAX[19] = {99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};
    if (i < 126u)
        return OPMAX[i % 21u];
    if (i < FP_NAME)
        return VMAX[i - 126u];
    return 126u;
}

static void fm6_sanitize(uint8_t *v)
{
    uint32_t i;
    for (i = 0; i < FP_SIZE; i++) {
        if (i >= FP_NAME)
            v[i] = v[i] < 32u || v[i] > 126u ? ' ' : v[i];
        else if (v[i] > fm6_max(i))
            v[i] = (uint8_t)fm6_max(i);
    }
    v[FP_SIZE] = 0;
}

static void fm6_unpack(const uint8_t *b, uint8_t *v)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = b + k * 17u;
        uint8_t *d = v + k * FP_OP;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[FP_LC] = o[11] & 3u;
        d[FP_RC] = (o[11] >> 2) & 3u;
        d[FP_RS] = o[12] & 7u;
        d[FP_DET] = (o[12] >> 3) & 15u;
        d[FP_AMS] = o[13] & 3u;
        d[FP_KVS] = (o[13] >> 2) & 7u;
        d[FP_OL] = o[14] & 0x7Fu;
        d[FP_MODE] = o[15] & 1u;
        d[FP_FC] = (o[15] >> 1) & 31u;
        d[FP_FF] = o[16] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        v[FP_PR1 + i] = b[102 + i] & 0x7Fu;
    v[FP_ALG] &= 31u;
    v[FP_FB] = b[111] & 7u;
    v[FP_OKS] = (b[111] >> 3) & 1u;
    for (i = 0; i < 4u; i++)
        v[FP_LFS + i] = b[112 + i] & 0x7Fu;
    v[FP_LKS] = b[116] & 1u;
    v[FP_LFW] = (b[116] >> 1) & 7u;
    v[FP_LPMS] = (b[116] >> 4) & 7u;
    v[FP_TRNSP] = b[117] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        v[FP_NAME + i] = b[118 + i] & 0x7Fu;
    fm6_sanitize(v);
}

static void fm6_pack(const uint8_t *v, uint8_t *b)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = v + k * FP_OP;
        uint8_t *d = b + k * 17u;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[11] = (uint8_t)((o[FP_LC] & 3u) | (o[FP_RC] & 3u) << 2);
        d[12] = (uint8_t)((o[FP_RS] & 7u) | (o[FP_DET] & 15u) << 3);
        d[13] = (uint8_t)((o[FP_AMS] & 3u) | (o[FP_KVS] & 7u) << 2);
        d[14] = o[FP_OL] & 0x7Fu;
        d[15] = (uint8_t)((o[FP_MODE] & 1u) | (o[FP_FC] & 31u) << 1);
        d[16] = o[FP_FF] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        b[102 + i] = v[FP_PR1 + i] & 0x7Fu;
    b[110] &= 31u;
    b[111] = (uint8_t)((v[FP_FB] & 7u) | (v[FP_OKS] & 1u) << 3);
    for (i = 0; i < 4u; i++)
        b[112 + i] = v[FP_LFS + i] & 0x7Fu;
    b[116] = (uint8_t)((v[FP_LKS] & 1u) | (v[FP_LFW] & 7u) << 1 | (v[FP_LPMS] & 7u) << 4);
    b[117] = v[FP_TRNSP] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        b[118 + i] = v[FP_NAME + i] & 0x7Fu;
}

static int32_t fm6_rate_d(int32_t r) { return ((99 - r) * 127 + 49) / 99; }
static int32_t fm6_level_d(int32_t l) { return (l * 127 + 49) / 99; }
static void fm6_env_derive(const uint8_t *p, uint32_t alg, int32_t *d)
{
    uint32_t car = fm6_carriers(alg), k, best = 0;
    int32_t top = -1, drop2, drop3;
    const uint8_t *op;
    for (k = 0; k < 6u; k++) {
        uint32_t ki = 5u - k;
        if (((car >> ki) & 1u) && (int32_t)p[ki * FP_OP + FP_OL] > top) {
            top = p[ki * FP_OP + FP_OL];
            best = ki;
        }
    }
    op = p + best * FP_OP;
    drop2 = (int32_t)op[FP_L1] - (int32_t)op[FP_L1 + 1];
    drop3 = (int32_t)op[FP_L1 + 1] - (int32_t)op[FP_L1 + 2];
    d[0] = fm6_rate_d(op[FP_R1]);
    d[1] = fm6_rate_d(drop3 > drop2 ? op[FP_R1 + 2] : op[FP_R1 + 1]);
    d[2] = fm6_level_d(op[FP_L1 + 2]);
    d[3] = fm6_rate_d(op[FP_R1 + 3]);
}
static int32_t fm6_env_steps(int32_t x) { return x >= 0 ? (x * 99 + 126) / 127 : -((-x * 99 + 126) / 127); }
static uint8_t fm6_dlast[NTRK][4];
static uint8_t fm6_dok;
enum { FM6_LOOK_FOLLOW, FM6_LOOK_NEW, FM6_LOOK_KEEP };
static void fm6_env_look(uint32_t tr, int mode)
{
    static const uint8_t ID[4] = {P_ATK, P_DEC, P_SUS, P_REL};
    track_t *t;
    int32_t d[4];
    uint32_t k, e0;
    tr %= NTRK;
    t = &trk[tr];
    if (t->eng_req != ENGI_FM6)
        return;
    e0 = (uint32_t)t->p[P_E0];
    fm6_env_derive(fm6_patch[tr], e0 >= 1u && e0 <= 32u ? e0 - 1u : fm6_patch[tr][FP_ALG] & 31u, d);
    if (mode == FM6_LOOK_FOLLOW && !((fm6_dok >> tr) & 1u))
        mode = FM6_LOOK_KEEP;
    for (k = 0; k < 4u; k++) {
        if (mode == FM6_LOOK_NEW)
            t->p[ID[k]] = (int16_t)d[k];
        else if (mode == FM6_LOOK_FOLLOW && d[k] != (int32_t)fm6_dlast[tr][k])
            t->p[ID[k]] = (int16_t)clamp(t->p[ID[k]] + d[k] - (int32_t)fm6_dlast[tr][k], 0, 127);
        fm6_dlast[tr][k] = (uint8_t)d[k];
    }
    fm6_dok |= (uint8_t)(1u << tr);
}
static int fm6_env_of_slot(int16_t *v)
{
    static const uint8_t ID[4] = {P_ATK, P_DEC, P_SUS, P_REL};
    uint8_t p[FP_SIZE + 1u];
    int32_t d[4], s = v[P_E7], x = fm6_xslot(s);
    uint32_t e0 = (uint32_t)v[P_E0], k;
    if (x >= 0)
        fm6_unpack(FM6_XDEFAULT[x], p);
    else if (s >= 0 && s < (int32_t)FM6_NDEFAULT)
        fm6_unpack(FM6_DEFAULT[s], p);
    else
        return 0;
    fm6_sanitize(p);
    fm6_env_derive(p, e0 >= 1u && e0 <= 32u ? e0 - 1u : p[FP_ALG] & 31u, d);
    for (k = 0; k < 4u; k++)
        v[ID[k]] = (int16_t)d[k];
    return 1;
}
static int32_t fm6_env_knob(const track_t *t, const int16_t *vp)
{
    if (t->eng_req != ENGI_FM6 || vp < &t->p[P_ATK] || vp > &t->p[P_REL])
        return -1;
    return (int32_t)(vp - &t->p[P_ATK]);
}
static int32_t fm6_env_value(const track_t *t, uint32_t k)
{
    int32_t d[4];
    uint32_t tr = TRK_IX(t), e0 = (uint32_t)t->p[P_E0];
    fm6_env_derive(fm6_patch[tr], e0 >= 1u && e0 <= 32u ? e0 - 1u : fm6_patch[tr][FP_ALG] & 31u, d);
    return d[k & 3u];
}

static void fm6_set_patch(uint32_t tr, const uint8_t *v)
{
    uint8_t s[FP_SIZE + 1u];
    tr %= NTRK;
    memcpy(s, v, FP_SIZE);
    fm6_sanitize(s);
    memcpy(fm6_patch[tr], s, FP_SIZE + 1u);
    RING_PUBLISH();
    fm6_pgen[tr]++;
}

static int fm6_load_slot(uint32_t tr, uint32_t s)
{
    uint8_t v[FP_SIZE + 1u], pk[FM6_PACKED];
    int32_t k = fm6_bank_slot((int32_t)s), x = fm6_xslot((int32_t)s);
    if (x >= 0) {
        memcpy(pk, FM6_XDEFAULT[x], FM6_PACKED);
    } else if (k < 0) {
        s %= FM6_NDEFAULT;
        memcpy(pk, FM6_DEFAULT[s], FM6_PACKED);
    } else if (!fm6_slot_ok((int32_t)s) || !fm6_bank_read || fm6_bank_read((uint32_t)k, pk)) {
        return 1;
    }
    fm6_unpack(pk, v);
    fm6_set_patch(tr, v);
    fm6_slot[tr % NTRK] = (uint8_t)s;
    fm6_env_look(tr, FM6_LOOK_NEW);
    return 0;
}

static int32_t fm6_adopt_slot(const uint8_t *patch, int32_t s)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t k, f = s >= 0 && s < (int32_t)FM6_NDEFAULT ? (uint32_t)s : 0u;
    for (k = 0; k < FM6_NDEFAULT; k++) {
        fm6_unpack(FM6_DEFAULT[(f + k) % FM6_NDEFAULT], v);
        if (!memcmp(v, patch, FP_SIZE))
            return (int32_t)((f + k) % FM6_NDEFAULT);
    }
    for (k = 0; k < FM6_NXF; k++) {
        fm6_unpack(FM6_XDEFAULT[k], v);
        if (!memcmp(v, patch, FP_SIZE))
            return (int32_t)(FM6_XBASE + k);
    }
    return (int32_t)FM6_OWN;
}

static void fm6_adopt(uint32_t tr)
{
    track_t *t = &trk[tr % NTRK];
    int32_t s = t->p[P_E7];
    tr %= NTRK;
    fm6_own_ok &= (uint8_t)~(1u << tr);
    if (t->eng_req == ENGI_FM6) {
        s = fm6_adopt_slot(fm6_patch[tr], s);
        t->p[P_E7] = (int16_t)s;
    }
    fm6_slot[tr] = (uint8_t)s;
    fm6_env_look(tr, FM6_LOOK_KEEP);
}

static void fm6_track_loaded(const track_t *t)
{
    uint32_t tr = TRK_IX(t);
    if (tr < NTRK && t->eng_req == ENGI_FM6) {
        fm6_own_ok &= (uint8_t)~(1u << tr);
        if ((t->p[P_E7] >= 0 && t->p[P_E7] < (int32_t)FM6_NDEFAULT) || fm6_xslot(t->p[P_E7]) >= 0)
            fm6_load_slot(tr, (uint32_t)t->p[P_E7]);
        else
            fm6_adopt(tr);
        fm6_env_look(tr, FM6_LOOK_NEW);
    }
}

static void fm6_init(void)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t tr;
    fm6_unpack(FM6_INIT, v);
    for (tr = 0; tr < NTRK; tr++) {
        fm6_set_patch(tr, v);
        fm6_slot[tr] = 0xFFu;
    }
}

static void fm6_poll(void)
{
    uint32_t tr, bit;
    for (tr = 0; tr < NTRK; tr++) {
        int32_t s = trk[tr].p[P_E7];
        bit = 1u << tr;
        if (trk[tr].eng_req != ENGI_FM6) {
            fm6_dok &= (uint8_t)~bit;
            continue;
        }
        fm6_env_look(tr, FM6_LOOK_FOLLOW);
        if (s == fm6_slot[tr])
            continue;
        if (s < 0 || (s >= (int32_t)FM6_NDEFAULT && fm6_bank_slot(s) < 0 && fm6_xslot(s) < 0)) {
            if (fm6_own_ok & bit) {
                uint8_t v[FP_SIZE + 1u];
                fm6_unpack(fm6_own[tr], v);
                fm6_set_patch(tr, v);
            }
            fm6_own_ok &= (uint8_t)~bit;
            fm6_slot[tr] = FM6_OWN;
            if (s != FM6_OWN)
                trk[tr].p[P_E7] = FM6_OWN;
            continue;
        }
        if (fm6_slot[tr] == FM6_OWN && !(fm6_own_ok & bit) && fm6_slot_ok(s)) {
            fm6_pack(fm6_patch[tr], fm6_own[tr]);
            fm6_own_ok |= (uint8_t)bit;
        }
        if (fm6_load_slot(tr, (uint32_t)s))
            trk[tr].p[P_E7] = (int16_t)(fm6_slot[tr] <= FM6_OWN + FM6_NBANK + FM6_NXF ? fm6_slot[tr] : FM6_OWN);
    }
}

__attribute__((noinline)) static uint32_t fm6_env_offsets(int16_t *env, const uint8_t *p, uint32_t alg, const int16_t *ek, int32_t *eoff)
{
    int32_t ed[4], k;
    uint32_t on = 0;
    fm6_env_derive(p, alg, ed);
    for (k = 0; k < 4; k++) {
        env[k] = (uint8_t)ek[k];
        eoff[k] = fm6_env_steps(clamp(ek[k], 0, 127) - ed[k]);
        on |= (uint32_t)(eoff[k] != 0);
    }
    return on;
}
__attribute__((noinline)) static void fm6_env_apply(uint8_t *op, const int32_t *eoff)
{
    static const uint8_t RI[4] = {0, 1, 1, 3};
    int32_t l2 = op[FP_L1 + 1], l3 = op[FP_L1 + 2], cap = l2 > l3 ? l2 : l3, j;
    for (j = 0; j < 4; j++)
        op[FP_R1 + j] = (uint8_t)clamp(op[FP_R1 + j] - eoff[RI[j]], 0, 99);
    if (eoff[2]) {
        int32_t n2 = clamp(l2 + eoff[2], 0, 99), n3 = clamp(l3 + eoff[2], 0, 99);
        op[FP_L1 + 1] = (uint8_t)(n2 > cap ? cap : n2);
        op[FP_L1 + 2] = (uint8_t)(n3 > cap ? cap : n3);
    }
}
static void fm6_sync(const track_t *t)
{
    uint32_t tr = TRK_IX(t), k, j, car, n = 0;
    const int16_t *e = &t->p[P_E0];
    int32_t meg, step, eoff[4];
    uint32_t mk, eon = 0;
    const int16_t *ek = &t->p[P_ATK];
    if (tr >= NLIVE)
        return;
    mk = fm6_morph ? fm6_morph(tr, 0) : 0u;
    if (fm6_eff[tr].ok && fm6_eff[tr].gen == fm6_pgen[tr] && fm6_eff[tr].mk == mk) {
        for (k = 0; k < 7u && fm6_eff[tr].e[k] == e[k]; k++)
            ;
        if (k == 7u && fm6_eff[tr].env[0] == ek[0] && fm6_eff[tr].env[1] == ek[1] && fm6_eff[tr].env[2] == ek[2] && fm6_eff[tr].env[3] == ek[3])
            return;
    }
    fm6_eff[tr].gen = fm6_pgen[tr];
    memcpy(fm6_eff[tr].p, fm6_patch[tr], FP_SIZE);
    fm6_eff[tr].mk = mk;
    eon = fm6_env_offsets(fm6_eff[tr].env, fm6_eff[tr].p, e[0] >= 1 && e[0] <= 32 ? (uint32_t)e[0] - 1u : fm6_eff[tr].p[FP_ALG] & 31u, ek, eoff);
    if (mk)
        fm6_morph(tr, fm6_eff[tr].p);
    for (k = 0; k < 7u; k++)
        fm6_eff[tr].e[k] = e[k];
    {
        uint8_t *p = fm6_eff[tr].p;
        uint32_t alg = e[0] >= 1 && e[0] <= 32 ? (uint32_t)e[0] - 1u : p[FP_ALG] & 31u;
        fm6_eff[tr].alg = (uint8_t)alg;
        fm6_eff[tr].fb = (uint8_t)clamp(p[FP_FB] + e[1], 0, 7);
        car = fm6_carriers(alg);
        meg = clamp(e[4], -64, 63) * 40 / 64;
        step = clamp(e[6], 0, 127) * (12 * 13981) / 127;
        for (k = 0; k < 6u; k++) {
            uint8_t *op = p + (5u - k) * FP_OP;
            uint32_t ki = 5u - k;
            fm6_eff[tr].dt[ki] = 0;
            if ((car >> ki) & 1u) {
                static const int8_t SPREAD[6] = {0, 1, -1, 2, -2, 3};
                fm6_eff[tr].dt[ki] = SPREAD[n++] * step;
                if (eon)
                    fm6_env_apply(op, eoff);
                continue;
            }
            if (!op[FP_MODE])
                op[FP_FC] = (uint8_t)clamp(op[FP_FC] + e[3], 0, 31);
            for (j = 0; j < 4u; j++)
                op[FP_R1 + j] = (uint8_t)clamp(op[FP_R1 + j] - meg, 0, 99);
            op[FP_KVS] = (uint8_t)clamp(op[FP_KVS] + e[5], 0, 7);
        }
        fm6_lfo_reset(&fm6_lfo[tr], p);
    }
    fm6_eff[tr].ok = 1;
}

static fm6_note_t *fm6_note_of(track_t *t, voice_t *v)
{
    uint32_t i;
    if (t < &trk[0] || t >= &trk[NLIVE])
        return 0;
    i = VOX_IX(t, v);
    return i < (fm6_comb[TRK_IX(t)] ? FM6_POLY_COMB : FM6_POLY) ? (fm6_note_t *)ENG_MEM(TRK_IX(t)) + i : 0;
}

static void fm6_note_on(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = TRK_IX(t);
    const uint8_t *p;
    if (!n)
        return;
    fm6_sync(t);
    p = fm6_eff[tr].p;
    if (!v->env && !v->env_out)
        n->mlq = FM6_MLQ0, n->dc = n->live = 0;
    fm6_note_init(n, p, (int32_t)v->note + p[FP_TRNSP] - 24, v->mvel ? v->mvel : v->vel, !n->live);
    fm6_lfo_key(&fm6_lfo[tr]);
}

static void fm6_block(track_t *t)
{
    uint32_t tr = TRK_IX(t);
    if (tr >= NTRK)
        return;
    fm6_sync(t);
    fm6_lfo_v[tr] = fm6_lfo_sample(&fm6_lfo[tr]);
    fm6_lfo_d[tr] = fm6_lfo_delay(&fm6_lfo[tr]);
}

static __attribute__((noinline)) int32_t fm6_sub_follow(track_t *t, voice_t *v)
{
    const fm6_note_t *n = fm6_note_of(t, v);
    uint32_t car, k;
    int32_t g = 0;
    if (!n || !n->live)
        return 0;
    car = fm6_carriers(fm6_eff[TRK_IX(t)].alg);
    for (k = 0; k < 6u; k++)
        if ((car >> k & 1u) && n->op[k].gain_out > g)
            g = n->op[k].gain_out;
    return g >= (1 << 25) ? 32767 : g >> 10;
}

static int fm6_done(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = TRK_IX(t);
    if (!n || !n->live)
        return 1;
    if (!fm6_note_done(n, fm6_eff[tr].p, fm6_eff[tr].alg))
        return 0;
    n->live = 0;
    return 1;
}

static __attribute__((noinline)) const int32_t *atg_fm6(const vmod_t *m, const int32_t *dt, int32_t *dt2, int32_t *ul)
{
    int32_t d = (int32_t)(((int64_t)m->adelta * ((1 << 24) / 12)) >> 4), g = m->again, lg;
    uint32_t k;
    if (g <= 32) {
        lg = -(10 << 24);
    } else {
        int32_t e = 0;
        uint32_t x = (uint32_t)g;
        while (x < 16384u) {
            x <<= 1;
            e++;
        }
        lg = -(e << 24) - (int32_t)(((32768u - x) << 10));
    }
    for (k = 0; k < 6u; k++) {
        uint32_t on = (m->amask >> k) & 1u;
        dt2[k] = dt[k] + (on ? d : 0);
        ul[k] = on ? lg : 0;
    }
    return dt2;
}

static __attribute__((noinline)) int32_t fm6_fb_go(fm6_note_t *n, int32_t fb)
{
    int32_t tg = fb << 5, q = n->fbq, g[2], k;
    if (q == 255) {
        n->fbq = (uint8_t)tg;
        return fb;
    }
    for (k = 0; k < 2; k++) {
        int32_t i = q >> 5, a = i ? 128 << i : 0;
        g[k] = a + ((((128 << (i + 1)) - a) * (q & 31)) >> 5);
        if (!k)
            q += clamp(tg - q, -4, 4);
    }
    n->fbq = (uint8_t)q;
    return 9 + (g[0] << 15 | g[1]);
}
_Static_assert(FM6_N == CTL, "fm6_render: one FM6 block is one control block");
static void fm6_render(track_t *t, voice_t *v, int32_t *out, uint32_t len, const vmod_t *m)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = TRK_IX(t), i;
    const uint8_t *p;
    int32_t bus[3 * FM6_N], lf, fb, lvl, k, a, da, dt2[6], ul[6];
    (void)len;
    if (!n)
        return;
    if (!n->live)
        goto quiet;
    p = fm6_eff[tr].p;
    if (!v->gate && n->down)
        fm6_note_key(n, p, 0);
    lf = fm6_note_logfreq(m->pitch16 + (p[FP_TRNSP] - 24) * 16, m->fine);
    fb = clamp(fm6_eff[tr].fb + ((m->shape - (64 << 8)) >> 11), 0, 7);
    if (n->fbq != (uint32_t)fb << 5)
        fb = fm6_fb_go(n, fb);
    lvl = clamp(m->p[P_E2], -64, 63) * 24 + clamp(m->cutoff >> 8, -150, 150) * 16;
    if (n->mlq != FM6_MLQ0) {
        int32_t d = lvl - n->mlq;
        lvl = n->mlq + (d + (d > 0 ? 3 : 0)) / 4 - (d < 0 && d > -4);
    }
    n->mlq = (int16_t)lvl;
    fm6_note_ol(n, p);
    if (m->amask) {
        if (!fm6_note_compute(n, p, bus, fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg, fb,
                              atg_fm6(m, fm6_eff[tr].dt, dt2, ul), lvl << 16, ul))
            goto quiet;
    } else if (!fm6_note_compute(n, p, bus, fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg, fb, fm6_eff[tr].dt,
                                 lvl << 16, 0)) {
quiet:
        for (i = 0; i < FM6_N; i++)
            bus[i] = 0;
    }
    k = UNI_STACKED(t->p) ? VOICE_FS * 2 / 5 : VOICE_FS;
    a = mulq15(m->amp0, k);
    da = (mulq15(m->amp1, k) - a) >> FM6_LG_N;
    for (i = 0; i < FM6_N; i++) {
        int32_t x = bus[i] - n->dc;
        n->dc += x >> 10;
        a += da;
        out[i] += (int32_t)(((int64_t)x * a) >> 26);
    }
}

static const char *const N_FM6_ALG[] = {"PAT", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                        "14", "15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25",
                                        "26", "27", "28", "29", "30", "31", "32", 0};
static const char *const N_FM6_PATCH[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "OWN",
                                          "B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8", "B9", "B10", "B11", "B12",
                                          "B13", "B14", "B15", "B16", "B17", "B18", "B19", "B20", "B21", "B22", "B23",
                                          "B24", "B25", "B26", "B27", "B28", "B29", "B30", "B31", "B32", "F9", "F10", "F11", 0};
_Static_assert(NELEM(N_FM6_PATCH) == FM6_OWN + FM6_NBANK + FM6_NXF + 2u, "a SLOT name per value");

static const preset_t FM6_PRESETS[] = {
    {"TINE EP", {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 0}, 0, 0, FX(0, 45, 25, 35), PAT(6)},
    {"BELL", {0, 0, 0, 0, 0, 0, 0, 1}, {0, 0, 127, 0}, 0, 0, FX(0, 10, 30, 70), PAT(7)},
    {"FM BASS", {0, 0, 0, 0, 0, 0, 0, 2}, {0, 0, 127, 0}, 0, 1, FX(0, 0, 10, 10), PAT(2)},
    {"BRASS", {0, 0, 0, 0, 0, 0, 0, 3}, {0, 0, 127, 0}, 0, 0, FX(0, 25, 20, 40), PAT(4)},
    {"PAD", {0, 0, 0, 0, 0, 0, 30, 4}, {0, 0, 127, 0}, 0, 0, FX(0, 60, 30, 70), PAT(5)},
    {"MARIMBA", {0, 0, 0, 0, 0, 0, 0, 5}, {0, 0, 127, 0}, 0, 0, FX(0, 0, 25, 40), PAT(3)},
    {"ORGAN", {0, 0, 0, 0, 0, 0, 0, 6}, {0, 0, 127, 0}, 0, 0, FX(10, 40, 0, 30), PAT(6)},
    {"PLUCK", {0, 0, 0, 0, 0, 0, 0, 7}, {0, 0, 127, 0}, 0, 0, FX(0, 20, 35, 30), PAT(13)},
};

static const uint8_t FM6_UIORD[8] = {7, 0, 1, 2, 3, 4, 5, 6};
static const engine_t ENG_FM6 = {
    .name = "FM6",
    .page_title = {"PATCH", "MACRO"},
    .edit = {
        {"ALG", F_INT, 0, 32, 0, N_FM6_ALG, 0},
        {"FB", F_INT, -7, 7, 0, 0, 0},
        {"MLVL", F_FM6ML, -64, 63, 0, 0, 0},
        {"MRAT", F_INT, -16, 16, 0, 0, 0},
        {"MEG", F_BIPCT, -64, 63, 0, 0, 0},
        {"VMOD", F_INT, -7, 7, 0, 0, 0},
        {"DTUN", F_FM6DT, 0, 127, 0, 0, 0},
        {"SLOT", F_INT, 0, FM6_OWN + FM6_NBANK + FM6_NXF, 0, N_FM6_PATCH, 0},
    },
    .presets = FM6_PRESETS,
    .npresets = NELEM(FM6_PRESETS),
    .note_on = fm6_note_on,
    .render = fm6_render,
    .knob = {P_E2, P_E3, P_E4, P_E7},
    .poly = FM6_POLY,
    .block = fm6_block,
    .ownenv = 1,
    .uiord = FM6_UIORD,
    .done = fm6_done,
    .mem = sizeof(fm6_note_t) * FM6_POLY,
    .atgt = ATG_FM6,
    .ufilt = 1,
};

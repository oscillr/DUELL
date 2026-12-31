/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL) */
#define ENGI_OLD(e) ((e) == ENGI_ANALOG || (e) == ENGI_TRIO)
enum { AO_SAW, AO_SQR, AO_TRI, AO_SIN, AO_PWM, AO_SYNC, AO_SUB, AO_FOLD };
static const struct { int8_t lo, bits, def; } OE_E[2][8] = {
    {{0, 3, 0}, {0, 7, 10}, {0, 7, 64}, {0, 7, 0}, {-64, 7, 0}, {0, 7, 64}, {0, 7, 0}, {0, 0, 0}},
    {{0, 4, 0}, {-36, 7, 0}, {-36, 7, -12}, {0, 6, 6}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 7, 64}},
};
#define CV_TRIO_AT 20u
#define CV_TRIO_N 12u
static uint8_t cv_preset(uint32_t eng, uint32_t k) { return (uint8_t)(eng == ENGI_TRIO ? CV_TRIO_AT + k % CV_TRIO_N : k); }
#define OE_OF(eng) OE_E[(eng) == ENGI_TRIO]
static const uint8_t TRIO_SET[16][7] = {
    {AW_SAW, AW_SAW, AW_SAW, 0, 43, 43, 43}, {AW_PLS, AW_PLS, AW_PLS, 0, 43, 43, 43}, {AW_PLS, AW_PLS, AW_TRI, 0, 43, 43, 54}, {AW_SAW, AW_SAW, AW_TRI, 0, 43, 43, 54},
    {AW_TRI, AW_TRI, AW_TRI, 0, 50, 50, 50}, {AW_ST, AW_ST, AW_TRI, 0, 54, 54, 43}, {AW_PS, AW_PS, AW_TRI, 0, 54, 54, 43}, {AW_PLS, AW_PLS, AW_NOI, 0, 58, 0, 43},
    {AW_NOI, AW_SAW, AW_SAW, 0, 93, 0, 0}, {AW_SAW, AW_SAW, AW_SAW, AN_SYNC, 39, 78, 0}, {AW_PLS, AW_PLS, AW_SAW, AN_SYNC, 39, 78, 0}, {AW_SAW, AW_SAW, AW_TRI, AN_SYNC, 31, 58, 43},
    {AW_TRI, AW_TRI, AW_TRI, AN_RING, 93, 0, 0}, {AW_TRI, AW_TRI, AW_TRI, AN_RING, 66, 0, 47}, {AW_TRI, AW_SAW, AW_TRI, AN_SYNC | AN_RING, 66, 58, 0}, {AW_TRI, AW_PLS, AW_TRI, AN_SYNC | AN_RING, 66, 58, 0},
};

static int32_t cv_noise(const int16_t *o, int32_t v)
{
    int32_t l, d, best = 0, bd = 1 << 30, f = 100, m = o[2] < 64 ? o[2] : 127 - o[2];
    if (o[6])
        f = o[0] == AO_SQR || o[0] == AO_PWM ? 40 + m * 28 / 63 + (m * 105 / 63 - 37) * o[6] / 127 : 78 + m * 10 / 63 + (20 + m * 45 / 63) * o[6] / 127;
    v = v * (f < 4 ? 4 : f) / 50;
    for (l = 0; l < 128; l++) {
        uint32_t x = (uint32_t)(l + (l >> 6)), i = x >> 3;
        d = SUB_CURVE[i] + (((SUB_CURVE[i + 1u] - SUB_CURVE[i]) * (int32_t)(x & 7u)) >> 3) - v * 100;
        d = d < 0 ? -d : d;
        if (d < bd)
            bd = d, best = l;
    }
    return best;
}
static int32_t cv_div(int32_t a, int32_t n, int32_t d) { a *= n; return (a < 0 ? a - d / 2 : a + d / 2) / d; }
static int32_t cv_half(int32_t wave) { return wave == AO_SQR || wave == AO_PWM ? 2 : wave == AO_SUB ? 3 : 4; }

static void cv_route(uint32_t eng, const int16_t *o, int16_t *d, int16_t *a)
{
    int32_t k = *d - MD_E1, x = *a, v;
    if (k < 0 || k > 7)
        return;
    if (eng == ENGI_TRIO) {
        *d = (int16_t)(k == 1 || k == 2 || k == 3 || k == 7 ? *d : MD_OFF);
        x = k == 3 ? cv_div(x, 50, 127) : x;
    } else {
        switch (k) {
        case 1:
            *d = o[0] == AO_SYNC ? MD_SHP : MD_E1 + 3;
            x = o[0] == AO_SYNC ? x * 2 : x;
            break;
        case 2:
            *d = MD_OSCMIX;
            x = cv_div(x, cv_half(o[0]), 4);
            break;
        case 3:
            v = clamp(o[3] + cv_div(x, 127, 64), 0, 127);
            *d = MD_NLEVEL;
            x = x ? cv_div(cv_noise(o, v) - cv_noise(o, o[3]), 64, 127) : 0;
            break;
        case 4:
            *d = MD_E1 + 7;
            x = cv_div(x, 1, 2);
            break;
        case 5:
            break;
        case 6:
            *d = MD_ODRIVE;
            break;
        default:
            *d = MD_OFF;
        }
    }
    *a = (int16_t)clamp(x, -64, 63);
}

static uint32_t cv_vals(uint32_t eng, int16_t *v)
{
    int16_t o[8], *e = v + P_E0, *x = v + XW_BASE;
    uint32_t i, k;
    int32_t w, m;
    if (!ENGI_OLD(eng))
        return eng;
    for (i = 0; i < 8u; i++)
        o[i] = e[i];
    w = o[0];
    if (eng == ENGI_TRIO) {
        const uint8_t *s = TRIO_SET[w & 15];
        x[X_OW1] = s[0], x[X_OW2] = s[1], x[X_OW3] = s[2];
        x[X_OSYNC] = s[3];
        e[0] = s[4], e[4] = s[5], e[6] = s[6];
        e[5] = ENG_ANALOG.edit[5].def;
        x[X_ODRV] = 0;
    } else {
        static const uint8_t W2[8][2] = {{AW_SAW, AW_SAW}, {AW_SQR, AW_SQR}, {AW_TRI, AW_TRI}, {AW_SIN, AW_SIN}, {AW_PLS, AW_PLS}, {AW_SAW, AW_SAW}, {AW_SAW, AW_SQR}, {AW_FOLD, AW_FOLD}};
        m = clamp(o[2], 0, 127);
        x[X_OW1] = W2[w & 7][0], x[X_OW2] = W2[w & 7][1], x[X_OW3] = AW_SAW;
        x[X_OSYNC] = w == AO_SYNC ? AN_SYNC : 0;
        e[0] = (int16_t)(w == AO_SQR || w == AO_PWM ? (128 - m) >> 1 : 127 - m);
        e[4] = (int16_t)(w == AO_SQR || w == AO_PWM || w == AO_SUB ? (m + 1) >> 1 : m);
        e[6] = 0;
        e[1] = (int16_t)(w == AO_SYNC ? o[1] * 3 >> 4 : w == AO_SUB ? -12 : 0);
        e[2] = ENG_ANALOG.edit[2].def;
        e[3] = (int16_t)(w == AO_SYNC ? ((o[1] * 3 & 15) * 100 + 8) >> 4 : o[1]);
        e[7] = (int16_t)(64 + (o[4] >> 1));
        x[X_ODRV] = o[6];
        x[X_NLVL] = (int16_t)cv_noise(o, o[3]);
        x[X_NCOL] = 0;
    }
    for (k = 0; k < 8u; k++) {
        int16_t *r = v + MSLOT_ID(k);
        cv_route(eng, o, r + 1, r + 2);
        if (r[1] == MD_SHP && o[0] == AO_PWM && eng == ENGI_ANALOG)
            r[2] = (int16_t)cv_div(r[2], 1, 4);
        if (r[1] == MD_SHP && eng == ENGI_TRIO && (o[0] == 9 || o[0] == 11 || o[0] == 14))
            r[1] = MD_OFF;
        if (r[1] == MD_OFF)
            r[0] = r[2] = 0;
    }
    for (k = 0; k < 4u; k++) {
        static const uint8_t SH[4] = {P_ED_SHP, P_LD_SHP, P_E2SHP, P_L2SHP};
        int16_t *q = v + SH[k];
        if (eng == ENGI_ANALOG && o[0] == AO_PWM)
            *q = (int16_t)cv_div(*q, 1, 4);
        if (eng == ENGI_TRIO && (o[0] == 9 || o[0] == 11 || o[0] == 14))
            *q = 0;
    }
    return ENGI_ANALOG;
}

#define CV_BM 20u
static uint32_t cv_bits(uint32_t eng, uint32_t w) { return ENGI_OLD(eng) && w - P_E0 < 8u ? (uint32_t)OE_OF(eng)[w - P_E0].bits : wv_bits(eng, w); }
static uint32_t cv_get(const uint8_t *b, uint32_t avail, uint32_t eng, int16_t *v, uint8_t *has, uint32_t *n)
{
    uint32_t w, nb = 0, at = CV_BM * 8u, c;
    *n = 0;
    if (avail < CV_BM)
        return 0;
    for (w = 0; w <= WV_LTE; w++)
        if (b[w >> 3] >> (w & 7u) & 1u) {
            if (w != WV_LTE && !mbv_wid(w))
                return 0;
            nb += cv_bits(eng, w);
            (*n)++;
        }
    if (CV_BM + (nb + 7u) / 8u > avail)
        return 0;
    for (w = 0; w < WV_LTE; w++)
        if (b[w >> 3] >> (w & 7u) & 1u) {
            c = bs_get(b, &at, cv_bits(eng, w));
            v[w] = (int16_t)(ENGI_OLD(eng) && w - P_E0 < 8u ? OE_OF(eng)[w - P_E0].lo + (int32_t)c : wv_val(eng, w, c));
            if (w == P_VOICE && voice_old((int32_t)c))
                v[XW_BASE + X_UNI] = UNI_5X;
            if (has)
                has[w >> 3] |= (uint8_t)(1u << (w & 7u));
        }
    if (b[WV_LTE >> 3] >> (WV_LTE & 7u) & 1u) {
        c = bs_get(b, &at, 2u);
        for (w = 0; w < 2u; w++) {
            int16_t *q = &v[w ? P_L2TRIG : P_LTRIG];
            *q = (int16_t)(c >> w & 1u ? LT_EACH : *q == LT_EACH ? 0 : *q);
        }
    }
    return CV_BM + (nb + 7u) / 8u;
}
static void cv_marks(uint32_t eng, uint8_t *pn)
{
    static const uint8_t T[2][8][8] = {
        {{XWID(X_OW1), XWID(X_OW2), XWID(X_OSYNC), P_E1}, {P_E3, P_E1}, {P_E0, P_E4}, {XWID(X_NLVL)}, {P_E7}, {P_E5}, {XWID(X_ODRV)}, {0}},
        {{XWID(X_OW1), XWID(X_OW2), XWID(X_OW3), XWID(X_OSYNC), P_E0, P_E4, P_E6}, {P_E1}, {P_E2}, {P_E3}, {0}, {0}, {0}, {P_E7}},
    };
    uint32_t k, i, o = 0;
    if (!ENGI_OLD(eng))
        return;
    for (k = 0; k < 8u; k++) {
        o |= pin_get(pn, P_E0 + k) << k;
        pn[(P_E0 + k) >> 3] &= (uint8_t)~(1u << ((P_E0 + k) & 7u));
    }
    for (k = 0; k < 8u; k++)
        for (i = 0; (o >> k & 1u) && i < 8u && T[eng == ENGI_TRIO][k][i]; i++)
            pn[T[eng == ENGI_TRIO][k][i] >> 3] |= (uint8_t)(1u << (T[eng == ENGI_TRIO][k][i] & 7u));
}
static void cv_shut(const int16_t *oa, const int16_t *na, int16_t *v, uint8_t *pn)
{
    uint32_t k, i, q, gone = 0;
    for (k = 0; k < 8u; k++)
        gone |= (uint32_t)(oa[MSLOT_ID(k)] && !na[MSLOT_ID(k)]) << k;
    for (k = 8u; k--;)
        for (i = k; (gone >> k & 1u) && i < 8u; i++)
            for (q = 0; q < 3u; q++) {
                uint32_t to = MSLOT_ID(i) + q, from = MSLOT_ID(i + 1u) + q, b = i < 7u;
                v[to] = b ? v[from] : 0;
                if (pn)
                    pn[to >> 3] = (uint8_t)((pn[to >> 3] & ~(1u << (to & 7u))) | (b && pin_get(pn, from) ? 1u << (to & 7u) : 0u));
            }
}
static uint32_t cv_block(const uint8_t *b, uint32_t avail, uint32_t eng, const int16_t *oa, const int16_t *na, uint8_t *out, uint32_t *on)
{
    int16_t v[EXT_P_LEN];
    uint8_t pn[PIN_BYTES], fm[NFM];
    uint32_t w, n, len, at;
    if (avail < 2u + CV_BM || (b[0] & ~(MBV_PINS | MBV_FMB)) || b[1] > 101u || ((b[0] & MBV_FMB) && eng != ENGI_FM6))
        return 0;
    for (w = 0; w < EXT_P_LEN; w++) {
        v[w] = oa[w];
        if (w < CV_BM * 8u && (b[2u + (w >> 3)] >> (w & 7u) & 1u) && w != WV_LTE && (!mbv_wid(w) || mbv_never(w)))
            return 0;
    }
    if (!(len = cv_get(b + 2, avail - 2u, eng, v, 0, &n)))
        return 0;
    len += 2u;
    memset(pn, 0, sizeof pn);
    if (b[0] & MBV_PINS) {
        if (len + CV_BM > avail)
            return 0;
        memcpy(pn, b + len, CV_BM);
        for (w = 0; w < CV_BM * 8u; w++)
            if (pin_get(pn, w) && !mbv_wid(w))
                return 0;
        len += CV_BM;
    }
    if (b[0] & MBV_FMB) {
        if (len + MBV_FMN > avail)
            return 0;
        for (at = len * 8u, w = 0; w < NFM; w++)
            if ((fm[w] = (uint8_t)bs_get(b, &at, 7u)) > 99u)
                return 0;
        len += MBV_FMN;
    }
    if (out) {
        cv_marks(eng, pn);
        int16_t a[EXT_P_LEN];
        memcpy(a, na, sizeof a);
        w = cv_vals(eng, v);
        cv_shut(oa, na, v, pn);
        cv_shut(oa, na, a, 0);
        *on = morph_bv_pack(out, w, b[1], v, a, pn, b[0] & MBV_FMB ? fm : 0);
    }
    return len;
}

typedef struct { uint8_t eng; int16_t e[8]; } cv_part_t;
static int cv_dense(uint8_t *eng, int16_t *p, int16_t *x, uint8_t *bv, uint8_t *bvn, cv_part_t *l)
{
    int16_t o[EXT_P_LEN], v[EXT_P_LEN];
    uint8_t nb[MBV_MAX];
    uint32_t i, n = 0, e = *eng;
    memset(o, 0, sizeof o);
    memcpy(o, p, P_COUNT * sizeof *p);
    memcpy(o + XW_BASE, x, NX * sizeof *x);
    memcpy(v, o, sizeof v);
    l->eng = (uint8_t)e;
    memcpy(l->e, p + P_E0, sizeof l->e);
    if (ENGI_OLD(e))
        for (i = 0; i < 8u; i++)
            v[P_E0 + i] = l->e[i] = o[P_E0 + i] = (int16_t)clamp(o[P_E0 + i], OE_OF(e)[i].lo, OE_OF(e)[i].lo + (1 << OE_OF(e)[i].bits) - 1);
    *eng = (uint8_t)cv_vals(e, v);
    if (*bvn) {
        if (cv_block(bv, *bvn, e, o, v, nb, &n) != *bvn)
            return 0;
        memcpy(bv, nb, n);
        *bvn = (uint8_t)n;
    }
    cv_shut(o, v, v, 0);
    (void)mod_legacy_move_p(v);
    mod_vel_row_p(v);
    memcpy(p, v, P_COUNT * sizeof *p);
    memcpy(x, v + XW_BASE, NX * sizeof *x);
    return 1;
}
static void cv_locks(motion_store_t *m, const cv_part_t *l)
{
    uint32_t i, n = 0;
    for (i = 0; i < m->count && i < MOTION_MAX; i++) {
        motion_event_t e = m->event[i];
        const cv_part_t *q = &l[MOTION_TRK(&e) % NSHOWN];
        uint32_t id = MOTION_TID(&e), k = id - P_E0;
        int32_t v = e.value, w = q->e[0];
        if (k < 8u && ENGI_OLD(q->eng)) {
            if (q->eng == ENGI_TRIO) {
                id = k == 1u || k == 2u || k == 3u || k == 7u ? id : 0u;
            } else if (k == 1u && w == AO_SYNC) {
                id = MOTION_VBASE + MD_SHP, v = cv_div(v - q->e[1], 128, 127);
            } else if (k == 1u) {
                id = P_E3;
            } else if (k == 2u) {
                id = MOTION_VBASE + MD_OSCMIX, v = cv_div((v - q->e[2]) * cv_half(w), 16, 127);
            } else if (k == 3u) {
                id = XW_BASE + X_NLVL, v = cv_noise(q->e, clamp(v, 0, 127));
            } else if (k == 4u) {
                id = P_E7, v = 64 + (v >> 1);
            } else if (k == 6u) {
                id = XW_BASE + X_ODRV;
            } else if (k != 5u) {
                id = 0;
            }
            if (!id)
                continue;
            if (id >= MOTION_VBASE)
                v = clamp(v, -64, 63);
            e.place = MOTION_PLACE(MOTION_TRK(&e), MOTION_STEP(&e), id);
            e.param = MOTION_PARAM(id, e.param & MOTION_LOCK);
            e.value = (int8_t)v;
        }
        m->event[n++] = e;
    }
    for (i = n; i < m->count && i < MOTION_MAX; i++)
        memset(&m->event[i], 0, sizeof m->event[i]);
    m->count = (uint8_t)n;
}

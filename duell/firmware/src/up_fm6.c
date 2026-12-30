/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */

static int upf_fm6(uint32_t k) { return up_used(k) && up_engine_raw(k) == ENGI_FM6; }

static int upf_get(uint32_t k, uint8_t *pk)
{
    const uint8_t *p = pt_raw(k);
    uint32_t sh, mb, pr, pat, fm;
    if (!p || PT_ENG(p) != ENGI_FM6 || !(p[4] & PTF_FM6))
        return 1;
    pt_layout(p, &sh, &mb, &pr, &pat, &fm);
    upf_pt_get(p + fm, pk);
    return 0;
}

static int upf_put(uint32_t k, const uint8_t *pk)
{
    uint8_t v[FP_SIZE + 1u], c[FM6_PACKED];
    up_rec_t r;
    int rc;
    if (!upf_fm6(k))
        return 1;
    r = *up_rec(k);
    fm6_unpack(pk, v);
    fm6_pack(v, c);
    up_pk_in = c;
    up_ak_in = pt_ak_raw(k);
    rc = up_put(k, &r);
    up_pk_in = 0;
    up_ak_in = 0;
    return rc;
}

static void upf_track_load(track_t *t, uint32_t k)
{
    uint8_t pk[FM6_PACKED], v[FP_SIZE + 1u];
    uint32_t tr = TRK_IX(t);
    if (tr >= NTRK || t->eng_req != ENGI_FM6)
        return;
    if (upf_get(k, pk)) {
        int32_t s = t->p[P_E7];
        memcpy(pk, s >= 0 && s < (int32_t)FM6_NDEFAULT ? FM6_DEFAULT[s] : FM6_INIT, FM6_PACKED);
    }
    fm6_unpack(pk, v);
    fm6_set_patch(tr, v);
    fm6_adopt(tr);
}

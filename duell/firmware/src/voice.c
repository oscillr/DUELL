/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static uint32_t vage;
static int32_t lfo_wave_of(int32_t wave, uint32_t rnd, uint32_t ph)
{
    switch (wave) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

static uint32_t lfo_rand(track_t *t)
{
    return part_rand(t, &t->lfo_rnd);
}

static uint32_t div_samples(uint32_t div);
static __attribute__((noinline)) uint32_t lfo_sync_inc(uint32_t sync)
{
    static uint32_t kc[4], ki[4];
    uint32_t cyc, q, r, k = sync & 3u;
    cyc = div_samples(LSYNC_DIV[sync % NELEM(LSYNC_DIV)]);
    cyc = cyc ? cyc : 1u;
    if (kc[k] != cyc) {
        q = 0xFFFFFFFFu / cyc;
        r = 0xFFFFFFFFu % cyc;
        ki[k] = q * CTL + (r * CTL + CTL) / cyc;
        kc[k] = cyc;
    }
    return ki[k];
}

static uint32_t lfo2_rand(uint32_t s)
{
    s = s ? s : 0x7F4A7C15u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

static void lfo_tick(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int which)
{
    const int16_t *p = t->p;
    const int lfo1 = which & 1;
    uint32_t old = l->ph;
    l->ph += p[s] ? lfo_sync_inc((uint32_t)p[s]) : LFO_INC[p[r] & 127];
    if (l->ph < old) {
        l->prev = (int16_t)(l->rnd ? (int32_t)(l->rnd >> 16) - 32768 : 0);
        l->rnd = which & 2 ? lfn_rand() : lfo1 ? lfo_rand(t) : lfo2_rand(l->rnd);
    }
    l->val = lfo_wave_of(p[r + 1u], l->rnd, l->ph);
    if (MXF(t).on && MXF(t).w[lfo1 ? MX_LWAVE : MX_L2WAVE]) {
        uint32_t x = lfo1 ? MX_LWAVE : MX_L2WAVE;
        l->val += ((lfo_wave_of(MXF(t).b[x], l->rnd, l->ph) - l->val) * (int32_t)MXF(t).w[x]) >> 15;
    }
    if (p[s + 2u])
        l->val = (l->val + 32768) >> 1;
    {
        int32_t lv = XV(t, lfo1 ? X_LFO1LVL : X_LFO2LVL);
        if (lv < 127)
            l->val = mulq15(l->val, lv < 0 ? 0 : lv * 258);
    }
    if (BYP(t, lfo1 ? BY_LFO1 : BY_LFO2))
        l->val = 0;
    if (l->fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[p[r + 3u] & 127] >> 9);
        l->fade = p[r + 3u] ? clamp(l->fade + (step ? step : 1), 0, 32767) : 32767;
    }
}
static void track_lfo_tick(track_t *t) { lfo_tick(t, &t->lfo1, P_LRATE, P_LSYNC, 1); }

#define VC_IDLE 150u
#define VC_BUDGET 850u
#define VC_F12 18u
#define VC_F24 36u
#define VC_MORPH 5u
#define VC_FADE 20u
#define VC_MIN 4u
static uint8_t vcap[NTRK];
static uint8_t bnotes[NTRK];
static uint8_t bnotes1[NTRK];
static volatile uint8_t bd_one_now;
typedef struct {
    uint32_t pool;
    uint32_t c[2];
    uint8_t need[2];
    uint8_t comb[2];
    uint8_t two;
} bd_pool_t;
static bd_pool_t bd_pool_buf[2];
static volatile uint8_t bd_pool_i, bd_pool_ok;
#ifndef VS_SHARE
#define VS_SHARE 0
#endif
static volatile uint8_t bd_share_now;
static volatile uint16_t sh_busy;
static uint16_t sh_pend_kill, sh_pend_off;
#define VS_FROZEN(t, i) (VS_SHARE && (t) == &trk[0] && ((sh_busy >> (i)) & 1u))
#define VS_FROZEN_V(v) (VS_SHARE && (v) >= trk[0].v && (v) < trk[0].v + NVOICE && ((sh_busy >> ((v) - trk[0].v)) & 1u))
#if DUELL_TWOCORE
#if TC_MEAS
static struct { uint32_t n, max[3], sum[3]; } vsm TC_BSS;
#define VSM_ADD(k, d) do { uint32_t d_ = (d); if (d_ > vsm.max[k]) vsm.max[k] = d_; vsm.sum[k] += d_; } while (0)
#endif
#endif
static const struct { const engine_t *e; uint8_t c; } VCOST[] = {
    {&ENG_ANALOG, 51}, {&ENG_FM6, 61}, {&ENG_PHASE, 40}, {&ENG_LOFI, 24}, {&ENG_FORMANT, 60}, {&ENG_WHEEL, 59},
    {&ENG_PHYS, 144}, {&ENG_NOISE, 47}, {&ENG_WAVE, 52},
};
static uint32_t stk_ceil(const track_t *t);
static uint32_t trk_nvoice_eng(const track_t *t)
{
    uint32_t p = TRK_IX(t), c = ENGINES[t->engine]->poly;
    uint32_t comb = t->p[P_TWTYPE] == (int16_t)TT_COMB && t->engine != ENGI_WAVE && t->engine != ENGI_PHYS;
    c = c && c < NVOICE ? c : NVOICE;
    if (c > NVOICE / 2u && stk_ceil(t) < c)
        c = stk_ceil(t);
    comb |= bd_pool_ok && p < 2u && bd_pool_buf[bd_pool_i].comb[p];
    if (t->engine == ENGI_FM6 && p < NLIVE && (comb || fm6_comb[p]) && c > FM6_POLY_COMB)
        return FM6_POLY_COMB;
    return comb && c > NVOICE_COMB ? NVOICE_COMB : c;
}
static const bd_pool_t *vp_now(void)
{
    const bd_pool_t *d = &bd_pool_buf[bd_pool_i];
    return bd_pool_ok && !bd_one_now && d->two ? d : 0;
}
static uint32_t vp_sounding(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].stage != 4u;
    return n;
}
static uint32_t vp_held(const bd_pool_t *d, uint32_t p)
{
    uint32_t n = vp_sounding(&trk[p]);
    return (n > d->need[p] ? n : d->need[p]) * d->c[p];
}
static uint32_t trk_unison(const track_t *t)
{
    uint32_t p = TRK_IX(t), c = trk_nvoice_eng(t), b;
    const bd_pool_t *d = vp_now();
    b = 8u - (uint32_t)XV(t, X_UNI);
    c = b < c ? b : c;
    b = d && p < 2u ? d->need[p] : bd_one_now ? bnotes1[p] : bnotes[p];
    return b && b < c ? b : c;
}
static uint32_t trk_nvoice_m(const track_t *t);
static uint32_t trk_nvoice(const track_t *t) { return trk_nvoice_m(t); }
static uint32_t trk_nvoice_m(const track_t *t)
{
    uint32_t p = TRK_IX(t), c = trk_nvoice_eng(t), b;
    const bd_pool_t *d = vp_now();
    if (UNI_STACKED(t->p))
        return trk_unison(t);
    if (d && p < 2u) {
        uint32_t held, k;
        if (d->need[p])
            return d->need[p] < c ? d->need[p] : c;
        held = vp_held(d, p ^ 1u);
        k = d->c[p] ? (d->pool > held ? d->pool - held : 0u) / d->c[p] : c;
        return k < c ? k : c;
    }
    b = bd_one_now ? bnotes1[p] : bnotes[p];
    return b && b < c ? b : c;
}
static uint32_t trk_nkeys_both(void)
{
    const bd_pool_t *d = vp_now();
    uint32_t p, cs = 0, fx = 0, m = NVOICE, k;
    if (!d) {
        uint32_t a = trk[0].p[P_MUTE] ? NVOICE : trk_nvoice(&trk[0]), b = trk[1].p[P_MUTE] ? NVOICE : trk_nvoice(&trk[1]);
        return a < b ? a : b;
    }
    for (p = 0; p < 2u; p++) {
        uint32_t ce;
        if (!d->c[p] || trk[p].p[P_MUTE])
            continue;
        if (d->need[p]) {
            fx += (uint32_t)d->need[p] * d->c[p];
            continue;
        }
        cs += d->c[p];
        ce = trk_nvoice_eng(&trk[p]);
        m = ce < m ? ce : m;
    }
    if (!cs)
        return trk_nvoice(&trk[song.sel & 1u]);
    k = d->pool > fx ? (d->pool - fx) / cs : 0u;
    k = k < m ? k : m;
    return k ? k : 1u;
}
#define VC_POOL 8u
static uint32_t vc_eng_cap(const engine_t *e) { return e->poly && e->poly < VC_POOL ? e->poly : VC_POOL; }
static uint32_t vcap_shown(uint32_t p)
{
    uint32_t c = vc_eng_cap(ENGINES[eng_idx(trk[p].eng_req)]);
    return vcap[p] && vcap[p] < c ? vcap[p] : c;
}
static uint32_t vc_filter(const engine_t *e, const int8_t *p)
{
    if (!e->ufilt || (p[P_FREEA] >= UF_STEPS && p[P_FREEC] <= 0 && !p[P_KTRK]))
        return 0;
    return p[P_FREED] == 2 ? VC_F24 : VC_F12;
}
static uint32_t vc_voice(const track_t *t)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t i, c = 60u, f, pi = TRK_IX(t);
    int8_t v[P_COUNT];
    if (t->p[P_MUTE])
        return 0;
    for (i = 0; i < NELEM(VCOST); i++)
        if (VCOST[i].e == e)
            c = VCOST[i].c;
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int8_t)t->p[i];
    f = vc_filter(e, v);
    if (pi < NSHOWN && (mph[pi].nid || mph[pi].fnid) && !morph_stale(t, &mph[pi])) {
        const morph_part_t *mp = &mph[pi];
        uint32_t fa = vc_filter(e, morph_cur(mp, 0)), fb = vc_filter(e, morph_cur(mp, 1));
        f = fa > f ? fa : f;
        f = fb > f ? fb : f;
        if (fa && fb && morph_cur(mp, 0)[P_FREED] != morph_cur(mp, 1)[P_FREED])
            f = VC_F24;
        for (i = 0; i < mp->nid; i++)
            if ((mp->ent[i].kind & 0x7Fu) == MK_FADE && mp->ent[i].id >= P_E0 && mp->ent[i].id < P_E0 + 8u &&
                morph_cur(mp, 0)[mp->ent[i].id] != morph_cur(mp, 1)[mp->ent[i].id]) {
                c += VC_FADE;
                break;
            }
        c += VC_MORPH;
    }
    return c + f;
}
static uint32_t vc_worst(const uint32_t *k, const uint32_t *c)
{
    uint32_t h = k[1] > k[0], nh = c[h] < VC_POOL ? c[h] : VC_POOL, nl = c[!h] < VC_POOL - nh ? c[!h] : VC_POOL - nh;
    return VC_IDLE + nh * k[h] + nl * k[!h];
}
static uint32_t vc_caps(const uint32_t *k, const uint32_t *e, uint32_t *cap, uint32_t layer)
{
    uint32_t w, h;
    cap[0] = e[0];
    cap[1] = e[1];
    if (layer)
        return VC_IDLE + (e[0] < VC_POOL / 2u ? e[0] : VC_POOL / 2u) * k[0] + (e[1] < VC_POOL / 2u ? e[1] : VC_POOL / 2u) * k[1];
    h = k[1] > k[0];
    while ((w = vc_worst(k, cap)) > VC_BUDGET && k[h] > k[!h] && cap[h] > VC_MIN)
        cap[h]--;
    if (w > VC_BUDGET) {
        for (h = 0; h < 2u; h++) {
            uint32_t c = k[h] ? (VC_BUDGET - VC_IDLE) / k[h] : VC_POOL;
            c = c < VC_MIN ? VC_MIN : c;
            cap[h] = c < e[h] ? c : e[h];
        }
        w = vc_worst(k, cap);
    }
    return w;
}
static uint32_t vcap_worst;
static void vcap_poll(void)
{
    uint32_t k[2], e[2], cap[2], p;
    for (p = 0; p < 2u; p++) {
        k[p] = vc_voice(&trk[p]);
        e[p] = vc_eng_cap(ENGINES[eng_idx(trk[p].eng_req)]);
    }
    vcap_worst = vc_caps(k, e, cap, duell_mode_req == DM_LAYER);
    for (p = 0; p < 2u; p++)
        vcap[p] = (uint8_t)cap[p];
}

static uint32_t trk_vmode(const track_t *t)
{
    return (uint32_t)t->p[P_VOICE];
}

static uint32_t voices_busy(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    return n;
}

static uint32_t lowest_held(const track_t *t)
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

static uint32_t voice_kills;
static void voice_kill(voice_t *v)
{
    if (VS_FROZEN_V(v)) {
        sh_pend_kill |= (uint16_t)(1u << (v - trk[0].v));
        return;
    }
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
}

static voice_t *voice_oldest(track_t *t, uint32_t from)
{
    voice_t *best = 0;
    uint32_t i;
    for (i = from; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        if (v->active && v->stage != 4u && !VS_FROZEN(t, i) && (!best || (!v->gate && best->gate) || (!v->gate == !best->gate && v->age < best->age)))
            best = v;
    }
    return best;
}
static uint32_t voice_trim_now(track_t *t)
{
    uint32_t i, ns, np, n, k = 0, mode = trk_vmode(t);
    if (!bnotes[TRK_IX(t)])
        return 0;
    ns = UNI_STACKED(t->p) ? trk_unison(t) : trk_nvoice_eng(t);
    for (i = ns; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u && !VS_FROZEN(t, i)) {
            voice_kill(&t->v[i]);
            k++;
        }
    if (mode != V_POLY)
        return k;
    np = trk_nvoice(t);
    for (n = vp_sounding(t); n > np; n--, k++) {
        voice_t *v = voice_oldest(t, 0);
        if (!v)
            break;
        voice_kill(v);
    }
    return k;
}
static void voice_trim(track_t *t) { (void)voice_trim_now(t); }

static void voice_pool_room(track_t *t, uint32_t want)
{
    const bd_pool_t *d = vp_now();
    uint32_t p = TRK_IX(t), k;
    if (!d || p >= 2u || !want)
        return;
    for (k = 0; k < NVOICE; k++) {
        uint32_t ho = vp_held(d, p ^ 1u);
        voice_t *v;
        if (want * d->c[p] + ho <= d->pool)
            return;
        if (!d->need[p] && ho <= (want - 1u) * d->c[p])
            return;
        if (vp_sounding(&trk[p ^ 1u]) <= d->need[p ^ 1u] || !(v = voice_oldest(&trk[p ^ 1u], d->need[p ^ 1u])))
            return;
        voice_kill(v);
    }
}

static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, ns = trk_nvoice_eng(t), np, n, best = ns, low = ns, same = ns;
    int32_t bd = 0x7FFFFFFF;
    voice_trim(t);
    for (i = 0; i < ns; i++)
        if (t->v[i].active && t->v[i].note == note && !VS_FROZEN(t, i)) {
            if (t->v[i].stage != 4u)
                return &t->v[i];
            same = i;
        }
    n = vp_sounding(t);
    voice_pool_room(t, n + 1u);
    np = trk_nvoice(t);
    np = np ? np : 1u;
    if (n < np) {
        if (same < ns)
            return &t->v[same];
        if (t->p[P_GLIDE]) {
            for (i = 0; i < ns; i++) {
                int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
                if (t->v[i].active)
                    continue;
                d = d < 0 ? -d : d;
                if (!t->v[i].pitch_cur)
                    d = 0x7FFFFFF0;
                if (d < bd) {
                    bd = d;
                    best = i;
                }
            }
        } else {
            for (i = 0; i < ns && best == ns; i++) {
                uint32_t k = (t->rr + i) % ns;
                if (!t->v[k].active)
                    best = k;
            }
            t->rr = (uint8_t)((best == ns ? t->rr : best) + 1u) % ns;
        }
        if (best == ns)
            for (i = 0; i < ns; i++)
                if (t->v[i].active && t->v[i].stage == 4u && !VS_FROZEN(t, i) && (best == ns || t->v[i].age < t->v[best].age))
                    best = i;
        if (best < ns)
            return &t->v[best];
    }
    for (i = 0; i < ns; i++)
        if (t->v[i].active && t->v[i].gate && (low == ns || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < ns; i++)
        if (t->v[i].active && !t->v[i].gate && t->v[i].stage != 4u && !VS_FROZEN(t, i) && (best == ns || t->v[i].age < t->v[best].age))
            best = i;
    if (best == ns)
        for (i = 0; i < ns; i++)
            if (i != low && t->v[i].active && t->v[i].gate && !VS_FROZEN(t, i) && (best == ns || t->v[i].age < t->v[best].age))
                best = i;
    if (best == ns)
        best = low < ns ? low : same < ns ? same : 0u;
    if (!t->p[P_GLIDE] && t->v[best].active && t->v[best].stage != 4u && t->v[best].note != note && !VS_FROZEN(t, best))
        for (i = 0; i < ns; i++)
            if (!t->v[i].active && !VS_FROZEN(t, i)) {
                voice_kill(&t->v[best]);
                return &t->v[i];
            }
    return &t->v[best];
}

static void glide_set(track_t *t, voice_t *v, int glide)
{
    v->gfrac = 0;
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = (d < 0 ? -d : d) << 16;
        v->gstep = d ? (d + ticks - 1) / ticks : 1 << 16;
    } else {
        v->gstep = 0;
    }
}

#ifndef VOICE_STEP_LEN
#define VOICE_STEP_LEN 64u
#define VOICE_STEP_K 2
#define VOICE_STEP_MIN 256
#endif
static const uint16_t VOICE_OWN_START = 0x0000u;
static __attribute__((noinline)) void voice_step(voice_t *v, int32_t *dst, int32_t b0, int32_t bm, int32_t bn, uint32_t n)
{
    uint32_t i;
    if (v->offp) {
        int32_t err = dst[0] - b0 - (v->lastc + v->lastd), ad = v->lastd < 0 ? -v->lastd : v->lastd, ae = err < 0 ? -err : err;
        v->offp = 0;
        if (ae > VOICE_STEP_K * ad + VOICE_STEP_MIN) {
            v->offc = err;
            v->offn = (uint8_t)VOICE_STEP_LEN;
        }
    }
    for (i = 0; i < n && v->offn; i++, v->offn--)
        dst[i] -= (v->offc * (int32_t)v->offn) / (int32_t)VOICE_STEP_LEN;
    if (!v->active) {
        const int32_t c = dst[n - 1] - bn;
        if (c)
            for (i = 0; i < n; i++)
                dst[i] -= c * (int32_t)(i + 1u) / (int32_t)CTL;
    }
    v->lastc = dst[n - 1] - bn;
    v->lastd = v->lastc - (dst[n - 2] - bm);
}

#include "voice_stk.h"
static void cycle_start(track_t *t, voice_t *v, int sounding);
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s2 = v->s[2], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    uint32_t keep = e->keep;
    if (!sounding)
        stk_clean(t, v);
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->xg = t->lay_xg;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)VOX_IX(t, v);
    glide_set(t, v, glide);
    v->apitch = t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch16;
    v->again = t->atg_vel * 258;
    v->stage2 = 1;
    v->offn = 0;
    v->offp = (uint8_t)(sounding || ((VOICE_OWN_START >> t->engine) & 1u));
    if (!sounding)
        v->lastc = v->lastd = 0;
    cycle_start(t, v, sounding);
    if (TRK_IX(t) < NLIVE)
        lfn_start(t, VOX_IX(t, v), sounding);
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->env2 = 0;
        v->uft = 0;
        v->chn = VCH_FRESH;
        v->side = t->sp_alt;
        t->sp_alt ^= 1u;
    }
    if (TRK_HIDDEN(t)) {
        v->active = v->gate = 0;
        v->stage = 0;
        return;
    }
    stk_start(e, t, v, sounding);
    e->note_on(t, v);
    if (sounding && !e->sampled) {
        v->ph[0] = ph0;
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x04u)
            v->s[2] = s2;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
    }
}

static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t nv = UNI_STACKED(t->p) ? trk_unison(t) : 1u, i;
    voice_trim(t);
    voice_pool_room(t, nv);
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = nv > 1u ? (2 * (int32_t)i - (int32_t)(nv - 1u)) * 7 / (int32_t)(nv - 1u) : 0;
        if (VS_FROZEN(t, i))
            continue;
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;
        if (retrig || !v->active || !v->gate) {
            voice_start(t, v, note, nv > 4u && !(i & 1u) ? vel * 41u / 100u : nv > 1u ? vel / 2u : vel, glide);
            v->side = (uint8_t)(i & 1u);
            if (nv > 1u && i && !ENGINES[t->engine]->sampled) {
#if DUELL_BENCH
#define MONO_SEED bench_mono_seed
#else
                static uint32_t seed = 0x1234567u;
#define MONO_SEED seed
#endif
                MONO_SEED = MONO_SEED * 1664525u + 1013904223u;
                v->ph[0] += MONO_SEED;
            }
        } else {
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            v->xg = t->lay_xg;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
    }
    t->mono_note = (uint8_t)note;
}

static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

static void trk_note_on_x(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = trk_vmode(t);
    if (t->p[P_MUTE])
        return;
    if (t->xf_on || t->eng_req != t->engine) {
        for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < 4u)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;
        t->xp_note[i] = (uint8_t)note;
        t->xp_vel[i] = (uint8_t)vel;
        return;
    }
    mod_note(t, note, vel);
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    i = mode != V_LEGATO || !any;
    if (i)
        lfn_part(t);
    if (!any && !t->arp_ph) {
        if (!t->p[P_LTRIG])
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        t->lfo_fade = 0;
        if (!t->p[P_L2TRIG])
            t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25;
        t->lfo2.fade = 0;
    }
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        t->nmono = 0;
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;
        if (mode == V_MONO && !UNI_STACKED(t->p))
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
static uint32_t ev_t[5];
static uint32_t ns_ticks, ns_n, ns_mo;
#endif
static void trk_note_on_now(track_t *t, uint32_t note, uint32_t vel)
{
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    const uint32_t ns_t0 = TC_TICKS();
#endif
    int mo = morph_begin(t, 0);
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    ns_mo += TC_TICKS() - ns_t0;
#endif
    trk_note_on_x(t, note, vel);
    if (mo)
        morph_end(t);
#if defined(DUELL_TWOCORE) && DUELL_TWOCORE && TC_MEAS
    ns_ticks += TC_TICKS() - ns_t0;
    ns_n++;
#endif
}

#ifndef VS_MAX
#define VS_MAX 1u
#endif
#define VS_QN 16u
typedef struct { uint8_t note, vel; uint16_t xg; } vs_ent_t;
static vs_ent_t vs_q[NTRK][VS_QN];
static uint8_t vs_qn[NTRK], vs_n[NTRK];
static uint32_t vs_held;
static int vs_sounding(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u && t->v[i].note == note)
            return 1;
    return 0;
}
#ifndef VS_LATE
#if DUELL_TWOCORE
static uint32_t tcr_late(void);
#define VS_LATE() tcr_late()
#else
#define VS_LATE() 0u
#endif
#endif
#define VS_HOLD 16u
static uint8_t vs_hold, vs_turn, vs_one;
static __attribute__((noinline)) void vs_open(void)
{
    const uint32_t l = VS_LATE();
    vs_hold = l < 2u ? 0u : vs_hold < VS_HOLD ? (uint8_t)(vs_hold + 1u) : VS_HOLD;
    vs_turn ^= 1u;
    vs_one = l != 0;
    vs_n[0] = vs_n[1] = l == 2u && vs_hold < VS_HOLD ? VS_MAX : 0u;
}
static void vs_use(uint32_t p, uint32_t n)
{
    vs_n[p] = (uint8_t)(vs_n[p] + n);
    if (vs_one)
        vs_n[p ^ 1u] = (uint8_t)(vs_n[p ^ 1u] + n);
}
static void trk_note_on_1(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t p = TRK_IX(t);
    if (p < NTRK && !t->p[P_MUTE] && !(trk_vmode(t) == V_POLY && vs_sounding(t, note))) {
        if (trk_vmode(t) == V_POLY && (vs_qn[p] || vs_n[p] >= VS_MAX) && vs_qn[p] < VS_QN) {
            vs_ent_t *e = &vs_q[p][vs_qn[p]++];
            e->note = (uint8_t)note;
            e->vel = (uint8_t)vel;
            e->xg = t->lay_xg;
            vs_held++;
            return;
        }
        vs_use(p, UNI_STACKED(t->p) ? trk_unison(t) : 1u);
    }
    trk_note_on_now(t, note, vel);
}
static __attribute__((noinline)) void vs_block(void)
{
    uint32_t p, q, i, k;
    vs_open();
    for (q = 0; q < NTRK; q++) {
        p = q ^ vs_turn;
        track_t *t = &trk[p];
        for (k = 0; k < vs_qn[p] && vs_n[p] < VS_MAX; k++) {
            uint16_t xg = t->lay_xg;
            t->lay_xg = vs_q[p][k].xg;
            vs_use(p, 1u);
            trk_note_on_now(t, vs_q[p][k].note, vs_q[p][k].vel);
            t->lay_xg = xg;
        }
        for (i = 0; k + i < vs_qn[p]; i++)
            vs_q[p][i] = vs_q[p][k + i];
        vs_qn[p] = (uint8_t)i;
    }
}
static void vs_cancel(track_t *t, uint32_t note)
{
    uint32_t p = TRK_IX(t), i, k = 0;
    if (p >= NTRK)
        return;
    for (i = 0; i < vs_qn[p]; i++)
        if (vs_q[p][i].note != note)
            vs_q[p][k++] = vs_q[p][i];
    vs_qn[p] = (uint8_t)k;
}

#define trk_note_on trk_note_on_1
static void trk_note_off_1(track_t *t, uint32_t note);
#define trk_note_off trk_note_off_1

static void trk_note_off_1(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = trk_vmode(t);
#if DUELL_BENCH
    bench_noff++, bench_noff_ms = fm1_ms;
#endif
    vs_cancel(t, note);
    for (i = 0; i < t->xp_n; i++)
        if (t->xp_note[i] != note) {
            t->xp_note[k] = t->xp_note[i];
            t->xp_vel[k++] = t->xp_vel[i];
        }
    t->xp_n = (uint8_t)k;
    mono_remove(t, note);
    if (mode != V_POLY) {
        uint32_t nv = UNI_STACKED(t->p) ? trk_unison(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        if (VS_FROZEN(t, i)) {
                            sh_pend_off |= (uint16_t)(1u << i);
                            continue;
                        }
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].note == note && t->v[i].gate) {
            if (VS_FROZEN(t, i)) {
                sh_pend_off |= (uint16_t)(1u << i);
                continue;
            }
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
}

static void trk_all_off_1(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        if (VS_FROZEN(t, i)) {
            sh_pend_off |= (uint16_t)(1u << i);
            continue;
        }
        t->v[i].gate = 0;
        t->v[i].stage = !t->v[i].active ? 0 : t->v[i].stage == 4u ? 4 : 3;
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
    if (TRK_IX(t) < NTRK)
        vs_qn[TRK_IX(t)] = 0;
}
#define trk_all_off trk_all_off_1

#define XF_BLOCKS 4u
static void engine_block(track_t *t)
{
    uint32_t i, any = 0;
    if (VS_SHARE && t == &trk[0] && sh_busy)
        return;
    if (t->xf_on || t->eng_req != t->engine) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= t->v[i].active;
            if (any) {
                t->xf_on = 1;
                t->xf = XF_BLOCKS;
                return;
            }
        } else if (t->xf) {
            return;
        }
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
        }
        t->engine = eng_idx(t->eng_req);
        eng_mem_claim(t);
        t->xf_on = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on_1(t, t->xp_note[i], t->xp_vel[i]);
        }
    }
    eng_mem_claim(t);
    for (i = 0; i < PE_N; i++)
        t->pe_old[i] = t->p[PE_ID(i)];
}

static uint32_t beat_samples(void);
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;
    if (x > 49152u)
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
static void esync_coefs(const track_t *t, uint32_t a, uint32_t d, uint32_t r, uint32_t *k)
{
    const int16_t *p = t->p;
    if (p[P_ESYNC]) {
        uint32_t q = beat_samples();
        k[0] = esync_one(q, p[a], 0);
        k[1] = esync_one(q, p[d], 1);
        k[2] = esync_one(q, p[r], 2);
    } else {
        k[0] = ENV_LIN[p[a] & 127];
        k[1] = ENV_EXP[p[d] & 127];
        k[2] = ENV_EXP[p[r] & 127];
    }
}
static __attribute__((noinline)) void esync_coef(const track_t *t)
{
    esync_coefs(t, P_ATK, P_DEC, P_REL, ((track_t *)t)->esk);
}
static __attribute__((noinline)) void esync2_coef(const track_t *t)
{
    esync_coefs(t, P_E2ATK, P_E2DEC, P_E2REL, ((track_t *)t)->esk2);
}

#include "cycle.c"
#define E2_SLEW 3145727
static void env2_tick(const track_t *t, voice_t *v)
{
    int32_t sus = (int32_t)t->p[P_E2SUS] << 17;
    if (!v->gate && v->stage2 && v->stage2 < 3u)
        v->stage2 = 3;
    switch (v->stage2) {
    case 1:
        v->env2 += (int32_t)t->esk2[0];
        if (v->env2 >= (1 << 24)) {
            v->env2 = 1 << 24;
            v->stage2 = 2;
        }
        break;
    case 2:
        v->env2 += clamp(mulq16(sus - v->env2, t->esk2[1]), -E2_SLEW, E2_SLEW);
        break;
    case 3:
        v->env2 -= clamp(mulq16(v->env2, t->esk2[2]), 0, E2_SLEW);
        if (v->env2 < (1 << 12)) {
            v->env2 = 0;
            v->stage2 = 0;
        }
        break;
    default:
        v->env2 = 0;
        break;
    }
}

static uint32_t drift_clk[NTRK];
static inline uint32_t dr_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
static inline int32_t dr_s(uint32_t x) { return (int32_t)(dr_hash(x) >> 16) - 32768; }
static inline uint32_t dr_sc(uint32_t a, uint32_t k) { return (a >> 12) * k + (((a & 4095u) * k) >> 12); }
static __attribute__((noinline)) void drift_voice(uint32_t ti, const voice_t *v, uint32_t slot, int32_t amt, int32_t *fine, int32_t *cut, int32_t *ef)
{
    uint32_t s = ((uint32_t)(uint16_t)v->mrnd << 8 | slot << 1 | ti) * 0x9E3779B9u, vs = slot * 2u + ti;
    uint32_t len = 1024u + (dr_hash(vs + 7u) & 511u), tt = drift_clk[ti] + (dr_hash(vs + 101u) & 1023u);
    uint32_t k = tt / len, x = ((tt - k * len) << 12) / len, sm = (((x * x) >> 12) * (3u * 4096u - 2u * x)) >> 12;
    int32_t a = dr_s(vs * 0x85EBCA6Bu + k * 0xC2B2AE35u), b = dr_s(vs * 0x85EBCA6Bu + (k + 1u) * 0xC2B2AE35u);
    int32_t w = a + (((b - a) * (int32_t)sm) >> 12);
    *fine = (dr_s(s + 1u) + w) * amt * 14 / 4161536;
    *cut = dr_s(s + 2u) * amt * 320 / 4161536;
    *ef = 4096 + (dr_s(s + 3u) >> 2) * amt * 655 / 1040384;
}

#define ENV_REL ((1 << 24) / 7)
#define ENV_FALL E2_SLEW
static int32_t env_tick(track_t *t, voice_t *v, int32_t ef)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17, d;
    switch (v->stage) {
    case 1:
        v->env += (int32_t)(ef == 4096 ? t->esk[0] : dr_sc(t->esk[0], (uint32_t)(8192 - ef)));
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        d = mulq16(sus - v->env, ef == 4096 ? t->esk[1] : dr_sc(t->esk[1], (uint32_t)(8192 - ef)));
        if (d < (sus - v->env) / 2 && d < 0)
            d = (sus - v->env) / 2;
        v->env += clamp(d, -ENV_FALL, ENV_FALL);
        break;
    case 3:
        d = mulq16(v->env, ef == 4096 ? t->esk[2] : dr_sc(t->esk[2], (uint32_t)(8192 - ef)));
        if (d > v->env / 2)
            d = v->env / 2;
        v->env -= clamp(d, 0, ENGINES[t->engine] == &ENG_WHEEL ? ENV_REL : ENV_FALL);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:
        v->env = 0;
        v->stage = 0;
        v->active = 0;
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

static __attribute__((noinline)) void spread_clear(int32_t *sbuf)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        sbuf[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out, const int32_t *sbuf)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += sbuf[i];
}

static __attribute__((noinline)) void atg_voice(const track_t *t, voice_t *v, vmod_t *m)
{
    int32_t want = t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch_cur, d = want - v->apitch, g;
    if (d && !t->p[P_GLIDE]) {
        v->apitch = want;
    } else if (d) {
        int32_t st = (int32_t)(ENV_LIN[t->p[P_GLIDE] & 127] >> 14);
        if (st < 1)
            st = 1;
        v->apitch += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
    }
    m->adelta = v->apitch - v->pitch_cur;
    g = t->atg_vel * 258 - v->again;
    v->again += g > -4 && g < 4 ? g : g / 4;
    m->again = v->again;
}

enum { DX_E2, DX_L1, DX_F2E, DX_F2L1, DX_F2L2, DX_RES, DX_CUT, DX_CUT2, DX_RES0, DX_N };
#ifndef DEP_CUT
#define DEP_CUT (4 * 256)
#endif
#ifndef DEP_SLEW
#define DEP_SLEW (2 * 256)
#endif
static int32_t dep_x[NLIVE][DX_N];
static uint8_t dep_on[NLIVE];
#define DEPX(t, k) dep_x[TRK_IX(t)][k]
static __attribute__((noinline)) void dep_follow(const track_t *t)
{
    const int16_t *p = t->p;
    int32_t tg[DX_N], *x = &DEPX(t, 0);
    uint32_t k, on = 0, was = dep_on[TRK_IX(t)];
    tg[DX_E2] = p[P_E2FLT];
    tg[DX_L1] = p[P_LD_FLT];
    tg[DX_F2E] = XV(t, X_ENV2);
    tg[DX_F2L1] = XV(t, X_LFO1);
    tg[DX_F2L2] = XV(t, X_LFO2);
    tg[DX_RES] = p[P_FREEB];
    tg[DX_CUT] = clamp(p[P_FREEA], 0, UF_STEPS);
    tg[DX_CUT2] = p[P_CUT2];
    for (k = 0; k < NVOICE; k++)
        on |= t->v[k].active;
    dep_on[TRK_IX(t)] = on != 0u;
    on = on && was;
    x[DX_RES0] = x[DX_RES];
    for (k = 0; k < DX_RES0; k++) {
        int32_t g = (k == DX_RES ? clamp(tg[k], 0, 127) : k >= DX_CUT ? tg[k] : DEP_AMT(tg[k])) * 256, d = g - x[k], sl = k >= DX_CUT ? DEP_CUT : DEP_SLEW;
        x[k] = on ? x[k] + clamp(d, -sl, sl) : g;
    }
    if (!on)
        x[DX_RES0] = x[DX_RES];
}
#define UF_TOP (UF_STEPS << 8)
#define ACCENT_BOTH(e) ((e) == &ENG_ANALOG || (e) == &ENG_NOISE)
#define UF_KZ (4 << 8)
#define UF_K(res) res_k((res) * 256, 0)
#define UF_K24A 7568
#define UF_K24B(res) res_k((res) * 256, 1u)
#define UF_KNEE 48000
#define UF_KNEE_M 96000
static __attribute__((noinline)) void uf_coef(tsvf_t *f, int32_t idx, int32_t k, uint32_t sh) { tsvf_coef_k(f, idx, k, sh); }
static __attribute__((noinline)) uint32_t uf_sh(int32_t i, int32_t j) { return svf_sh(svf_g(i > j ? i : j)); }
#define UF_FALL 128
static __attribute__((noinline)) void uf_damp(vmod_t *m, int32_t r, int32_t r0)
{
    m->k[0] = m->k[1] = (int16_t)res_k(r, 0);
    m->k[2] = m->k[3] = (int16_t)res_k(r, 1u);
    if (r != r0)
        m->k[1] = (int16_t)res_k(r0, 0), m->k[3] = (int16_t)res_k(r0, 1u);
}
#define UF_OUT(x, bp, lo) ((int32_t)(((int64_t)ax * (x) + (int64_t)ab * (bp) + (int64_t)al * (lo) + (1 << 17)) >> 18))
#define UF_EZ 4
static inline int32_t uf_glide(int32_t w, int32_t o)
{
    int32_t d = w - o, s = d / 4;
    if (d > -8 && d < 8)
        return w;
    if (w < 0 ? o < w : o > w)
        s = clamp(s, -UF_FALL, UF_FALL);
    return o + s;
}
static __attribute__((noinline)) void uf_wgts(voice_t *v, int32_t uc, int32_t md, int32_t *o)
{
    int32_t wb = md <= 64 ? md << 4 : ((UF_HP - md) * 65) >> 2, wl = md < 64 ? 1024 - wb : 0, wh = md > 64 ? 1024 - wb : 0;
    int32_t gl = uc < UF_KZ ? uc : UF_KZ, gt = UF_TOP - uc < UF_KZ ? UF_TOP - uc : UF_KZ;
    uint32_t i;
    o[0] = (wh * gt) >> 10;
    o[1] = ((((wb * gl) >> 10) * gt) >> 10) - o[0];
    o[2] = ((wl * gl) >> 10) - o[0];
    for (i = 0; i < 3u; i++) {
        if (v->uft)
            o[i] = uf_glide(o[i], v->ufw[i]);
        else
            v->ufw[i] = (int16_t)o[i];
    }
}
typedef struct {
    int32_t s1, s2;
    tsvf_t c, o, d, b;
    uint32_t sh;
    int32_t k, dk;
    int32_t w[3], dw[3];
    int32_t lim;
    uint8_t is, os, mv, wm, lp;
} uf_st_t;
#define UF_NOLIM 0x3FFFFFFF
static __attribute__((noinline)) int32_t uf_lim(int32_t y, int32_t lim) { return lim == 65536 ? clamp(y, -65536, 65536) : soft_knee(y << 1, UF_KNEE_M) >> 1; }
#define UF_SVF(r, a, g)                                                                                                \
    int32_t x = buf[i] >> is, w1 = (a) * (x - s2 - (((r) * s1) >> 12)) + e1, w2, v1, y;                                \
    e1 = w1 & em;                                                                                                      \
    w1 >>= sq;                                                                                                         \
    v1 = s1 + (w1 >> 1);                                                                                               \
    w2 = (g) * v1 + e;                                                                                                 \
    e = w2 & em;                                                                                                       \
    w2 >>= sq;                                                                                                         \
    y = s2 + (w2 >> 1);                                                                                                \
    s1 = svf_hold(s1 + w1, a, sq + 1u);                                                                                \
    s2 = clamp(s2 + w2, -150000, 150000)
#define UF_PUT()                                                                                                       \
    if (y > lim || y < -lim)                                                                                           \
        y = uf_lim(y, lim);                                                                                            \
    buf[i] = y << os
#define UF_LINE1(j, x) st.x = (q->o.x + q->d.x * at + ((q->b.x * bk) >> 10) - j.x) >> 2
static __attribute__((noinline)) void uf_stage_w(uf_st_t *q, int32_t *buf, uint32_t n)
{
    const uint32_t sq = 12u + q->sh;
    const int32_t em = (1 << sq) - 1;
    int32_t s1 = q->s1, s2 = q->s2, e = (em >> 1) + 1, e1 = e, k = q->k, ax = q->w[0], ab = q->w[1], al = q->w[2], dx = q->dw[0], db = q->dw[1], dl = q->dw[2], ex = 0, eb = 0, el = 0;
    const int32_t is = q->is, os = q->os, lim = q->lim, dk = q->dk;
    tsvf_t c = q->c, j = q->o, st = {0, 0, 0};
    uint32_t i;
    if (dx > UF_EZ || dx < -UF_EZ || dl > UF_EZ || dl < -UF_EZ)
        ex = dx, eb = db, el = dl, dx = db = dl = 0;
    else
        dx *= 8, db *= 8, dl *= 8;
    for (i = 0; i < n; i++) {
        if (!(i & 7u)) {
            const int32_t at = (int32_t)i + 8, bk = at * (32 - at) * (32 - at);
            if (q->mv)
                UF_LINE1(j, r), UF_LINE1(j, a), UF_LINE1(j, g);
            if (i == CTL / 2)
                ex = -ex, eb = -eb, el = -el;
        }
        if (q->mv && !(i & 1u))
            j.r += st.r, j.a += st.a, j.g += st.g, c.r = j.r >> 5, c.a = j.a >> 5, c.g = j.g >> 5;
        UF_SVF(c.r, c.a, c.g);
        dx += ex, db += eb, dl += el;
        ax += dx, ab += db, al += dl, k += dk;
        y = UF_OUT(x, ((k >> 5) * v1) >> 12, y);
        UF_PUT();
    }
    q->s1 = s1, q->s2 = s2;
}
static inline __attribute__((always_inline)) int32_t uf_clip(int32_t v, int32_t h) { v = v > h ? h : v; return v < -h ? -h : v; }
#define UF_STEP(r, a, g)                                                                                               \
    do {                                                                                                               \
        int32_t x = *b >> 1, d, v, y;                                                                                  \
        d = (a) * (x - s2 - (((r) * s1) >> 12)) + e1;                                                                  \
        e1 = d & em;                                                                                                   \
        d >>= sq;                                                                                                      \
        v = s1 + (d >> 1);                                                                                             \
        s1 = uf_clip(s1 + d, 65536);                                                              \
        d = s1 >> 9;                                                                                                   \
        s1 -= (((d * ((a) * d)) >> sq1) * (s1 >> 4) + 2048) >> 12;                                                     \
        d = (g) * v + e;                                                                                               \
        e = d & em;                                                                                                    \
        d >>= sq;                                                                                                      \
        y = s2 + (d >> 1);                                                                                             \
        s2 = uf_clip(s2 + d, 150000);                                                                                  \
        if (!lp)                                                                                                       \
            y = (cx * x + cb * ((k * v) >> 12) + cl * y + 512) >> 10;                                                  \
        if ((uint32_t)(y + lim) > 2u * (uint32_t)lim)                                                                  \
            y = uf_lim(y, lim);                                                                                        \
        *b++ = y << 1;                                                                                                 \
    } while (0)
static inline __attribute__((always_inline)) void uf_loop(uf_st_t *q, int32_t *b, uint32_t n, const uint32_t lp, const uint32_t mv)
{
    const uint32_t sq = 12u + q->sh, sq1 = sq + 1u;
    const int32_t em = (1 << sq) - 1, k = q->k >> 5, cx = q->w[0] >> 8, cb = q->w[1] >> 8, cl = q->w[2] >> 8, lim = q->lim;
    int32_t s1 = q->s1, s2 = q->s2, e = (em >> 1) + 1, e1 = e;
    if (!mv) {
        const int32_t r = q->c.r, a = q->c.a, g = q->c.g;
        do
            UF_STEP(r, a, g);
        while (--n);
    } else {
        tsvf_t j = q->o, st = {0, 0, 0};
        if (!q->mv)
            j.r = q->c.r << 5, j.a = q->c.a << 5, j.g = q->c.g << 5;
        do {
            if (q->mv) {
                const int32_t at = 40 - (int32_t)n, bk = at * (32 - at) * (32 - at);
                UF_LINE1(j, r), UF_LINE1(j, a), UF_LINE1(j, g);
            }
            do {
                const int32_t r = (j.r += st.r) >> 5, a = (j.a += st.a) >> 5, g = (j.g += st.g) >> 5;
                do
                    UF_STEP(r, a, g);
                while (--n & 1u);
            } while (n & 7u);
        } while (n);
    }
    q->s1 = s1, q->s2 = s2;
}
static __attribute__((noinline)) void uf_lps(uf_st_t *q, int32_t *b, uint32_t n) { uf_loop(q, b, n, 1u, 0u); }
static __attribute__((noinline)) void uf_lpm(uf_st_t *q, int32_t *b, uint32_t n) { uf_loop(q, b, n, 1u, 1u); }
static __attribute__((noinline)) void uf_any(uf_st_t *q, int32_t *b, uint32_t n) { uf_loop(q, b, n, 0u, 1u); }
static __attribute__((noinline)) void uf_run(uf_st_t *q, int32_t *buf, uint32_t n)
{
    if ((!q->lp && (q->wm || q->dk)) || q->lim == UF_NOLIM)
        uf_stage_w(q, buf, n);
    else if (!q->lp)
        uf_any(q, buf, n);
    else if (q->mv)
        uf_lpm(q, buf, n);
    else
        uf_lps(q, buf, n);
}
static __attribute__((noinline)) void uf_line(uf_st_t *q, int32_t idx, int32_t i0, int32_t ib, int32_t k, int32_t k0)
{
    q->sh = uf_sh(idx, q->mv ? i0 > ib ? i0 : ib : idx);
    uf_coef(&q->c, idx, k, q->sh);
    q->k = k0 << 5, q->dk = k - k0;
    if (q->mv) {
        uf_coef(&q->o, i0, k0, q->sh);
        uf_coef(&q->b, ib, k0, q->sh);
        q->d.r = q->c.r - q->o.r, q->d.a = q->c.a - q->o.a, q->d.g = q->c.g - q->o.g;
        q->b.r = q->o.r - q->b.r - q->d.r, q->b.a = q->o.a - q->b.a - q->d.a, q->b.g = q->o.g - q->b.g - q->d.g;
        q->o.r *= 32, q->o.a *= 32, q->o.g *= 32;
    }
}
static __attribute__((noinline)) void uf_body(voice_t *v, int32_t *buf, uint32_t n, int32_t uc, const vmod_t *m, uint32_t mv, int32_t uc0, int32_t ucb)
{
    const int16_t *p = m->p;
    uf_st_t q;
    uint32_t i, s24 = p[P_FREED] == 2, mix;
    int32_t k1 = s24 ? UF_K24A : m->k[0], k10 = s24 ? UF_K24A : m->k[1], bl = 0, blend = 0, w[3], fd = 0, b1 = v->uf[2], b2 = v->uf[3];
    int32_t dry[CTL];
    const int32_t idx = 40 + ((uc * 99) >> 6), i0 = 40 + ((uc0 * 99) >> 6), ib = 40 + ((ucb * 99) >> 6);
    if (v->msl) {
        int32_t b24 = v->msl & 0x8000u ? 32 : 0;
        bl = s24 ? 32 : 0;
        bl += ((b24 - bl) * (int32_t)(v->msl & 0x7FFFu)) >> 15;
        s24 = bl >= 32;
        blend = bl > 0 && bl < 32;
        if (blend)
            k1 += ((UF_K24A - k1) * bl) >> 5, k10 += ((UF_K24A - k10) * bl) >> 5;
    }
    uf_wgts(v, uc, clamp(p[P_FREEC], 0, UF_HP), w);
    q.s1 = v->uf[0], q.s2 = v->uf[1];
    if (!v->uft) {
        q.s1 = 0;
        q.s2 = w[0] ? 0 : buf[0] >> 1;
    } else if (!blend && v->uft != 1u + s24) {
        fd = s24 ? 1 : -1;
    }
    if ((s24 || blend) && v->uft != 2u) {
        b1 = 0;
        b2 = q.s2;
    }
    v->uft = (uint8_t)(1u + (s24 || blend));
    mix = fd || blend;
    q.mv = (uint8_t)mv;
    uf_line(&q, idx, i0, ib, k1, k10);
    for (i = 0, q.wm = 0; i < 3u; i++) {
        q.w[i] = v->ufw[i] * 256;
        q.dw[i] = w[i] - v->ufw[i];
        q.wm |= q.dw[i] != 0;
        v->ufw[i] = (int16_t)w[i];
    }
    q.lp = !q.wm && !(w[0] | w[1]) && w[2] == 1024;
    q.is = 1, q.os = 1, q.lim = UF_KNEE_M / 2;
    if (mix)
        q.os = 0, q.lim = UF_NOLIM;
    else if (s24)
        q.lim = 65536;
    uf_run(&q, buf, n);
    v->uf[0] = q.s1, v->uf[1] = q.s2;
    if (s24 || mix) {
        if (mix)
            for (i = 0; i < n; i++)
                dry[i] = buf[i], buf[i] = clamp(buf[i], -65536, 65536);
        q.s1 = b1, q.s2 = b2;
        uf_line(&q, idx, i0, ib, m->k[2], m->k[3]);
        if (mix)
            q.is = 0;
        else
            q.lim = UF_KNEE_M / 2;
        uf_run(&q, buf, n);
        b1 = q.s1, b2 = q.s2;
        if (mix) {
            int32_t xg = fd ? (fd > 0 ? 0 : 32) : bl;
            for (i = 0; i < n; i++) {
                xg += fd;
                buf[i] = soft_knee((dry[i] + (((buf[i] - dry[i]) * xg) >> 5)) * 2, UF_KNEE_M);
            }
        }
    }
    v->uf[2] = b1, v->uf[3] = b2;
}
static __attribute__((noinline)) void uf_go(voice_t *v, int32_t *buf, uint32_t n, int32_t uc, const vmod_t *m) { uf_body(v, buf, n, uc, m, 0, uc, uc); }
#define UF_MV 32
static __attribute__((noinline)) void uf_go_mv(voice_t *v, int32_t *buf, uint32_t n, int32_t uc, const vmod_t *m, int32_t uc0, int32_t ucb) { uf_body(v, buf, n, uc, m, 1, uc0, ucb); }
typedef struct { int16_t c, s, e, b; } vsm_t;
static vsm_t vsm[NLIVE][NVOICE] __attribute__((section(".pool")));
#define AMP_BEND 48
static __attribute__((noinline)) uint32_t amp_slope(const track_t *t, const voice_t *v, const vmod_t *m)
{
    vsm_t *y = &vsm[PART_OF(t)][VOX_IX(t, v)];
    int32_t d = m->amp1 - m->amp0, e = v->chn == VCH_FRESH ? 0 : y->s - d;
    e = clamp(e, -32767, 32767);
    if (e > -AMP_BEND && e < AMP_BEND)
        e = 0;
    y->e = (int16_t)e;
    y->s = (int16_t)(!m->amp1 && d < -AMP_BEND ? 0 : d);
    return (uint32_t)(e != 0) | (uint32_t)(y->s != d);
}
static __attribute__((noinline)) void uf_voice(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n,
                                               const vmod_t *m, int32_t uc)
{
    int32_t tmp[CTL];
    uint32_t i;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        tmp[i] = 0;
    e->render(t, v, tmp, n, m);
    uf_go(v, tmp, n, uc, m);
    for (i = 0; i < n; i++)
        dst[i] += tmp[i];
}
#define UF_BYP 3u
static __attribute__((noinline)) void uf_edge(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n, const vmod_t *m, int32_t uc, int in)
{
    int32_t tmp[CTL], dry[CTL];
    uint32_t i;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        tmp[i] = 0;
    e->render(t, v, tmp, n, m);
    for (i = 0; i < n; i++)
        dry[i] = tmp[i];
    uf_go(v, tmp, n, uc, m);
    for (i = 0; i < n; i++) {
        int32_t w = (int32_t)(in ? i + 1u : n - 1u - i);
        dst[i] += dry[i] + (tmp[i] - dry[i]) * w / (int32_t)n;
    }
}
#include "pernote.c"
#include "voice_chain.c"
static int16_t tune_key = TUNE_DEF;
static int16_t tune_u, tune_f;
static int16_t tune_o;
static __attribute__((noinline)) void tune_step(uint32_t live)
{
    static int16_t x;
    int32_t g = song.g[G_TUNE], d;
    g = g >= TUNE_MIN && g <= TUNE_MAX ? g : TUNE_DEF;
    d = g - x;
    x = (int16_t)(live && x ? x + clamp(d, -16, 16) : g);
    tune_o = (int16_t)(x - g);
}
static void tune_get(int32_t *u, int32_t *f)
{
    int32_t g = song.g[G_TUNE];
    if (tune_o)
        g = (g >= TUNE_MIN && g <= TUNE_MAX ? g : TUNE_DEF) + tune_o;
    if (g != tune_key) {
        int32_t su = 0, sf = 0;
        if (g >= TUNE_MIN && g <= TUNE_MAX && g != TUNE_DEF) {
            uint64_t x = ((uint64_t)(g > TUNE_DEF ? g : TUNE_DEF) << 30) / (uint64_t)(g > TUNE_DEF ? TUNE_DEF : g);
            uint32_t l = 0, i, w, r;
            for (i = 0; i < 24u; i++) {
                x = (x * x) >> 30;
                l <<= 1;
                if (x >= (2ull << 30)) {
                    x >>= 1;
                    l |= 1u;
                }
            }
            w = l * 192u;
            r = (uint32_t)((((uint64_t)(w & 0xFFFFFFu)) * 14794u / 1000u + (1u << 23)) >> 24);
            su = (int32_t)(w >> 24);
            sf = (int32_t)r;
            if (g < TUNE_DEF)
                su = -su, sf = -sf;
        }
        tune_key = (int16_t)g;
        tune_u = (int16_t)su;
        tune_f = (int16_t)sf;
    }
    *u = tune_u;
    *f = tune_f;
}
typedef struct {
    track_t *t;
    const engine_t *e;
    int32_t *out, *sbuf;
    uint32_t own, spread_on, msl, uf;
    int32_t ucut0;
} vrctx_t;
static __attribute__((noinline)) void voice_render(const vrctx_t *c, voice_t *v, vmod_t *m)
{
    track_t *t = c->t;
    const engine_t *e = c->e;
    const int16_t *p = m->p;
    const uint32_t n = CTL, uf = c->uf, msl = c->msl;
    int32_t ucut0 = c->ucut0;
    m->ucut = m->ucn = UF_TOP;
    int32_t *dst = c->spread_on > v->side ? c->sbuf : c->out, b0 = dst[0], bn = dst[n - 1], bm = dst[n - 2];
#define VSTEP() voice_step(v, dst, b0, bm, bn, n)
    {
        uint32_t on = chain_on(t, v, p) | chain_f1_on(e, t, v, m, ucut0) | (STK_N(t, v) > 1u) | amp_slope(t, v, m);
        if (on | (v->chn == VCH_RUN)) {
            chain_block(e, t, v, dst, n, m, ucut0, msl, on);
            VSTEP();
            return;
        }
    }
    v->chn = VCH_OFF;
    if (uf) {
        v->msl = (uint16_t)msl;
        int32_t kt = p[P_KTRK] ? UF_KT(p[P_KTRK], v->pitch_cur) : 0;
        int32_t uc = clamp(ucut0 + m->cutoff + kt, 0, UF_TOP);
        int32_t ucn = clamp(ucut0 + m->cutoff - m->acc1 + kt, 0, UF_TOP);
        m->cutoff = 0;
        m->ucut = uc;
        m->ucn = ucn;
        if ((uc < UF_TOP || p[P_FREEC] > 0) && !BYP(t, BY_MULTI)) {
            if (v->uft == UF_BYP) {
                v->uft = 0;
                uf_edge(e, t, v, dst, n, m, uc, 1);
            } else {
                uf_voice(e, t, v, dst, n, m, uc);
            }
            VSTEP();
            return;
        }
        if (v->uft && v->uft != UF_BYP) {
            uf_edge(e, t, v, dst, n, m, UF_TOP, 0);
            v->uft = UF_BYP;
            VSTEP();
            return;
        }
        v->uft = UF_BYP;
    }
    e->render(t, v, dst, n, m);
    VSTEP();
#undef VSTEP
}
static void dist_run(int32_t *s, int32_t d, int32_t *b, uint32_t n, int32_t w0, int32_t w1);
static __attribute__((noinline)) void voice_render_own(const vrctx_t *c, voice_t *v, vmod_t *m)
{
    int32_t b[CTL];
    vrctx_t q = *c;
    pnv_t *y = &pnv[PART_OF(c->t)][v - c->t->v];
    uint32_t i;
    memset(b, 0, sizeof b);
    q.out = b, q.spread_on = 0;
    voice_render(&q, v, m);
    if (c->own & PNO_SAT) {
        dist_run(y->st, (y->w1 + 128) >> 8, b, CTL, y->w0, y->w1);
        if (!v->active || (!m->amp1 && v->stage == 2)) {
            const int32_t e = b[CTL - 1];
            for (i = 0; i < CTL; i++)
                b[i] -= e * (int32_t)(i + 1u) / (int32_t)CTL;
            memset(y->st, 0, sizeof y->st);
        }
    }
    if (c->own & PNO_PAN) {
        int32_t g = y->g[0] * 65536, h = y->g[1] * 65536, dg = (y->g[2] - y->g[0]) * (65536 / (int32_t)CTL), dh = (y->g[3] - y->g[1]) * (65536 / (int32_t)CTL);
        for (i = 0; i < CTL; i++) {
            g += dg, h += dh;
            c->sbuf[i] += (int32_t)(((int64_t)b[i] * (g >> 16)) >> 12);
            c->out[i] += (int32_t)(((int64_t)b[i] * (h >> 16)) >> 12);
        }
    } else {
        int32_t *d = c->spread_on > v->side ? c->sbuf : c->out;
        for (i = 0; i < CTL; i++)
            d[i] += b[i];
    }
}
static inline void voice_render_one(const vrctx_t *c, voice_t *v, vmod_t *m)
{
    if (c->own)
        voice_render_own(c, v, m);
    else
        voice_render(c, v, m);
}
static __attribute__((noinline)) void vs_render_set_pn(const vrctx_t *c, const uint8_t *rl, uint32_t nl, uint32_t sel, vmod_t *vm)
{
    pn_copy_t q;
    uint32_t r;
    memcpy(PN_P(&q), c->t->p, sizeof c->t->p);
    for (r = 0; r < nl; r++)
        if ((sel >> r) & 1u) {
            pn_write(c->t, rl[r], PN_P(&q), pn[PART_OF(c->t)].dr);
            vm[r].p = PN_P(&q);
            voice_render_one(c, &c->t->v[rl[r]], &vm[r]);
            vm[r].p = c->t->p;
        }
}
static inline void vs_render_set(const vrctx_t *c, const uint8_t *rl, uint32_t nl, uint32_t sel, vmod_t *vm)
{
    uint32_t r;
    if (pn[PART_OF(c->t)].fl & PNF_REND) {
        if (sel & ((1u << nl) - 1u))
            vs_render_set_pn(c, rl, nl, sel, vm);
        return;
    }
    for (r = 0; r < nl; r++)
        if ((sel >> r) & 1u)
            voice_render_one(c, &c->t->v[rl[r]], &vm[r]);
}
static __attribute__((noinline, unused)) void vs_merge(int32_t *out, int32_t *sbuf, uint32_t spread_on, const part_scr_c1_t *c1)
{
    uint32_t k;
    for (k = 0; k < CTL; k++)
        out[k] += c1->buf[k];
    if (spread_on)
        for (k = 0; k < CTL; k++)
            sbuf[k] += c1->sbuf[k];
}
static __attribute__((noinline, unused)) void vs_render_set_c1(const vrctx_t *c, const uint8_t *rl, uint32_t nl, uint32_t sel, vmod_t *vm)
{
    vs_render_set(c, rl, nl, sel, vm);
}
#ifdef DUELL_VS_TEST
uint32_t (*vs_mask_fn)(uint32_t block, uint32_t nr);
static uint32_t vs_blk;
#define VS_MASK(nl) (vs_mask_fn ? vs_mask_fn(vs_blk++, (nl)) & (uint32_t)((1u << (nl)) - 1u) : 0u)
#else
#define VS_MASK(nl) 0u
#endif
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];
typedef struct {
    vrctx_t rc;
    uint8_t rl[NVOICE];
    uint8_t nl, r0, fade;
    uint16_t nr;
    int16_t pe_new[PE_N];
} vpass_t;
static __attribute__((noinline)) void f2_fm6_share(track_t *t)
{
    uint32_t pi = TRK_IX(t), i, want;
    if (pi >= NLIVE)
        return;
    want = f2_ty(t) == TT_COMB;
    if (want && !fm6_comb[pi]) {
        uint32_t busy = 0;
        if (t->engine == ENGI_FM6)
            for (i = FM6_POLY_COMB; i < NVOICE; i++)
                if (t->v[i].active) {
                    busy = 1;
                    if (t->v[i].stage != 4u)
                        voice_kill(&t->v[i]);
                }
        if (!busy)
            fm6_comb[pi] = 1;
    } else if (!want && fm6_comb[pi]) {
        for (i = 0; i < NVOICE_COMB; i++) {
            const f2s_t *s = &f2s[pi][i];
            if (t->v[i].active && t->v[i].chn == VCH_RUN && (s->ty == TT_COMB || (s->fade && s->oty == TT_COMB)))
                return;
        }
        fm6_comb[pi] = 0;
    }
}
static inline __attribute__((always_inline)) uint32_t track_pass(track_t *t, int32_t *out, uint32_t n, vpass_t *vp, uint32_t *nrec)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    const mod_win_t *mod = &MODW(t);
    uint32_t msl = MXF(t).on && MXF(t).w[MX_SLOPE] ? MXF(t).w[MX_SLOPE] | (MXF(t).b[MX_SLOPE] == 2u ? 0x8000u : 0u) : 0u;
    const part_scr_t *scr = &pscr[PART_OF(t)];
    int32_t *spread_buf = (int32_t *)scr->sbuf;
    uint32_t spread_on = scr->spread_on;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    noi_tick(TRK_IX(t));
    const uint32_t pf = pn[PART_OF(t)].fl;
    const uint32_t lo = pn[PART_OF(t)].lo;
    uint32_t e2on = (mod->on && mod->e2) || (pf & PNF_E2FLT) || p[P_E2FLT] || DEPX(t, DX_E2) || (p[P_TWTYPE] && (XV(t, X_ENV2) || DEPX(t, DX_F2E)));
    uint32_t l2on = (mod->on && mod->l2) || (p[P_TWTYPE] && (XV(t, X_LFO2) || DEPX(t, DX_F2L2)));    
    int32_t tune, tune_fine;
    int32_t bend, bend16, bend_fine;
    uint32_t ti = TRK_IX(t);
    int32_t damt = ti < NTRK ? clamp(XV(t, X_DRIFT), 0, 127) : 0;
    tune_get(&tune, &tune_fine);
    if (ti >= NLIVE)
        return 0;
    {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8[ti];
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    uint32_t nr = 0, fade = t->xf_on && t->xf, abits = atgt_bits(t), uf = e->ufilt;
    int32_t ucut0;
    dep_follow(t);
    ucut0 = uf ? DEPX(t, DX_CUT) : 0;
    int16_t pe_new[PE_N];
    const vrctx_t rc = {t, e, out, spread_buf, pnp[PART_OF(t)].on, spread_on, msl, uf, ucut0};
    const uint32_t two = vp != 0;
    if (two)
        vp->nl = 0, vp->r0 = (uint8_t)*nrec;
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (mod->on && mod->ldep < 32767)
        lfo = mulq15(lfo, mod->ldep);
    lfo = mx_slew(t, NMSLOT, lfo);
    if (spread_on)
        spread_clear(spread_buf);
    if (fade)
        for (i = 0; i < PE_N; i++) {
            pe_new[i] = t->p[PE_ID(i)];
            t->p[PE_ID(i)] = t->pe_old[i];
        }
    track_lfo_tick(t);
    if (l2on)
        lfo_tick(t, &t->lfo2, P_L2RATE, P_L2SYNC, 0);
    esync_coef(t);
    if (damt || (pf & PNF_DRIFT))
        drift_clk[ti]++;
    if (e2on)
        esync2_coef(t);
    if (fm6_comb[ti] || p[P_TWTYPE] == (int16_t)TT_COMB)
        f2_fm6_share(t);
    if (e->block)
        e->block(t);
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch, dfine = 0, dcut = 0, def = 4096, lfv = lfo;
        if (!v->active || VS_FROZEN(t, i))
            continue;
        {
            if (pf | pn[ti].nr) {
                pn_in(t, v, i);
                damt = clamp(XV(t, X_DRIFT), 0, 127);
            }
            if (damt)
                drift_voice(ti, v, i, damt, &dfine, &dcut, &def);
            env = env_tick(t, v, def);
            if (e->ownenv && v->active) {
                env = 32767;
                if (e->done(t, v)) {
                    if (!v->env_out)
                        v->active = v->gate = v->stage = 0;
                    env = v->env_out > 4096 ? v->env_out - 4096 : 0;
                }
                v->env = v->active ? 1 << 24 : 0;
            }
            if (e2on)
                env2_tick(t, v);
            if (t->cy)
                cycle_tick(t, v);
            if (e->amp)
                env = e->amp(t, v, env);
            m.envq15 = e->ownenv ? 0 : env;
            if (lo) {
                lfn_run(t, v, i, m.envq15, l2on);
                if (lo & 1u)
                    lfv = lfn[ti][i].o[0];
            }
            if (pf | pn[ti].nr)
                pn_env(t, v, i, m.envq15);
            m.amp1 = e->ownenv ? env : mulq15(env, v->vel * 258);
            if (pf & PNF_LEVEL)
                m.amp1 = mulq15(m.amp1, pn_gain(t, i, v->chn == VCH_FRESH));
            if (pnp[ti].on)
                pnv_ctl(t, v, i);
            if (v->xg)
                m.amp1 = mulq15(m.amp1, v->xg);
            if (p[P_LD_AMP] && !BYP(t, BY_LFO1))
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfv : (lfv + 32768) >> 1, p[P_LD_AMP] * 258));
            if (fade)
                m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)XF_BLOCKS;
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16 || v->gfrac) {
            int32_t pos = (int32_t)v->pitch_cur * 65536 + v->gfrac, d = v->pitch16 * 65536 - pos;
            int32_t st = v->gstep ? v->gstep : p[P_GLIDE] ? (int32_t)ENV_LIN[p[P_GLIDE] & 127] << 2 :
                         (int32_t)(ENV_LIN[40] >> 14) << 16;
            if (st < 1)
                st = 1;
            pos += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
            v->pitch_cur = (int16_t)(pos >> 16);
            v->gfrac = (uint16_t)pos;
        }
        if (!env && !m.amp0 && v->stage == 2 && !e->sampled) {
            v->lastc = v->lastd = 0;
            continue;
        }
        const int32_t pm = (lfv * DEP_AMT(p[P_LD_PIT]) + m.envq15 * DEP_AMT(p[P_ED_PIT])) * 3, pr = (pm & 32767) * 2 + v->gfrac;
        pitch = v->pitch_cur + tune + bend16 + (pm >> 15) + (pr >> 16);
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = pitch_inc(m.pitch16);
        m.fine = v->fine + tune_fine + bend_fine + dfine + (((pr & 65535) * 237) >> 20);
        if (m.fine)
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        {
            int32_t ed = DEPX(t, DX_E2) + (pf & PNF_E2FLT ? pn_e2flt(t) : 0);
            if (mod->on && mod->vfe)
                ed = (((ed >> 8) * vel_env_q8(mod->vfe, v->mvel)) >> 8) * 256;
            m.cutoff = ((lfv * DEPX(t, DX_L1)) >> 15) +
                       (((E2Q(t, v)) * ed) >> 15);
        }
        if (e == &ENG_NOISE)
            m.cutoff += v->s[0];
        m.cutoff += dcut;
        m.acc1 = 0;
        m.shape = (64 << 8) + ((lfv * DEP_AMT(p[P_LD_SHP])) >> 7) + ((m.envq15 * DEP_AMT(p[P_ED_SHP])) >> 7);
        m.amask = abits;
        if (abits)
            atg_voice(t, v, &m);
        if (mod->on) {
            mod_voice(t, v, &m, m.fine);
            if (t->cy | t->cym)
                mod_cycle_voice(t, v, i, &m, m.fine);
        }
        if (e == &ENG_WAVE && p[P_E6])
            wave_steps(t, v, &m);
        if (e == &ENG_FORMANT)
            formant_pre(t, v, n);
        else if (e == &ENG_PHYS)
            phys_pre(t, v);
        if (e == &ENG_FM6 && (pf & PNF_REND))
            m.shape += pn_dif(t, P_E1) * 2048;
        if (pf & PNF_RES)
            uf_damp(&m, pn_res[ti][i][1], pn_res[ti][i][0]);
        else
            pn_res_part(t, v, i, &m);
        m.p = t->p;
        nr++;
        if (two && *nrec < VR_RECS) {
            vr_m[(*nrec)++] = m;
            vp->rl[vp->nl++] = (uint8_t)i;
        } else {
            voice_render_one(&rc, v, &m);
        }
    }
    if (pf | pn[ti].nr)
        pn_out(t);
    if (two) {
        vp->rc = rc;
        vp->fade = (uint8_t)fade;
        vp->nr = (uint16_t)nr;
        if (fade)
            for (i = 0; i < PE_N; i++)
                vp->pe_new[i] = pe_new[i];
        return nr;
    }
    if (spread_on)
        spread_sum(out, spread_buf);
    if (fade) {
        for (i = 0; i < PE_N; i++)
            t->p[PE_ID(i)] = pe_new[i];
        t->xf--;
    }
    return nr;
}
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    return track_pass(t, out, n, 0, 0);
}
static uint32_t track_ctl(track_t *t, int32_t *out, vpass_t *vp, uint32_t *nrec)
{
    return track_pass(t, out, CTL, vp, nrec);
}
static void track_voices(const vpass_t *vp)
{
    const uint32_t all = (1u << vp->nl) - 1u, cm = VS_MASK(vp->nl);
    vs_render_set(&vp->rc, vp->rl, vp->nl, ~cm & all, vr_m + vp->r0);
#ifdef DUELL_VS_TEST
    if (cm) {
        vrctx_t rc1 = vp->rc;
        uint32_t k;
        rc1.out = pscr_c1.buf, rc1.sbuf = pscr_c1.sbuf;
        for (k = 0; k < CTL; k++)
            pscr_c1.buf[k] = pscr_c1.sbuf[k] = 0;
        vs_render_set_c1(&rc1, vp->rl, vp->nl, cm, vr_m + vp->r0);
        vs_merge(vp->rc.out, vp->rc.sbuf, vp->rc.spread_on, &pscr_c1);
    }
#endif
}
static uint32_t track_finish(track_t *t, const vpass_t *vp)
{
    uint32_t i;
    if (vp->rc.spread_on)
        spread_sum(vp->rc.out, vp->rc.sbuf);
    if (vp->fade) {
        for (i = 0; i < PE_N; i++)
            t->p[PE_ID(i)] = vp->pe_new[i];
        t->xf--;
    }
    return vp->nr;
}

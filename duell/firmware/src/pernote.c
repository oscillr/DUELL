/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static int16_t pn_x[NLIVE][NVOICE][PN_X] __attribute__((section(".pool")));
static int16_t pn_res[NLIVE][NVOICE][2] __attribute__((section(".pool")));

static inline int32_t pn_o(const pn_rt_t *r, int32_t x) { return (x * r->a) >> r->sh; }
#define PN_ENG(id) (((id) >= P_E0 && (id) < P_E0 + 8u) || ((id) >= XW_BASE && X_ANALOG((id) - XW_BASE)))
static __attribute__((noinline)) void pn_write(const track_t *t, uint32_t vi, int16_t *p, uint32_t dm)
{
    uint32_t pi = PART_OF(t), i, fade = t->xf_on && t->xf;
    const pn_t *c = &pn[pi];
    const pn_rt_t *r = c->r, *const re = r + c->nr;
    const int16_t *x = pn_x[pi][vi];
    int32_t o[PN_N];
    dm &= (1u << c->nd) - 1u;
    if (!dm)
        return;
    for (i = 0; i < c->nd; i++)
        o[i] = c->d[i].base;
    for (; r < re; r++)
        if ((dm >> r->j) & 1u) {
            const pn_dst_t *d = &c->d[r->j];
            o[r->j] += (pn_o(r, x[r->k]) * (d->hi - d->lo)) >> 15;
        }
    for (; dm; dm &= dm - 1u) {
        const pn_dst_t *d = &c->d[i = (uint32_t)__builtin_ctz(dm)];
        if (fade && PN_ENG(d->id))
            continue;
        p[d->id] = (int16_t)clamp(o[i], d->lo, d->hi);
    }
}
static __attribute__((noinline)) void pn_src(track_t *t, voice_t *v, uint32_t vi, uint32_t early, int32_t env, uint32_t fresh)
{
    uint32_t pi = PART_OF(t), i;
    const pn_t *c = &pn[pi];
    for (i = 0; i < c->nr; i++) {
        uint32_t s = c->r[i].s, k = c->r[i].k, e = s == MS_VEL || s == MS_KEY || s == MS_RAND;
        int16_t *y = &pn_x[pi][vi][k];
        int32_t x;
        if (e != early) {
            if (early && fresh)
                *y = 0;
            continue;
        }
        x = note_src(t, v, vi, s, env);
        if (!fresh && !((c->nw >> k) & 1u) && (MS_VOICE(s) || s == MS_SLEW))
            x = *y + clamp(x - *y, -MX_SLEW, MX_SLEW);
        *y = (int16_t)clamp(x, -32768, 32767);
    }
}
static __attribute__((noinline)) void lfn_run(track_t *t, voice_t *v, uint32_t vi, int32_t env, uint32_t l2on)
{
    const int16_t *p = t->p;
    const mod_win_t *mod = &MODW(t);
    const pn_t *c = &pn[PART_OF(t)];
    lfn_t *q = &lfn[PART_OF(t)][vi];
    uint32_t i, m, fresh = !v->env_out;
    int32_t x[2] = {0, 0}, y;
    for (i = 0; i < 2u; i++) {
        lfo_t l;
        if (!((c->lo >> i) & 1u) || (i && !l2on))
            continue;
        l.ph = q->ph[i], l.fade = q->fade[i], l.rnd = (uint32_t)q->sh[i] << 16 | 1u, l.prev = q->prev;
        lfo_tick(t, &l, i ? P_L2RATE : P_LRATE, i ? P_L2SYNC : P_LSYNC, i ? 2 : 3);
        q->ph[i] = l.ph, q->fade[i] = (int16_t)l.fade, q->sh[i] = (uint16_t)(l.rnd >> 16);
        x[i] = mulq15(l.val, l.fade);
        if (!i) {
            q->prev = l.prev;
            y = lfn_sh(q->sh[0]);
            q->shy = (int16_t)(fresh ? y : q->shy + clamp(y - q->shy, -MX_SLEW, MX_SLEW));
        }
    }
    for (i = 0; i < 2u; i++) {
        int32_t g = mod->on ? (i ? mod->ldep2 : mod->ldep) : 32767;
        if (!((c->lo >> i) & 1u))
            continue;
        y = g < 32767 ? mulq15(x[i], g) : x[i];
        for (m = c->dm[i]; m; m &= m - 1u) {
            uint32_t k = (uint32_t)__builtin_ctz(m), s = (uint32_t)p[MSLOT_ID(k)];
            g = s == MS_LFO ? x[0] : s == MS_LFO2 ? x[1] : note_src(t, v, vi, s, env);
            y = mulq15(y, mod_gain(MS_GAIN(p, s), g, MR_A(t, k)));
        }
        q->o[i] = (int16_t)(fresh ? y : q->o[i] + clamp(y - q->o[i], -MX_SLEW, MX_SLEW));
    }
    if (p[P_TWTYPE]) {
        y = c->lo & 1u ? (q->o[0] * DEPX(t, DX_F2L1)) >> 15 : 0;
        y += c->lo & 2u ? (q->o[1] * DEPX(t, DX_F2L2)) >> 15 : 0;
        for (m = c->f2l; m; m &= m - 1u) {
            uint32_t k = (uint32_t)__builtin_ctz(m);
            y += (note_src(t, v, vi, (uint32_t)p[MSLOT_ID(k)], env) * MR_A(t, k)) >> 7;
        }
        q->f2 = y;
    }
}
static __attribute__((noinline)) void pn_in(track_t *t, voice_t *v, uint32_t vi)
{
    const pn_t *c = &pn[PART_OF(t)];
    uint32_t fl = c->fl;
    pn_src(t, v, vi, 1, 0, !v->env_out);
    pn_write(t, vi, t->p, fl & PNF_ENVS ? ~(uint32_t)c->dl : ~0u);
    if (fl & PNF_E1T)
        esync_coef(t);
    if (fl & PNF_E2T)
        esync2_coef(t);
}
static __attribute__((noinline)) void pn_res_part(track_t *t, const voice_t *v, uint32_t vi, vmod_t *m)
{
    int16_t *q = pn_res[PART_OF(t)][vi];
    int32_t r0 = DEPX(t, DX_RES0), r = DEPX(t, DX_RES);
    if (v->uft && q[1] != r0) {
        r0 = q[1];
        r = r0 + clamp(r - r0, -DEP_SLEW, DEP_SLEW);
    }
    q[0] = (int16_t)r0;
    q[1] = (int16_t)r;
    uf_damp(m, r, r0);
}
static __attribute__((noinline)) void pn_env(track_t *t, voice_t *v, uint32_t vi, int32_t env)
{
    uint32_t pi = PART_OF(t), fresh = !v->env_out, i;
    const pn_t *c = &pn[pi];
    if (c->fl & PNF_ENVS) {
        pn_src(t, v, vi, 0, env, fresh);
        pn_write(t, vi, t->p, c->dl | c->dv);
    }
    if (c->fl & PNF_RES) {
        int16_t *q = pn_res[pi][vi];
        int32_t tg = 0, was = q[1];
        for (i = 0; i < c->nr; i++) {
            const pn_dst_t *d = &c->d[c->r[i].j];
            if (d->id == P_FREEB)
                tg += (pn_o(&c->r[i], pn_x[pi][vi][c->r[i].k]) * (d->hi - d->lo)) >> 7;
        }
        for (i = 0; i < c->nd; i++)
            if (c->d[i].id == P_FREEB)
                tg += c->d[i].base * 256;
        tg = clamp(tg, 0, 127 * 256);
        q[0] = (int16_t)(fresh ? tg : was);
        q[1] = (int16_t)(fresh ? tg : was + clamp(tg - was, -DEP_SLEW, DEP_SLEW));
    }
}
static int32_t lvl_of(int32_t trim, int32_t level);
static int pnv_sat(const track_t *t);
static int16_t pn_g[NLIVE][NVOICE] __attribute__((section(".pool")));
static __attribute__((noinline)) int32_t pn_gain(const track_t *t, uint32_t vi, uint32_t fresh)
{
    const pn_t *c = &pn[PART_OF(t)];
    int16_t *y = &pn_g[PART_OF(t)][vi];
    uint32_t i;
    for (i = 0; i < c->nd; i++)
        if (c->d[i].id == P_TRIM) {
            int32_t r = lvl_of(c->d[i].pv, t->p[P_LEVEL]), g = lvl_of(t->p[P_TRIM], t->p[P_LEVEL]);
            g = r <= 0 ? 0 : g >= r ? 32767 : (int32_t)(((uint32_t)g << 15) / (uint32_t)r);
            r = g - *y;
            *y = (int16_t)(fresh || (r > -4 && r < 4) ? g : *y + r / 4);
            return *y;
        }
    return 32767;
}
static __attribute__((noinline)) int32_t pn_e2flt(const track_t *t)
{
    const pn_t *c = &pn[PART_OF(t)];
    uint32_t i;
    for (i = 0; i < c->nd; i++)
        if (c->d[i].id == P_E2FLT)
            return (DEP_AMT(t->p[P_E2FLT]) - DEP_AMT(c->d[i].pv)) * 256;
    return 0;
}
static __attribute__((noinline)) void pn_out(track_t *t)
{
    const pn_t *c = &pn[PART_OF(t)];
    uint32_t i, fade = t->xf_on && t->xf;
    for (i = 0; i < c->nd; i++)
        if (!(fade && PN_ENG(c->d[i].id)))
            t->p[c->d[i].id] = c->d[i].pv;
}
static __attribute__((noinline)) int32_t pn_dif(const track_t *t, uint32_t id)
{
    const pn_t *c = &pn[PART_OF(t)];
    uint32_t i;
    for (i = 0; i < c->nd; i++)
        if (c->d[i].id == id)
            return t->p[id] - c->d[i].pv;
    return 0;
}
#define DIST_OFF (-0x7FFFFFFF)
#define DIST_SLEW 384
typedef struct {
    int16_t g[4];
    int16_t w0, w1;
    int32_t st[3];
} pnv_t;
static pnv_t pnv[NLIVE][NVOICE] __attribute__((section(".pool")));
enum { PNO_PAN = 1, PNO_SAT = 2 };
typedef struct {
    int32_t s0, s, pan, f;
    int32_t glm, grm, gld, grd, det;
    uint8_t on, was, sp, mv;
} pnp_t;
static pnp_t pnp[NLIVE] __attribute__((section(".pool")));
static void pnv_at(const pnp_t *q, int32_t x, int32_t *u, int32_t *w)
{
    int32_t gl, gr;
    x = clamp(x, -64 * 256, 63 * 256);
    gl = 4096 - (x > 0 ? x >> 2 : 0), gr = 4096 + (x < 0 ? x >> 2 : 0);
    *u = ((gl * q->grd - gr * q->gld) * 64) / q->det;
    *w = ((gr * q->glm - gl * q->grm) * 64) / q->det;
}
static __attribute__((noinline)) void pnv_open(track_t *t, int32_t s, int32_t pan, uint32_t sp)
{
    uint32_t pi = PART_OF(t), i, fl = pn[pi].fl;
    pnp_t *q = &pnp[pi];
    uint32_t mv = (fl & PNF_PAN) || s != q->s0, on = sp && s > 0 && (mv | q->mv) ? PNO_PAN : 0u;
    q->mv = (uint8_t)mv;
    if (fl & PNF_SAT)
        on |= PNO_SAT;
    else if (q->on & PNO_SAT)
        for (i = 0; i < NVOICE; i++)
            on |= t->v[i].active && pnv[pi][i].w1 ? PNO_SAT : 0u;
    q->was = q->on;
    q->on = (uint8_t)on;
    q->f = 4096;
    if (on & PNO_PAN) {
        int32_t a = clamp(pan - s, -64 * 256, 63 * 256), b = clamp(pan + s, -64 * 256, 63 * 256), u0, u1, w;
        int32_t la = 4096 - (a > 0 ? a >> 2 : 0), ra = 4096 + (a < 0 ? a >> 2 : 0), lb = 4096 - (b > 0 ? b >> 2 : 0), rb = 4096 + (b < 0 ? b >> 2 : 0);
        q->s = s, q->pan = pan;
        q->glm = (la + lb) >> 1, q->grm = (ra + rb) >> 1, q->gld = (la - lb) >> 1, q->grd = (ra - rb) >> 1;
        q->det = (q->glm * q->grd - q->gld * q->grm) / 64;
        if (!q->det)
            q->on &= (uint8_t)~PNO_PAN;
        else if (s != q->s0) {
            pnv_at(q, pan - q->s0, &u0, &w);
            pnv_at(q, pan + q->s0, &u1, &w);
            q->f = clamp((8192 * 4096) / clamp(u0 + u1, 4096, 32767), 1024, 8192);
        }
    }
}
static __attribute__((noinline)) void pnv_ctl(track_t *t, voice_t *v, uint32_t vi)
{
    uint32_t pi = PART_OF(t), fresh = v->chn == VCH_FRESH;
    pnp_t *q = &pnp[pi];
    pnv_t *y = &pnv[pi][vi];
    if (q->on & PNO_PAN) {
        int32_t o = (v->side ? q->s0 : -q->s0), d = pn[pi].fl & PNF_PAN ? pn_dif(t, P_PAN) * 256 : 0, u = 4096, w = v->side ? -4096 : 4096;
        o = clamp(o + d, -q->s, q->s);
        if (o == q->s)
            w = -4096;
        else if (o == -q->s)
            w = 4096;
        else
            pnv_at(q, clamp(q->pan + o, clamp(q->pan - q->s, -64 * 256, 63 * 256), clamp(q->pan + q->s, -64 * 256, 63 * 256)), &u, &w);
        if (!(q->was & PNO_PAN)) {
            y->g[2] = q->sp && !v->side ? 4096 : 0;
            y->g[3] = (int16_t)(4096 - y->g[2]);
        }
        y->g[0] = y->g[2], y->g[1] = y->g[3];
        y->g[2] = (int16_t)(((u + w) * q->f) >> 13);
        y->g[3] = (int16_t)(((u - w) * q->f) >> 13);
        if (fresh)
            y->g[0] = y->g[2], y->g[1] = y->g[3];
    }
    if (q->on & PNO_SAT) {
        int32_t tg = (pn[pi].fl & PNF_SAT) && pnv_sat(t) ? t->p[P_DIST] * 256 : 0, x, d;
        if (!(q->was & PNO_SAT) || fresh)
            y->w1 = 0, y->st[0] = DIST_OFF;
        x = fresh ? tg : y->w1;
        d = tg - x;
        y->w0 = (int16_t)x;
        y->w1 = (int16_t)(d > -16 && d < 16 ? tg : x + clamp(d >> 2, -DIST_SLEW, DIST_SLEW));
    }
}
typedef struct {
    _Alignas(4) int16_t w[__builtin_offsetof(track_t, p) / 2u % 2u + EXT_P_LEN];
} pn_copy_t;
#define PN_P(q) (&(q)->w[__builtin_offsetof(track_t, p) / 2u % 2u])
_Static_assert(_Alignof(track_t) >= 4, "pernote.c: where t->p lies against a word");

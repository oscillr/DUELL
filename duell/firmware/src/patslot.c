/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define PS_PER_OBJ 11u
#define PS_NOBJ ((PS_SLOTS + PS_PER_OBJ - 1u) / PS_PER_OBJ)
#define PS_OBJ_MAX 3584u
#define PS_HDR 8u
#define PS_MAGIC 0x33535450u
#define PS_NAME 12u
#define PS_STEP 9u
#define PS_REC_MAX (2u + 1u + 4u + 1u + PS_NAME + 1u + NSTEP * PS_STEP)
#define PS_F_CHANGED 1u
#define PS_F_QNT 2u
#if FELUCCA_FLASH
_Static_assert(PS_OBJ_MAX == ST_PAYLOAD_END - ST_PAYLOAD_OFF, "a pattern object leaves its sector's tail (0xF00..) erased");
#endif
_Static_assert(PS_NOBJ == 3u && (PS_NOBJ - 1u) * PS_PER_OBJ < PS_SLOTS, "32 slots in 3 objects: 11, 11 and 10");
_Static_assert(NPATTERNS == PS_SLOTS, "the default patterns are the content of the pattern slots, one each");
static uint8_t ps_bank[PS_NOBJ][PS_OBJ_MAX] __attribute__((aligned(4), section(".pool")));
static uint16_t ps_at[PS_SLOTS];
static uint8_t ps_dirty;
static uint8_t ps_booted;
static void ps_boot(void);

static uint32_t ps_nslot(uint32_t o) { return PS_SLOTS - o * PS_PER_OBJ > PS_PER_OBJ ? PS_PER_OBJ : PS_SLOTS - o * PS_PER_OBJ; }
static uint32_t ps_used_len(uint32_t o) { if (!ps_booted) ps_boot(); return (uint32_t)ps_bank[o][4] | (uint32_t)ps_bank[o][5] << 8; }
static void ps_set_used(uint32_t o, uint32_t n) { ps_bank[o][4] = (uint8_t)n; ps_bank[o][5] = (uint8_t)(n >> 8); }
static uint8_t *ps_rec(uint32_t k) { if (!ps_booted) ps_boot(); return &ps_bank[k / PS_PER_OBJ][ps_at[k]]; }
static uint32_t ps_rlen(const uint8_t *r) { return 2u + ((uint32_t)r[0] | (uint32_t)r[1] << 8); }

static void ps_pack_step(const step_t *s, uint8_t *b)
{
    uint32_t r = step_ratchet(s) - 1u, nd = (uint32_t)step_nudge(s) & 15u, j;
    for (j = 0; j < 4u; j++)
        b[j] = (uint8_t)((s->note[j] & 127u) | (nd >> j & 1u) << 7);
    b[4] = (uint8_t)((s->n > 4u ? 4u : s->n) | (s->time > ST_REST ? ST_REST : s->time) << 3 | (s->flags & 3u) << 5);
    b[5] = (uint8_t)((s->vel & 127u) | (r & 1u) << 7);
    b[6] = 0;
    b[7] = 0;
    b[8] = (uint8_t)((s->probability > 101u ? 0u : s->probability) | (r >> 1) << 7);
}
static int ps_unpack_step(const uint8_t *b, step_t *s)
{
    uint32_t nd = 0, j, r = (uint32_t)(b[5] >> 7) | (uint32_t)(b[8] >> 7) << 1;
    for (j = 0; j < 4u; j++) {
        nd |= (uint32_t)(b[j] >> 7) << j;
        s->note[j] = b[j] & 127u;
    }
    s->n = b[4] & 7u;
    s->time = (b[4] >> 3) & 3u;
    s->flags = (b[4] >> 5) & 3u;
    s->vel = b[5] & 127u;
    s->probability = b[8] & 127u;
    if ((b[4] & 128u) || s->n > 4u || s->time > ST_REST || s->probability > 101u)
        return 0;
    step_set_ratchet(s, r + 1u);
    step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
    return 1;
}

static uint32_t ps_cstep(uint8_t *d, const uint8_t *b)
{
    uint32_t n = b[4] & 7u, vel = b[5] & 127u, prob = b[8] & 127u, nd = 0, c = 0, j;
    uint32_t c0 = ((b[4] >> 3) & 3u) | (uint32_t)((b[4] >> 5) & 3u) << 2 | (uint32_t)((b[5] >> 7) | (b[8] >> 7) << 1) << 4;
    for (j = 0; j < 4u; j++) {
        nd |= (uint32_t)(b[j] >> 7) << j;
        if (b[j] & 127u)
            c = j + 1u;
    }
    if (!n && !c && !vel && !prob && !nd) {
        d[0] = (uint8_t)c0;
        return 1u;
    }
    if (n == 1u && c == 1u && !nd && !prob) {
        d[0] = (uint8_t)(c0 | 1u << 6);
        d[1] = b[0] & 127u;
        d[2] = (uint8_t)vel;
        return 3u;
    }
    d[0] = (uint8_t)(c0 | 2u << 6);
    d[1] = (uint8_t)(n | c << 3);
    d[2] = (uint8_t)vel;
    d[3] = (uint8_t)prob;
    d[4] = (uint8_t)nd;
    for (j = 0; j < c; j++)
        d[5u + j] = b[j] & 127u;
    return 5u + c;
}
static uint32_t ps_xstep(const uint8_t *s, const uint8_t *e, uint8_t *b)
{
    uint32_t c0, code, c, nd, j, len;
    if (s >= e)
        return 0;
    c0 = s[0];
    code = c0 >> 6;
    memset(b, 0, PS_STEP);
    b[4] = (uint8_t)((c0 & 3u) << 3 | (c0 >> 2 & 3u) << 5);
    b[5] = (uint8_t)((c0 >> 4 & 1u) << 7);
    b[8] = (uint8_t)((c0 >> 5 & 1u) << 7);
    if (code == 0u)
        return 1u;
    if (code == 1u) {
        if (e - s < 3 || s[1] > 127u || s[2] > 127u)
            return 0;
        b[0] = s[1];
        b[4] |= 1u;
        b[5] |= s[2];
        return 3u;
    }
    if (code != 2u || e - s < 5)
        return 0;
    c = s[1] >> 3;
    if ((s[1] & 7u) > 4u || c > 4u || (s[1] & 0xC0u) || s[2] > 127u || s[3] > 101u || s[4] > 15u)
        return 0;
    len = 5u + c;
    if ((uint32_t)(e - s) < len)
        return 0;
    nd = s[4];
    b[4] |= (uint8_t)(s[1] & 7u);
    b[5] |= s[2];
    b[8] |= s[3];
    for (j = 0; j < c; j++) {
        if (s[5u + j] > 127u)
            return 0;
        b[j] = s[5u + j];
    }
    for (j = 0; j < 4u; j++)
        b[j] |= (uint8_t)((nd >> j & 1u) << 7);
    return len;
}

typedef void (*ps_get_f)(const void *ctx, uint32_t i, uint8_t *b9);
static uint32_t ps_enc(uint8_t *d, uint32_t fl, uint32_t len, uint32_t div, uint32_t swing, uint32_t gate, const char *name,
                       ps_get_f get, const void *ctx)
{
    uint32_t i, nl = 0, at, last;
    uint8_t b[PS_STEP], cs[PS_STEP];
    while (name && nl < PS_NAME && name[nl])
        nl++;
    d[2] = (uint8_t)fl;
    d[3] = (uint8_t)len;
    d[4] = (uint8_t)div;
    d[5] = (uint8_t)swing;
    d[6] = (uint8_t)gate;
    d[7] = (uint8_t)nl;
    for (i = 0; i < nl; i++)
        d[8u + i] = (uint8_t)name[i];
    at = 8u + nl;
    for (i = 0, last = 0; i < NSTEP; i++) {
        get(ctx, i, b);
        if (ps_cstep(cs, b) != 1u || cs[0] != (uint8_t)ST_REST)
            last = i + 1u;
    }
    d[at++] = (uint8_t)last;
    for (i = 0; i < last; i++) {
        get(ctx, i, b);
        at += ps_cstep(d + at, b);
    }
    d[0] = (uint8_t)(at - 2u);
    d[1] = (uint8_t)((at - 2u) >> 8);
    return at;
}

static uint32_t ps_rec_ok(const uint8_t *r, const uint8_t *e)
{
    uint32_t n, nl, nst, i, k;
    const uint8_t *p, *end;
    uint8_t b[PS_STEP];
    step_t s;
    if (e - r < 9)
        return 0;
    n = ps_rlen(r);
    if ((uint32_t)(e - r) < n || n < 9u)
        return 0;
    end = r + n;
    nl = r[7];
    if (r[2] > 3u || r[3] < TP[P_SLEN].min || r[3] > TP[P_SLEN].max || r[4] > TP[P_SDIV].max || r[5] > TP[P_SSWING].max ||
        r[6] < TP[P_SGATE].min || r[6] > TP[P_SGATE].max || nl > PS_NAME || n < 9u + nl)
        return 0;
    for (i = 0; i < nl; i++)
        if (r[8u + i] < 32u || r[8u + i] > 126u)
            return 0;
    nst = r[8u + nl];
    if (nst > NSTEP)
        return 0;
    p = r + 9u + nl;
    for (i = 0; i < nst; i++) {
        if (!(k = ps_xstep(p, end, b)) || !ps_unpack_step(b, &s))
            return 0;
        p += k;
    }
    return p == end ? n : 0;
}

static void ps_index(uint32_t o)
{
    uint32_t i, at = PS_HDR;
    for (i = 0; i < ps_nslot(o); i++) {
        ps_at[o * PS_PER_OBJ + i] = (uint16_t)at;
        at += ps_rlen(&ps_bank[o][at]);
    }
}
static int ps_obj_ok(uint32_t o, const uint8_t *b, uint32_t len)
{
    uint32_t i, at = PS_HDR, n;
    if (len < PS_HDR || len > PS_OBJ_MAX || b[0] != 'P' || b[1] != 'T' || b[2] != 'S' || b[3] != '3' ||
        ((uint32_t)b[4] | (uint32_t)b[5] << 8) != len || b[6] != ps_nslot(o) || b[7] != PS_PER_OBJ)
        return 0;
    for (i = 0; i < b[6]; i++) {
        if (!(n = ps_rec_ok(b + at, b + len)))
            return 0;
        at += n;
    }
    return at == len;
}

static void ps_def_get(const void *ctx, uint32_t i, uint8_t *b9)
{
    uint32_t k = *(const uint32_t *)ctx;
    step_t s;
    if (i < NPAT_STEPS)
        pat_make_step(&s, PATTERNS[k].note[i], PATTERNS[k].flags[i]);
    else
        pat_make_step(&s, 0, 0);
    ps_pack_step(&s, b9);
}
static uint32_t ps_def_rec(uint8_t *d, uint32_t k)
{
    return ps_enc(d, TP[P_SQNT].def ? PS_F_QNT : 0u, PATTERNS[k].len, PATTERNS[k].div, (uint32_t)TP[P_SSWING].def,
                  (uint32_t)TP[P_SGATE].def, PATTERNS[k].name, ps_def_get, &k);
}

static void ps_touch(uint32_t o) { ps_dirty |= (uint8_t)(1u << o); }

static void ps_reset_obj(uint32_t o)
{
    uint8_t r[PS_REC_MAX];
    uint32_t i, at = PS_HDR;
    memset(ps_bank[o], 0, PS_OBJ_MAX);
    for (i = 0; i < ps_nslot(o); i++) {
        uint32_t n = ps_def_rec(r, o * PS_PER_OBJ + i);
        memcpy(&ps_bank[o][at], r, n);
        at += n;
    }
    ps_bank[o][0] = 'P'; ps_bank[o][1] = 'T'; ps_bank[o][2] = 'S'; ps_bank[o][3] = '3';
    ps_bank[o][6] = (uint8_t)ps_nslot(o);
    ps_bank[o][7] = PS_PER_OBJ;
    ps_set_used(o, at);
    ps_index(o);
    ps_touch(o);
}

static void ps_obj_check(uint32_t o, int len)
{
    if (len <= 0 || !ps_obj_ok(o, ps_bank[o], (uint32_t)len))
        ps_reset_obj(o);
    else
        ps_index(o);
}

static void ps_boot(void)
{
    uint32_t o;
    ps_dirty = 0;
    ps_booted = 1;
    for (o = 0; o < PS_NOBJ; o++) {
#if FELUCCA_FLASH
        ps_obj_check(o, flash_ok ? st_load(OBJ_PATSLOT0 + o, ps_bank[o], PS_OBJ_MAX) : -1);
#else
        ps_obj_check(o, -1);
#endif
    }
}

static int ps_changed(uint32_t k) { return k < PS_SLOTS && (ps_rec(k)[2] & PS_F_CHANGED); }
static uint32_t ps_len(uint32_t k) { return k < PS_SLOTS ? ps_rec(k)[3] : 0u; }
static void ps_name(uint32_t k, char *b)
{
    uint32_t i, n = k < PS_SLOTS ? ps_rec(k)[7] : 0u;
    for (i = 0; i < n; i++)
        b[i] = (char)ps_rec(k)[8u + i];
    b[i] = 0;
}

static int ps_splice(uint32_t k, const uint8_t *r, uint32_t n)
{
    uint32_t o = k / PS_PER_OBJ, old = ps_rlen(ps_rec(k)), used = ps_used_len(o), at = ps_at[k];
    if (used - old + n > PS_OBJ_MAX)
        return 2;
    {
        uint8_t *b = ps_bank[o];
        uint32_t i, tail = used - at - old;
        if (n > old)
            for (i = tail; i-- > 0;)
                b[at + n + i] = b[at + old + i];
        else if (n < old)
            for (i = 0; i < tail; i++)
                b[at + n + i] = b[at + old + i];
    }
    memcpy(&ps_bank[o][at], r, n);
    ps_set_used(o, used - old + n);
    ps_index(o);
    ps_touch(o);
    return 0;
}

static void ps_trk_get(const void *ctx, uint32_t i, uint8_t *b9) { ps_pack_step(&((const track_t *)ctx)->step[i], b9); }

static int ps_save_trk(const track_t *t, uint32_t k, const char *name)
{
    uint8_t r[PS_REC_MAX];
    uint32_t n, i;
    char nm[PS_NAME + 1];
    if (k >= PS_SLOTS)
        return 1;
    for (i = 0; name && i < PS_NAME && name[i] >= 32 && name[i] < 127; i++)
        nm[i] = name[i];
    nm[i] = 0;
    n = ps_enc(r, PS_F_CHANGED | (t->p[P_SQNT] != 0 ? PS_F_QNT : 0u), (uint32_t)clamp(t->p[P_SLEN], TP[P_SLEN].min, TP[P_SLEN].max),
               (uint32_t)clamp(t->p[P_SDIV], TP[P_SDIV].min, TP[P_SDIV].max), (uint32_t)clamp(t->p[P_SSWING], TP[P_SSWING].min, TP[P_SSWING].max),
               (uint32_t)clamp(t->p[P_SGATE], TP[P_SGATE].min, TP[P_SGATE].max), nm, ps_trk_get, t);
    return ps_splice(k, r, n);
}

static int ps_load_trk(track_t *t, uint32_t k)
{
    const uint8_t *r, *p, *end;
    uint32_t i, nl, nst;
    uint8_t b[PS_STEP];
    if (k >= PS_SLOTS)
        return 1;
    r = ps_rec(k);
    nl = r[7];
    nst = r[8u + nl];
    p = r + 9u + nl;
    end = r + ps_rlen(r);
    for (i = 0; i < NSTEP; i++) {
        if (i < nst)
            p += ps_xstep(p, end, b);
        else {
            memset(b, 0, sizeof b);
            b[4] = (uint8_t)(ST_REST << 3);
        }
        ps_unpack_step(b, &t->step[i]);
    }
    t->p[P_SLEN] = r[3];
    t->p[P_SDIV] = r[4];
    t->p[P_SSWING] = r[5];
    t->p[P_SGATE] = r[6];
    t->p[P_SQNT] = (r[2] & PS_F_QNT) != 0;
    return 0;
}

static void ps_label(char *b, uint32_t k)
{
    b[0] = 'P';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

#if FELUCCA_FLASH
static int autosave_quiet(void);
static uint32_t ps_retry_ms;
static void ps_poll(void)
{
    uint32_t o;
    if (!ps_dirty || !flash_ok || (ps_retry_ms && (uint32_t)(fm1_ms - ps_retry_ms) < 1000u) || !autosave_quiet())
        return;
    for (o = 0; o < PS_NOBJ && !((ps_dirty >> o) & 1u); o++)
        ;
    if (o >= PS_NOBJ)
        return;
    if (st_save(OBJ_PATSLOT0 + o, ps_bank[o], ps_used_len(o)) == 0) {
        ps_dirty &= (uint8_t)~(1u << o);
        ps_retry_ms = 0;
    } else {
        ps_retry_ms = fm1_ms | 1u;
    }
}
#endif

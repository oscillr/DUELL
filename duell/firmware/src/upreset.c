/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define UP_PMAX 72u
#define UP_USED 0xA5u
#define UP_VER 6u
typedef struct {
    uint8_t used, ver, engine, np;
    char name[12];
    uint8_t packed[UP_PMAX * 2u];
    uint8_t note[16], flags[16];
    uint8_t xz[NX];
    uint8_t xb_n;
    xb_edit_t xb[XB_MAX];
} up_rec_t;
_Static_assert(sizeof(up_rec_t) == 192u + ((NX + 2u) & ~1u) + 4u * XB_MAX, "user preset record layout");
_Static_assert(P_COUNT <= UP_PMAX * 2u && P_COUNT < 128, "user preset record: P_COUNT");
#define UP_CAT_AT (UP_PMAX * 2u - 1u)
#define UP_MB_N 7u
#define UP_MB_AT (UP_CAT_AT - UP_MB_N)
_Static_assert(P_COUNT <= UP_MB_AT, "user preset record: P_COUNT leaves the morph block its room");
#define UP_SH_AT (UP_MB_AT - 2u)
_Static_assert(P_COUNT <= UP_SH_AT, "user preset record: P_COUNT leaves the shadow marker its room");
#include "category.c"
static uint32_t up_cat_of(const up_rec_t *r)
{
    uint32_t c = r->np <= UP_CAT_AT ? r->packed[UP_CAT_AT] : 0u;
    return c && c < CAT_N ? c : cat_of_engine(r->engine);
}
static void up_set_cat(up_rec_t *r, uint32_t c)
{
    if (c && c < CAT_N)
        r->packed[UP_CAT_AT] = (uint8_t)c;
}

static int up_valid(const up_rec_t *r)
{
    if (!(r->used == UP_USED && r->ver == UP_VER && r->engine < NENGINES && r->xb_n <= XB_MAX &&
          r->np >= 8u && r->np <= UP_PMAX * 2u && r->name[0])) return 0;
    for (uint32_t i = 0; i < r->np; i++) if (r->packed[i] > 191u) return 0;
    return 1;
}

static int16_t up_value(const up_rec_t *r, uint32_t k) { return (int16_t)r->packed[k] - 64; }
static int16_t up_xval(const up_rec_t *r, uint32_t k) { return (int16_t)(r->xz[k] ^ xb_def(k)) - 64; }
static void up_set_xval(up_rec_t *r, uint32_t k, int16_t v) { r->xz[k] = (uint8_t)(((v < -64 ? -64 : v > 127 ? 127 : v) + 64) ^ xb_def(k)); }
static void up_set_value(up_rec_t *r, uint32_t k, int16_t v) { r->packed[k] = (uint8_t)(v + 64); }
static void up_pat_norm(uint8_t *note, uint8_t *flags);

static int32_t up_def(uint32_t eng, uint32_t id)
{
    if (id == P_LEVEL)
        return 104;
    return id == P_LTRIG || id == P_L2TRIG || id == P_DKCRV || id == P_FREEA || id == P_FREED || id == P_KTRK || id == P_DKSRC ? 0 : param_desc_of(eng, id)->def;
}

static int up_name_ok(const uint8_t *s, uint32_t n)
{
    uint32_t i;
    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 32u || s[i] > 126u)
            return 0;
    return 1;
}

static void up_pat_norm(uint8_t *note, uint8_t *flags)
{
    *note &= 127u;
    if (*flags & 4u) {
        *note = 0;
        *flags = 4;
    } else {
        *flags = *note ? (uint8_t)(*flags & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0u;
    }
}

static void up_pat_from(up_rec_t *r, const step_t *st)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        r->note[i] = st[i].time == ST_NOTE && st[i].n ? st[i].note[0] : 0u;
        r->flags[i] = st[i].time == ST_TIE ? 4u : (uint8_t)(st[i].flags & ~SF_NUDGE);
        up_pat_norm(&r->note[i], &r->flags[i]);
    }
}

static int up_pat_empty(const up_rec_t *r)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (r->note[i])
            return 0;
    return 1;
}

static int up_parse(const uint8_t *a, uint32_t na, up_rec_t *r, uint32_t *slot)
{
    uint32_t i, n, k, end;
    if (na < 3u)
        return 1;
    *slot = a[0];
    for (n = 0; 2u + n < na && a[2 + n]; n++)
        ;
    k = 3u + n;
    end = k + 2u * P_COUNT + 32u;
    if (a[0] >= UP_SLOTS || a[1] >= NENGINES || 2u + n >= na || !up_name_ok(a + 2, n) ||
        (na != end && ((na != end + 17u && na != end + 18u) || a[end] != 0u)) || (na == end + 18u && a[end + 17u] >= CAT_N))
        return 1;
    up_rec_t staged, *target = r;
    r = &staged;
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->engine = a[1];
    r->np = P_COUNT;
    for (i = 0; i < n; i++)
        r->name[i] = (char)a[2 + i];
    for (i = 0; i < P_COUNT; i++, k += 2u)
        {
            int32_t value = (int32_t)((a[k] & 127u) | (a[k + 1] & 127u) << 7) - 8192;
            if (value < -64 || value > 127) return 1;
            if (i == P_VOICE && voice_old(value)) {
                value = V_MONO;
                up_set_xval(r, X_UNI, UNI_5X);
            }
            up_set_value(r, i, (int16_t)value);
        }
    for (i = 0; i < 16u; i++, k += 2u) {
        r->note[i] = a[k];
        r->flags[i] = a[k + 1];
        up_pat_norm(&r->note[i], &r->flags[i]);
    }
    if (na == end + 18u)
        up_set_cat(r, a[end + 17u]);
    *target = *r;
    return 0;
}

#ifndef UP_HOST
#include "eng_conv.c"
static void up_values(const up_rec_t *r, int16_t *v)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)param_fit(param_desc_of(r->engine, i), up_value(r, i));
}

#define PT_NCH 22u
#define PT_HDR 4u
#define PT_MAGIC 0x5450u
#define PT_FIX 20u
#define PT_VER 4u
#define PT_NONE 0xFFFFu
#define PT_NOCH 0xFFu
#define PT_FULL 4
#define PT_NEW 0x80u
#define PT_ENG(p) ((uint32_t)(p)[5] & 0x7Fu)
#define PTF_PAT 1u
#define PTF_TR 2u
#define PTF_FM6 4u
#define PTF_MB 8u
#define PTF_DR 16u
#define PTF_AK 32u
#define PTF_CB 128u
#define PTF_RC 64u
#define PTF_ALL (PTF_RC | PTF_PAT | PTF_TR | PTF_FM6 | PTF_MB | PTF_DR | PTF_AK | PTF_CB)
#define UPF_PK 112u
#define UPF_PT 107u
#define AK_MAX 190u
#define AK_NS 16u
#define PS_STEP_N 9u
#define AK_STEP_N 7u
#define AK_VMAX 9u
#define PT_VMAX_SEQ 134u
#define PT_VMAX 142u
#define AK_WORST (2u + 1u + 2u + AK_VMAX + 2u + AK_STEP_N * AK_NS)
#define PT_W_SEQ (PT_FIX + PT_VMAX_SEQ + MBV_MAX + UPF_PT + AK_WORST)
#define PT_W_PLAIN (PT_FIX + PT_VMAX + MBV_MAX + 32u + UPF_PT)
#define PT_WORST (PT_W_SEQ > PT_W_PLAIN ? PT_W_SEQ : PT_W_PLAIN)
#define PT_WORST_16 580u
#define PT_K ((PT_CAP - PT_HDR) / PT_WORST)
#define PT_MAX (PT_NCH * PT_K)
#if FELUCCA_FLASH
_Static_assert(PT_CAP + ST_PAYLOAD_OFF == ST_PAYLOAD_END && PT_CAP <= ST_PAYLOAD_MAX, "a patch chunk is one storage object whose payload ends at 0xF00");
#endif
_Static_assert(PT_WORST >= PT_WORST_16 && PT_K == 6u && PT_WORST * PT_K + PT_HDR <= PT_CAP && PT_MAX >= UP_SLOTS && AK_WORST <= AK_MAX, "the store's limit: 6 records of the worst size fit a chunk, and PT_MAX is at least the slot count (all 128 always fit)");
_Static_assert(PT_NCH == 22u, "pt_obj, the erase list (erase_data.c), the backup (editor_backup.c)");
_Static_assert(PT_FIX + PT_VMAX + MBV_MAX + 32u + UPF_PT + AK_MAX <= 768u, "pt_enc holds a record");
typedef struct {
    uint16_t off, len;
    uint8_t ch, rev;
    uint8_t eng, cat;
    char name[12];
} pt_ent_t;
static pt_ent_t pt_dir[UP_SLOTS] __attribute__((section(".pool")));
static uint16_t pt_len[PT_NCH] __attribute__((section(".pool")));
static uint8_t pt_n[PT_NCH] __attribute__((section(".pool")));
static int8_t pt_cur[PT_NCH] __attribute__((section(".pool")));
#if !FELUCCA_FLASH
static uint8_t pt_ram[PT_NCH][PT_CAP];
static uint16_t pt_ramlen[PT_NCH];
#endif
static uint8_t pt_enc[768] SCRATCH_BSS;
static const uint8_t *up_ak_in;
static const uint8_t *up_pk_in;

static void upf_pk_get(const uint8_t *d, uint8_t *pk)
{
    uint32_t i, acc = 0, n = 0, o = 0;
    for (i = 0; i < FM6_PACKED; i++) {
        while (n < 7u) {
            acc |= (uint32_t)d[o++] << n;
            n += 8u;
        }
        pk[i] = (uint8_t)(acc & 127u);
        acc >>= 7;
        n -= 7u;
    }
}
static void upf_pk_put(const uint8_t *pk, uint8_t *d)
{
    uint32_t i, acc = 0, n = 0, o = 0;
    memset(d, 0, UPF_PK);
    for (i = 0; i < FM6_PACKED; i++) {
        acc |= (uint32_t)(pk[i] & 127u) << n;
        n += 7u;
        while (n >= 8u) {
            d[o++] = (uint8_t)acc;
            acc >>= 8;
            n -= 8u;
        }
    }
}

static uint32_t upf_pt_bits(uint32_t i)
{
    if (i < 102u) {
        i %= 17u;
        return i == 11u ? 4u : i == 13u ? 5u : i == 15u ? 6u : 7u;
    }
    return i == 110u ? 5u : i == 111u ? 4u : i == 117u ? 6u : 7u;
}
static void upf_pt_get(const uint8_t *d, uint8_t *pk)
{
    uint32_t i, at = 0;
    for (i = 0; i < FM6_PACKED; i++)
        pk[i] = (uint8_t)bs_get(d, &at, upf_pt_bits(i));
}
static void upf_pt_put(const uint8_t *pk, uint8_t *d)
{
    uint32_t i, at = 0;
    memset(d, 0, UPF_PT);
    for (i = 0; i < FM6_PACKED; i++)
        bs_put(d, &at, pk[i], upf_pt_bits(i));
}

static uint32_t pt_rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static void pt_defs(uint32_t eng, int16_t *v)
{
    uint32_t i;
    memset(v, 0, EXT_P_LEN * sizeof *v);
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)up_def(eng, i);
    for (i = 0; i < NX; i++)
        v[XW_BASE + i] = (int16_t)((int32_t)xb_def(i) - 64);
}
static uint32_t pt_layout_x(const uint8_t *p, uint32_t *xbo, uint32_t *mb, uint32_t *pr, uint32_t *pat, uint32_t *fm, uint32_t *ak)
{
    uint32_t f = p[4], o = PT_FIX, rl = pt_rd16(p), n, c;
    *xbo = *pr = o;
    *mb = *pat = *fm = *ak = o;
    if (o > rl || PT_ENG(p) >= NENGINES || !(n = wl_size(p + o, rl - o, PT_ENG(p), WL_PATCH, &c)))
        return o + (1u << 16);
    o += n;
    *mb = o;
    if (f & PTF_MB) {
        n = o < rl ? morph_bv_size(p + o, rl - o, PT_ENG(p)) : 0u;
        if (!n)
            return o + (1u << 16);
        o += n;
    }
    *pat = o;
    o += f & PTF_PAT ? 32u : 0u;
    *fm = o;
    o += f & PTF_FM6 ? UPF_PT : 0u;
    *ak = o;
    if (f & PTF_AK) {
        if (o + 2u > rl)
            return o + (1u << 16);
        o += 2u + pt_rd16(p + o);
    }
    return o;
}
static uint32_t pt_layout(const uint8_t *p, uint32_t *xbo, uint32_t *mb, uint32_t *pr, uint32_t *pat, uint32_t *fm)
{
    uint32_t ak;
    return pt_layout_x(p, xbo, mb, pr, pat, fm, &ak);
}
static uint32_t pt_conv(const uint8_t *p, uint8_t *o);
static int pt_rec_ok(const uint8_t *p, uint32_t rl)
{
    uint32_t a, b, c, d, e, n;
    if (rl <= PT_FIX || rl > PT_WORST || pt_rd16(p) != rl || p[2] >= UP_SLOTS || PT_ENG(p) >= NENGINES || (p[4] & ~PTF_ALL) || !(p[4] & PTF_CB) || !p[7])
        return 0;
    if (!(p[5] & PT_NEW))
        return pt_conv(p, 0) != 0u;
    if (!(p[4] & PTF_TR) || PT_ENG(p) == ENGI_TRIO || pt_layout(p, &a, &b, &c, &d, &e) != rl)
        return 0;
    return wl_size(p + c, rl - c, PT_ENG(p), WL_PATCH, &n) && n == p[19];
}
static uint32_t ak_grp(uint32_t id);
static int pt_limits_ok(void)
{
    uint32_t e, w, all, seq, ak;
    for (e = 0; e < NENGINES; e++) {
        for (w = 0, all = seq = 0, ak = 2u; w < EXT_P_LEN; w++) {
            uint32_t b;
            if (!wl_has(e, w, WL_PATCH))
                continue;
            b = wv_bits(e, w);
            all += b;
            if (w < P_COUNT && ak_grp(w))
                ak += b;
            else
                seq += b;
        }
        w = wl_len(e, WL_PATCH);
        if (w + (all + 7u) / 8u > PT_VMAX || w + (seq + 7u) / 8u > PT_VMAX_SEQ || (ak + 7u) / 8u > AK_VMAX)
            return 0;
    }
    return morph_bv_limits_ok();
}
#if FELUCCA_FLASH
static uint32_t pt_obj(uint32_t c) { return c < 6u ? OBJ_PATCH0 + c : OBJ_PATCHX0 + (c - 6u); }
#else
static uint32_t pt_obj(uint32_t c) { return c; }
#endif
static int pt_ld(uint32_t c, uint8_t *dst)
{
#if FELUCCA_FLASH
    st_hdr_t h;
    int cur;
    pt_cur[c] = -1;
    if (!flash_ok || (cur = st_current(pt_obj(c), &h)) < 0 || h.len > PT_CAP)
        return -1;
    pt_cur[c] = (int8_t)cur;
    memcpy(dst, st_buf, h.len);
    return (int)h.len;
#else
    if (!pt_ramlen[c])
        return -1;
    memcpy(dst, pt_ram[c], pt_ramlen[c]);
    return (int)pt_ramlen[c];
#endif
}
static int pt_rd(uint32_t c, uint32_t off, uint32_t n, uint8_t *dst)
{
#if FELUCCA_FLASH
    if (!flash_ok || pt_cur[c] < 0 || off + n > PT_CAP)
        return -1;
    return st_read(st_sector(pt_obj(c), (uint32_t)pt_cur[c]) + ST_PAYLOAD_OFF + off, dst, n);
#else
    if (off + n > pt_ramlen[c])
        return -1;
    memcpy(dst, pt_ram[c] + off, n);
    return 0;
#endif
}
static int pt_sv(uint32_t c, const uint8_t *img, uint32_t len)
{
#if FELUCCA_FLASH
    int to = pt_cur[c] == 0 ? 1 : 0;
    if (!flash_ok || len > PT_CAP || st_save_to(pt_obj(c), img, len, to))
        return 2;
    pt_cur[c] = (int8_t)to;
    return 0;
#else
    memcpy(pt_ram[c], img, len);
    pt_ramlen[c] = (uint16_t)len;
    return 3;
#endif
}

static uint32_t pt_rgen __attribute__((section(".pool")));
static void pt_dir_chunk_out(uint32_t c)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (pt_dir[k].ch == c)
            pt_dir[k].ch = PT_NOCH;
}
static void pt_tally(void)
{
    uint32_t k, c;
    for (c = 0; c < PT_NCH; c++)
        pt_len[c] = pt_n[c] = 0;
    for (k = 0; k < UP_SLOTS; k++)
        if (pt_dir[k].ch != PT_NOCH) {
            pt_n[pt_dir[k].ch]++;
            pt_len[pt_dir[k].ch] = (uint16_t)(pt_len[pt_dir[k].ch] + pt_dir[k].len);
        }
    for (c = 0; c < PT_NCH; c++)
        if (pt_n[c])
            pt_len[c] = (uint16_t)(pt_len[c] + PT_HDR);
    pt_rgen++;
}
static void pt_scan_img(uint32_t c, const uint8_t *img, uint32_t len)
{
    uint32_t off;
    if (len < PT_HDR || pt_rd16(img) != PT_MAGIC || img[2] != PT_VER)
        return;
    for (off = PT_HDR; off + PT_FIX <= len;) {
        const uint8_t *p = img + off;
        uint32_t rl = pt_rd16(p);
        pt_ent_t *e;
        if (rl < PT_FIX || off + rl > len)
            break;
        if (pt_rec_ok(p, rl)) {
            e = &pt_dir[p[2]];
            if (e->ch == PT_NOCH || (uint8_t)(p[3] - e->rev) - 1u < 127u) {
                e->off = (uint16_t)off;
                e->len = (uint16_t)rl;
                e->ch = (uint8_t)c;
                e->rev = p[3];
                e->eng = (uint8_t)(PT_ENG(p) == ENGI_TRIO ? ENGI_ANALOG : PT_ENG(p));
                e->cat = p[6];
                memcpy(e->name, p + 7, 12);
            }
        }
        off += rl;
    }
}
static void pt_scan_all(void)
{
    uint32_t c, k;
    proj_wire_gen++;
    for (k = 0; k < UP_SLOTS; k++)
        pt_dir[k].ch = PT_NOCH;
    for (c = 0; c < PT_NCH; c++) {
        int n = pt_ld(c, pt_work);
        if (n > 0)
            pt_scan_img(c, pt_work, (uint32_t)n);
    }
    pt_tally();
}
static int up_used(uint32_t k) { return k < UP_SLOTS && pt_dir[k].ch != PT_NOCH; }
static uint8_t pt_rbuf[4][(PT_WORST + 3u) & ~3u] __attribute__((aligned(4), section(".bss.scr")));
static uint8_t pt_rslot[4] SCRATCH_BSS;
static uint32_t pt_rver[4] SCRATCH_BSS, pt_rn SCRATCH_BSS;
static const uint8_t *pt_raw(uint32_t k)
{
    const pt_ent_t *e;
    uint32_t i;
    if (!up_used(k))
        return 0;
    for (i = 0; i < 4u; i++)
        if (pt_rslot[i] == k && pt_rver[i] == pt_rgen)
            return pt_rbuf[i];
    e = &pt_dir[k];
    i = pt_rn++ & 3u;
    pt_rver[i] = 0;
    if (pt_rd(e->ch, e->off, e->len, pt_rbuf[i]) || pt_rd16(pt_rbuf[i]) != e->len || pt_rbuf[i][2] != k)
        return 0;
    if (!(pt_rbuf[i][5] & PT_NEW) && !pt_conv(pt_rbuf[i], pt_rbuf[i]))
        return 0;
    pt_rslot[i] = (uint8_t)k;
    pt_rver[i] = pt_rgen;
    return pt_rbuf[i];
}

#define AK_ARP 1u
#define AK_KEYS 2u
#define AK_SEQ 4u
static void ps_pack_step(const step_t *s, uint8_t *b);
static int ps_unpack_step(const uint8_t *b, step_t *s);
#define AK_NOSCALE P_COUNT
static const uint8_t AK_KEYID[3] = {AK_NOSCALE, P_CHRD, P_VOIC};
static const uint8_t AK_SEQID[5] = {P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_SQNT};
static uint32_t ak_id(uint32_t o)
{
    return o < 8u ? P_AMODE + o : o < 11u ? AK_KEYID[o - 8u] : AK_SEQID[o - 11u];
}
static uint32_t ak_bits(uint32_t eng, uint32_t id) { return id == AK_NOSCALE ? 2u : wv_bits(eng, id); }
static uint32_t ak_grp(uint32_t id)
{
    uint32_t i;
    if (id >= P_AMODE && id <= P_AORDER)
        return AK_ARP;
    for (i = 0; i < 3u; i++)
        if (id == AK_KEYID[i])
            return AK_KEYS;
    for (i = 0; i < 5u; i++)
        if (id == AK_SEQID[i])
            return AK_SEQ;
    return 0;
}
typedef struct {
    uint8_t g;
    int16_t arp[8], key[3], seq[5];
    step_t st[AK_NS];
} ak_t;
static int16_t *ak_slot(ak_t *a, uint32_t id)
{
    uint32_t i;
    if (id >= P_AMODE && id <= P_AORDER)
        return &a->arp[id - P_AMODE];
    for (i = 0; i < 3u; i++)
        if (id == AK_KEYID[i])
            return &a->key[i];
    for (i = 0; i < 5u; i++)
        if (id == AK_SEQID[i])
            return &a->seq[i];
    return 0;
}
static int ak_step_empty(const step_t *s)
{
    uint8_t a[PS_STEP_N], b[PS_STEP_N];
    step_t z;
    memset(&z, 0, sizeof z);
    step_clear(&z);
    ps_pack_step(s, a);
    ps_pack_step(&z, b);
    return !memcmp(a, b, sizeof a);
}
static int ak_dec(const uint8_t *c, uint32_t n, uint32_t eng, ak_t *a)
{
    uint32_t at, i, map, bm, nb = 0;
    if (n < 3u || (c[0] & ~7u) || !(c[0] & 7u))
        return 0;
    bm = (uint32_t)c[1] | (uint32_t)c[2] << 8;
    memset(a, 0, sizeof *a);
    a->g = c[0] & 7u;
    for (i = 0; i < 8u; i++)
        a->arp[i] = param_desc_of(eng, P_AMODE + i)->def;
    for (i = 0; i < 3u; i++)
        a->key[i] = param_desc_of(eng, AK_KEYID[i])->def;
    for (i = 0; i < 5u; i++)
        a->seq[i] = param_desc_of(eng, AK_SEQID[i])->def;
    for (i = 0; i < 16u; i++)
        if (bm >> i & 1u) {
            uint32_t id = ak_id(i);
            if (!(ak_grp(id) & a->g))
                return 0;
            nb += ak_bits(eng, id);
        }
    if (3u + (nb + 7u) / 8u > n)
        return 0;
    for (at = 24u, i = 0; i < 16u; i++)
        if (bm >> i & 1u) {
            uint32_t id = ak_id(i);
            uint32_t code = bs_get(c, &at, ak_bits(eng, id));
            if (id == AK_NOSCALE)
                a->arp[7] = (int16_t)(a->arp[7] | code << 1);
            else
                *ak_slot(a, id) = (int16_t)param_fit(param_desc_of(eng, id), wv_val(eng, id, code));
        }
    at = 3u + (nb + 7u) / 8u;
    if (a->g & AK_SEQ) {
        if (at + 2u > n)
            return 0;
        map = (uint32_t)c[at] | (uint32_t)c[at + 1u] << 8;
        at += 2u;
        for (i = 0; i < AK_NS; i++) {
            if (map >> i & 1u) {
                uint8_t q[PS_STEP_N];
                if (at + AK_STEP_N > n)
                    return 0;
                memcpy(q, c + at, 6u);
                q[6] = q[7] = 0;
                q[8] = c[at + 6u];
                if (!ps_unpack_step(q, &a->st[i]))
                    return 0;
                at += AK_STEP_N;
            } else
                step_clear(&a->st[i]);
        }
        if (a->seq[0] > 16)
            a->seq[0] = 16;
    }
    return at == n;
}
static uint32_t ak_build(const track_t *t, uint8_t *o)
{
    uint32_t eng = t->eng_req, g = AK_ARP | AK_KEYS, i, at, map = 0, bm = 0, j, bit;
    int32_t v;
    if (motion_base_value(t, P_AMODE) == AM_SEQ)
        g |= AK_SEQ;
    memset(o, 0, AK_MAX);
    for (bit = 40u, j = 0; j < 16u; j++) {
        i = ak_id(j);
        if (!(ak_grp(i) & g))
            continue;
        if (i == AK_NOSCALE) {
            if ((v = motion_base_value(t, P_AORDER) >> 1 & 3) != 0) {
                bm |= 1u << j;
                bs_put(o, &bit, (uint32_t)v, 2u);
            }
            continue;
        }
        v = motion_base_value(t, i);
        if (i == P_AORDER)
            v &= 1;
        if (i == P_SLEN && v > 16)
            v = 16;
        v = param_fit(param_desc_of(eng, i), v);
        if (v != param_desc_of(eng, i)->def) {
            bm |= 1u << j;
            bs_put(o, &bit, wv_code(eng, i, v), wv_bits(eng, i));
        }
    }
    o[2] = (uint8_t)g;
    o[3] = (uint8_t)bm;
    o[4] = (uint8_t)(bm >> 8);
    at = (bit + 7u) / 8u;
    if (g & AK_SEQ) {
        uint32_t m = at;
        at += 2u;
        for (i = 0; i < AK_NS; i++)
            if (!ak_step_empty(&t->step[i])) {
                uint8_t q[PS_STEP_N];
                map |= 1u << i;
                ps_pack_step(&t->step[i], q);
                memcpy(o + at, q, 6u);
                o[at + 6u] = q[8];
                at += AK_STEP_N;
            }
        o[m] = (uint8_t)map;
        o[m + 1u] = (uint8_t)(map >> 8);
    }
    o[0] = (uint8_t)(at - 2u);
    o[1] = (uint8_t)((at - 2u) >> 8);
    return at;
}
static const uint8_t *pt_ak_raw(uint32_t k)
{
    const uint8_t *p = pt_raw(k);
    uint32_t xbo, mb, pr, pat, fm, ak;
    if (!p || !(p[4] & PTF_AK))
        return 0;
    pt_layout_x(p, &xbo, &mb, &pr, &pat, &fm, &ak);
    return p + ak;
}
static int ak_get(uint32_t k, ak_t *a)
{
    const uint8_t *b = pt_ak_raw(k);
    return b && ak_dec(b + 2, pt_rd16(b), PT_ENG(pt_raw(k)), a);
}

static up_rec_t up_ring[2] __attribute__((section(".pool")));
static uint32_t up_ring_n;
static up_rec_t *up_rec(uint32_t k)
{
    up_rec_t *r = &up_ring[up_ring_n++ & 1u];
    const uint8_t *p = pt_raw(k);
    uint32_t xbo, mb, pr, pat, fm, i;
    memset(r, 0, sizeof *r);
    if (!p)
        return r;
    pt_layout(p, &xbo, &mb, &pr, &pat, &fm);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->engine = (uint8_t)PT_ENG(p);
    r->np = P_COUNT;
    memcpy(r->name, p + 7, 12);
    {
        int16_t v[EXT_P_LEN];
        pt_defs(r->engine, v);
        wl_get(p + pr, r->engine, WL_PATCH, v, 0);
        for (i = 0; i < P_COUNT; i++)
            up_set_value(r, i, v[i]);
        for (i = 0; i < NX; i++)
            up_set_xval(r, i, v[XW_BASE + i]);
    }
    if (!(p[4] & PTF_DR))
        up_set_xval(r, X_DRIFT, 0);
    if (!(p[4] & PTF_RC)) {
        up_set_value(r, P_FREEB, (int16_t)res_new(up_value(r, P_FREEB), res_law1(up_value(r, P_FREED))));
        up_set_value(r, P_RES2, (int16_t)res_new(up_value(r, P_RES2), res_law2(up_value(r, P_TWTYPE))));
    }
    r->packed[UP_CAT_AT] = p[6];
    if (p[4] & PTF_PAT) {
        memcpy(r->note, p + pat, 16);
        memcpy(r->flags, p + pat + 16u, 16);
    }
    if (p[4] & PTF_AK) {
        ak_t a;
        if (ak_get(k, &a)) {
            for (i = 0; i < 8u; i++)
                if (a.g & AK_ARP)
                    up_set_value(r, P_AMODE + i, a.arp[i]);
            for (i = 1; i < 3u; i++)
                if (a.g & AK_KEYS)
                    up_set_value(r, AK_KEYID[i], a.key[i]);
            if (a.g & AK_SEQ) {
                for (i = 0; i < 5u; i++)
                    up_set_value(r, AK_SEQID[i], a.seq[i]);
                up_pat_from(r, a.st);
            }
        }
    }
    return r;
}
typedef struct { const uint8_t *bv, *pat, *pk, *ak; uint32_t bvn; } pt_part_t;
static uint32_t pt_pack(uint8_t *o, const uint8_t *h, const int16_t *v, const pt_part_t *q)
{
    int16_t d[EXT_P_LEN], s[EXT_P_LEN];
    uint8_t hd[PT_FIX];
    uint32_t eng = PT_ENG(h), gm = q->ak ? q->ak[2] & 7u : 0u, at = PT_FIX, w, n;
    memcpy(hd, h, PT_FIX);
    pt_defs(eng, d);
    for (w = 0; w < EXT_P_LEN; w++)
        s[w] = w < P_COUNT && (ak_grp(w) & gm) ? d[w] : v[w];
    memset(o, 0, PT_FIX + PT_VMAX);
    memcpy(o + 2, hd + 2, 17);
    o[4] = (uint8_t)((hd[4] & (PTF_CB | PTF_TR | PTF_DR | PTF_RC)) | (q->bv ? PTF_MB : 0u) | (q->pat ? PTF_PAT : 0u) | (q->pk ? PTF_FM6 : 0u) | (q->ak ? PTF_AK : 0u));
    o[5] = (uint8_t)(eng | PT_NEW);
    at += wl_put(o + at, eng, WL_PATCH, s, d, &n);
    o[19] = (uint8_t)n;
    if (q->bv) {
        memcpy(o + at, q->bv, q->bvn);
        at += q->bvn;
    }
    if (q->pat) {
        memcpy(o + at, q->pat, 32);
        at += 32u;
    }
    if (q->pk) {
        upf_pt_put(q->pk, o + at);
        at += UPF_PT;
    }
    if (q->ak) {
        n = 2u + pt_rd16(q->ak);
        memcpy(o + at, q->ak, n);
        at += n;
    }
    o[0] = (uint8_t)at;
    o[1] = (uint8_t)(at >> 8);
    return at;
}
static uint32_t pt_conv(const uint8_t *p, uint8_t *o)
{
    int16_t a[EXT_P_LEN], v[EXT_P_LEN];
    uint8_t h[PT_FIX], bv[MBV_MAX], pat[32], pk[FM6_PACKED], ak[AK_MAX];
    pt_part_t q = {0, 0, 0, 0, 0};
    uint32_t rl = pt_rd16(p), f = p[4], eng = p[5], at = PT_FIX, w, n;
    if (rl <= PT_FIX || rl > PT_WORST_16 || eng >= NENGINES)
        return 0;
    memcpy(h, p, PT_FIX);
    pt_defs(eng, a);
    if (ENGI_OLD(eng))
        for (w = 0; w < 8u; w++)
            a[P_E0 + w] = OE_OF(eng)[w].def;
    if (!(w = cv_get(p + at, rl - at, eng, a, 0, &n)) || n != p[19])
        return 0;
    at += w;
    if (!(f & PTF_TR))
        a[P_TRIM] = a[P_LEVEL];
    memcpy(v, a, sizeof v);
    h[4] |= PTF_TR;
    h[5] = (uint8_t)cv_vals(eng, v);
    if (f & PTF_MB) {
        if (at >= rl || !(w = cv_block(p + at, rl - at, eng, a, v, o ? bv : 0, &q.bvn)))
            return 0;
        at += w;
        q.bv = bv;
    }
    cv_shut(a, v, v, 0);
    w = at + (f & PTF_PAT ? 32u : 0u) + (f & PTF_FM6 ? UPF_PK : 0u);
    if (w > rl || (f & PTF_AK ? w + 2u > rl || w + 2u + pt_rd16(p + w) != rl || rl - w > AK_MAX || rl - w < 3u : w != rl))
        return 0;
    if (!o)
        return rl;
    mod_vel_row_p(v);
    if (f & PTF_PAT) {
        memcpy(pat, p + at, 32);
        q.pat = pat;
        at += 32u;
    }
    if (f & PTF_FM6) {
        upf_pk_get(p + at, pk);
        q.pk = pk;
    }
    if (f & PTF_AK) {
        memcpy(ak, p + w, rl - w);
        q.ak = ak;
    }
    return pt_pack(o, h, v, &q);
}
static const uint8_t *up_bv_in;
static uint32_t up_bv_n;
static uint32_t pt_encode(uint32_t k, uint32_t rev, const up_rec_t *r, const uint8_t *pk)
{
    uint8_t h[PT_FIX], pat[32];
    int16_t v[EXT_P_LEN];
    pt_part_t q = {0, 0, 0, 0, up_bv_n};
    uint32_t w;
    if (up_ak_in && pt_rd16(up_ak_in) && up_ak_in[2])
        q.ak = up_ak_in;
    if (!up_pat_empty(r) && !(q.ak && (q.ak[2] & AK_SEQ))) {
        memcpy(pat, r->note, 16);
        memcpy(pat + 16, r->flags, 16);
        q.pat = pat;
    }
    if (r->engine == ENGI_FM6)
        q.pk = pk;
    if (up_bv_in && up_bv_n && up_bv_n <= MBV_MAX && morph_bv_size(up_bv_in, up_bv_n, r->engine) == up_bv_n)
        q.bv = up_bv_in;
    memset(h, 0, sizeof h);
    h[2] = (uint8_t)k;
    h[3] = (uint8_t)rev;
    h[4] = PTF_CB | PTF_TR | PTF_DR | PTF_RC;
    h[5] = r->engine;
    h[6] = r->np <= UP_CAT_AT ? r->packed[UP_CAT_AT] : 0u;
    memcpy(h + 7, r->name, 12);
    pt_defs(r->engine, v);
    for (w = 0; w < P_COUNT && w < r->np; w++)
        v[w] = up_value(r, w);
    for (w = 0; w < NX; w++)
        v[XW_BASE + w] = up_xval(r, w);
    return pt_pack(pt_enc, h, v, &q);
}

static int pt_idle(void)
{
#if FELUCCA_FLASH
    return flash_ok ? 0 : 3;
#else
    return 3;
#endif
}
static int pt_room(uint32_t c, uint32_t n) { return (pt_len[c] ? pt_len[c] : PT_HDR) + n <= PT_CAP; }
static uint32_t pt_cnt(uint32_t c) { return pt_n[c]; }
static int pt_takes(uint32_t d, uint32_t n) { return pt_cnt(d) < PT_K && pt_room(d, n); }
static int pt_build(uint32_t c, uint32_t skip, uint32_t n)
{
    uint32_t off, w = PT_HDR;
    proj_wire_gen++;
    int len = pt_n[c] ? pt_ld(c, pt_work) : 0;
    if (len < 0 || (len > 0 && len < (int)PT_HDR))
        return -1;
    for (off = PT_HDR; (int)(off + PT_FIX) <= len;) {
        const uint8_t *p = pt_work + off;
        uint32_t rl = pt_rd16(p), i;
        if (rl < PT_FIX || off + rl > (uint32_t)len)
            break;
        if (p[2] < UP_SLOTS && p[2] != skip && pt_dir[p[2]].ch == c && pt_dir[p[2]].off == off) {
            for (i = 0; i < rl; i++)
                pt_work[w + i] = pt_work[off + i];
            w += rl;
        }
        off += rl;
    }
    pt_work[0] = (uint8_t)PT_MAGIC;
    pt_work[1] = (uint8_t)(PT_MAGIC >> 8);
    pt_work[2] = PT_VER;
    pt_work[3] = 0;
    if (w + n > PT_CAP)
        return -1;
    memcpy(pt_work + w, pt_enc, n);
    return (int)(w + n);
}
static int pt_write(uint32_t c, uint32_t skip, uint32_t n)
{
    int w = pt_build(c, skip, n), rc;
    if (w < 0)
        return 2;
    if ((rc = pt_sv(c, pt_work, (uint32_t)w)) == 2) {
        pt_scan_all();
        return 2;
    }
    pt_dir_chunk_out(c);
    pt_scan_img(c, pt_work, (uint32_t)w);
    pt_tally();
    return rc;
}
static uint32_t pt_next_rev(uint32_t k) { return pt_dir[k].ch != PT_NOCH ? (uint32_t)pt_dir[k].rev + 1u : 0u; }
static int pt_put_enc(uint32_t k, uint32_t n)
{
    uint32_t oc = PT_NCH, orl = 0, d;
    int rc;
    if (pt_dir[k].ch != PT_NOCH) {
        oc = pt_dir[k].ch;
        orl = pt_dir[k].len;
    }
    if (oc != PT_NCH && pt_len[oc] - orl + n <= PT_CAP)
        return pt_write(oc, k, n);
    for (d = 0; d < PT_NCH && (d == oc || !pt_takes(d, n)); d++)
        ;
    if (d == PT_NCH)
        return PT_FULL;
    rc = pt_write(d, UP_SLOTS, n);
    if (rc == 2 || oc == PT_NCH)
        return rc;
    pt_write(oc, k, 0);
    return rc;
}
static int pt_holds(uint32_t c, uint32_t k)
{
    uint32_t off, rl;
    int len;
    proj_wire_gen++;
    len = pt_ld(c, pt_work);
    for (off = PT_HDR; (int)(off + PT_FIX) <= len; off += rl) {
        rl = pt_rd16(pt_work + off);
        if (rl < PT_FIX || (int)(off + rl) > len)
            break;
        if (k == UP_SLOTS || pt_work[off + 2u] == k)
            return 1;
    }
    return 0;
}
static int pt_put(uint32_t k, const up_rec_t *r, const uint8_t *pk)
{
    if (!r) {
        uint32_t c;
        if (pt_dir[k].ch == PT_NOCH)
            return pt_idle();
        for (c = 0; c < PT_NCH; c++)
            if (c != pt_dir[k].ch && pt_holds(c, k) && pt_write(c, k, 0) == 2)
                return 2;
        return pt_write(pt_dir[k].ch, k, 0);
    }
    return pt_put_enc(k, pt_encode(k, pt_next_rev(k), r, pk));
}
static int up_put_raw(uint32_t k, const uint8_t *rec, uint32_t n)
{
    uint8_t *o = pt_enc;
    uint32_t i;
    int rc;
    if (k >= UP_SLOTS || n < PT_FIX || n > PT_WORST || n > sizeof pt_enc)
        return 1;
    memcpy(o, rec, n);
    o[2] = (uint8_t)k;
    o[3] = (uint8_t)pt_next_rev(k);
    if (!pt_rec_ok(o, n))
        return 1;
    for (i = 0; i < 12u && o[7u + i]; i++)
        ;
    if (!up_name_ok(o + 7, i))
        return 1;
    for (; i < 12u; i++)
        if (o[7u + i])
            return 1;
    if (!(o[5] & PT_NEW))
        n = pt_conv(o, o);
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 2;
    }
    rc = pt_put_enc(k, n);
    if (rc == 2 || rc == PT_FULL)
        return rc == PT_FULL ? 2 : rc;
    up_gen++;
    return rc;
}
static uint32_t up_raw_get(uint32_t k, uint8_t *out)
{
    const uint8_t *p = pt_raw(k);
    uint32_t n;
    if (!p)
        return 0;
    n = pt_rd16(p);
    if (n < PT_FIX || n > PT_WORST)
        return 0;
    memcpy(out, p, n);
    out[2] = 0;
    out[3] = 0;
    return n;
}

static int pt_wipe(uint32_t c)
{
    int rc;
    if (!pt_n[c] && !pt_holds(c, UP_SLOTS))
        return pt_idle();
    proj_wire_gen++;
    pt_work[0] = (uint8_t)PT_MAGIC;
    pt_work[1] = (uint8_t)(PT_MAGIC >> 8);
    pt_work[2] = PT_VER;
    pt_work[3] = 0;
    if ((rc = pt_sv(c, pt_work, PT_HDR)) == 2) {
        pt_scan_all();
        return 2;
    }
    pt_dir_chunk_out(c);
    pt_tally();
    return rc;
}

static uint32_t up_engine_raw(uint32_t k) { return up_used(k) ? pt_dir[k].eng : 0u; }
static void up_name(uint32_t k, char *b)
{
    uint32_t i;
    for (i = 0; up_used(k) && i < 12u && pt_dir[k].name[i]; i++)
        b[i] = pt_dir[k].name[i] >= 'a' && pt_dir[k].name[i] <= 'z' ? (char)(pt_dir[k].name[i] - 32) : pt_dir[k].name[i];
    b[i] = 0;
}
static uint32_t up_cat(uint32_t k)
{
    uint32_t c = up_used(k) ? pt_dir[k].cat : 0u;
    return c && c < CAT_N ? c : cat_of_engine(up_used(k) ? pt_dir[k].eng : 0u);
}

static int up_put(uint32_t k, const up_rec_t *r);
#include "up_fm6.c"
#include "fm6_vbank.c"
#include "patslot.c"
#include "wtab.c"

static void pt_boot(void)
{
    uint32_t c;
    for (c = 0; c < PT_NCH; c++)
        pt_cur[c] = -1;
    for (c = 0; c < 4u; c++)
        pt_rver[c] = pt_rslot[c] = 0;
    pt_rn = 0;
    pt_rgen = 0;
    pt_scan_all();
    up_gen++;
}
static void up_boot(void)
{
    pt_boot();
    fvb_boot();
    ps_boot();
    wt_boot();
    up_gen++;
}

static void up_ram_reset(void)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        pt_dir[k].ch = PT_NOCH;
#if !FELUCCA_FLASH
    memset(pt_ramlen, 0, sizeof pt_ramlen);
#endif
    pt_tally();
    up_gen++;
}

static int up_put(uint32_t k, const up_rec_t *r)
{
    int rc;
    if (k >= UP_SLOTS)
        return 1;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 2;
    }
    rc = pt_put(k, r, up_pk_in);
    if (rc == 2 || rc == PT_FULL)
        return rc;
    up_gen++;
    return rc;
}

static void up_slot_label(char *b, uint32_t k)
{
    uint32_t n = k + 1u, i = 0;
    b[i++] = '#';
    if (n >= 100u)
        b[i++] = (char)('0' + n / 100u % 10u);
    if (n >= 10u)
        b[i++] = (char)('0' + n / 10u % 10u);
    b[i++] = (char)('0' + n % 10u);
    b[i] = 0;
}

static void up_auto_name(char *b, uint32_t e, uint32_t k)
{
    char l[6];
    e %= NENGINES;
    str_cpy(b, eng_shown(ENGINES[eng_safe(e)]->name), 9);
    up_slot_label(l, k);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), l + 1, 4);
}

static void up_set_name(up_rec_t *r, uint32_t k, const char *name)
{
    char b[16];
    uint32_t i;
    if (!name || !name[0]) {
        up_auto_name(b, r->engine, k);
        name = b;
    }
    memset(r->name, 0, sizeof r->name);
    for (i = 0; i < 12u && name[i]; i++)
        r->name[i] = name[i];
}

static uint32_t track_cat(const track_t *t);

static int up_store_trk(track_t *t, uint32_t k, const char *name, uint32_t cat)
{
    up_rec_t r;
    uint32_t i;
    memset(&r, 0, sizeof r);
    r.used = UP_USED;
    r.ver = UP_VER;
    r.engine = t->eng_req;
    r.np = P_COUNT;
    up_set_name(&r, k, name);
    for (i = 0; i < P_COUNT; i++)
        up_set_value(&r, i, motion_base_value(t, i));
    up_pat_from(&r, t->step);
    up_set_cat(&r, cat ? cat : track_cat(t));
    for (i = 0; i < NX; i++)
        up_set_xval(&r, i, XV(t, i));
    {
        uint8_t pk[FM6_PACKED], akb[AK_MAX];
        int rc;
        up_ak_in = ak_build(t, akb) ? akb : 0;
        if (r.engine == ENGI_FM6) {
            fm6_pack(fm6_patch[TRK_IX(t)], pk);
            up_pk_in = pk;
        }
        rc = up_put(k, &r);
        up_pk_in = 0;
        up_ak_in = 0;
        return rc;
    }
}
static int up_store_cat(uint32_t k, const char *name, uint32_t cat) { return up_store_trk(TSEL, k, name, cat); }

static int up_store(uint32_t k, const char *name) { return up_store_cat(k, name, 0); }

static int up_rename_cat(uint32_t k, const char *name, uint32_t cat)
{
    up_rec_t r;
    uint8_t pk[FM6_PACKED];
    int rc;
    if (!up_used(k))
        return 1;
    r = *up_rec(k);
    up_set_name(&r, k, name);
    up_set_cat(&r, cat);
    if (!upf_get(k, pk))
        up_pk_in = pk;
    up_ak_in = pt_ak_raw(k);
    rc = up_put(k, &r);
    up_pk_in = 0;
    up_ak_in = 0;
    return rc;
}
static int up_rename(uint32_t k, const char *name) { return up_rename_cat(k, name, 0); }

static uint8_t ds_slent[NSHOWN];
static step_t ds_st_was[NSHOWN][AK_NS];
static int16_t ds_sq_was[NSHOWN][5];
static uint32_t ds_sq_sig[NSHOWN];
static uint32_t ds_sq_sig_of(const track_t *t)
{
    int16_t q[5];
    uint32_t i;
    for (i = 0; i < 5u; i++)
        q[i] = t->p[AK_SEQID[i]];
    return fnv(fnv(2166136261u, t->step, AK_NS * (uint32_t)sizeof(step_t)), q, sizeof q);
}
static void ds_seq_back(track_t *t)
{
    uint32_t k = trk_index(t) % NTRK, i;
    if (k >= NSHOWN || !ds_slent[k])
        return;
    if (ds_sq_sig_of(t) == ds_sq_sig[k]) {
        memcpy(t->step, ds_st_was[k], sizeof ds_st_was[k]);
        for (i = 0; i < 5u; i++)
            t->p[AK_SEQID[i]] = ds_sq_was[k][i];
    }
    ds_slent[k] = 0;
}
static void ds_seq_lend(track_t *t, const ak_t *a)
{
    uint32_t k = trk_index(t) % NTRK, i;
    if (k >= NSHOWN)
        return;
    memcpy(ds_st_was[k], t->step, sizeof ds_st_was[k]);
    for (i = 0; i < 5u; i++) {
        ds_sq_was[k][i] = t->p[AK_SEQID[i]];
        t->p[AK_SEQID[i]] = a->seq[i];
    }
    memcpy(t->step, a->st, sizeof a->st);
    ds_sq_sig[k] = ds_sq_sig_of(t);
    ds_slent[k] = 1;
}

static int up_load(uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    track_t *t = TSEL;
    if (!up_used(k))
        return 1;
    r = up_rec(k);
    up_values(r, v);
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << song.sel);
    panic_keep |= (uint8_t)(1u << song.sel);
    {
        fm1_irq_off();
        t->eng_req = r->engine;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept_on(t, i))
                t->p[i] = v[i];
        for (i = 0; i < NX; i++)
            XV(t, i) = up_xval(r, i);
        duck_set_part(trk_index(t));
        t->preset = 0;
        fm1_irq_on();
        upf_track_load(t, k);
    }
    {
        ak_t a;
        int has = ak_get(k, &a);
        int16_t darp[8], dkey[2];
        for (i = 0; i < 8u; i++)
            darp[i] = TP[P_AMODE + i].def;
        dkey[0] = TP[P_CHRD].def;
        dkey[1] = TP[P_VOIC].def;
        ds_arp(t, 0, has && (a.g & AK_ARP) ? a.arp : darp);
        ds_keys(t, 0, has && (a.g & AK_KEYS) ? a.key + 1 : dkey);
        if (!ds_kept && !(mods_keep & MODK_SEQ)) {
            ds_seq_back(t);
            if (has && (a.g & AK_SEQ))
                ds_seq_lend(t, &a);
        }
    }
    t->user = (uint8_t)(k + 1u);
    {
        uint8_t bv[MBV_MAX];
        const uint8_t *p = pt_raw(k);
        uint32_t xbo, mb, pr, pat, fm, n;
        memset(bv, 0, sizeof bv);
        morph_ldv = 0;
        if (p && (p[4] & PTF_MB)) {
            pt_layout(p, &xbo, &mb, &pr, &pat, &fm);
            n = mb < pt_rd16(p) ? morph_bv_size(p + mb, pt_rd16(p) - mb, PT_ENG(p)) : 0u;
            if (n && n <= MBV_MAX) {
                memcpy(bv, p + mb, n);
                morph_ldv = bv;
            }
        }
        morph_ld_rc = p && !(p[4] & PTF_RC);
        morph_ld_old = p && !(p[4] & PTF_DR);
        load_end(t);
        morph_ldv = 0;
        morph_ld_old = morph_ld_rc = 0;
    }
    sync_reload = 1;
    ui.force = 1;
    return 0;
}

static int up_has_pat(uint32_t k) { return up_used(k) && !up_pat_empty(up_rec(k)); }

__attribute__((unused)) static uint32_t up_pat_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_has_pat(k);
    return n;
}

__attribute__((unused)) static uint32_t up_pat_nth(uint32_t n)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_has_pat(k) && !n--)
            return k;
    return 0;
}

__attribute__((unused)) static uint32_t up_pat_rank(uint32_t slot)
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_has_pat(k);
    return n;
}

__attribute__((unused)) static void up_pat_load(track_t *t, uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    if (!up_has_pat(k))
        return;
    r = up_rec(k);
    up_values(r, v);
    load_pat16(t, r->note, r->flags);
    for (i = P_SDIV; i <= P_SGATE; i++)
        t->p[i] = v[i];
    t->p[P_SLEN] = (int16_t)clamp(v[P_SLEN], 1, 16);
}

static uint32_t up_engine(uint32_t k) { return eng_safe(up_engine_raw(k)); }

__attribute__((unused)) static uint32_t up_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_used(k);
    return n;
}

static uint8_t sl_te[UP_SLOTS], sl_tk[UP_SLOTS], sl_tn = 0xFFu;
static void sl_tab(void)
{
    uint32_t i, n = ds_list_n(), k;
    if (sl_tn != 0xFFu)
        return;
    for (i = 0; i < n && i < UP_SLOTS; i++) {
        sl_te[i] = (uint8_t)ds_list_at(i, &k);
        sl_tk[i] = (uint8_t)k;
    }
    sl_tn = (uint8_t)(n < UP_SLOTS ? n : UP_SLOTS);
}
static int sl_fac(uint32_t k, uint32_t *e, uint32_t *fk)
{
    sl_tab();
    if (k >= sl_tn)
        return 0;
    *e = sl_te[k];
    *fk = sl_tk[k];
    return 1;
}
static uint32_t sl_engine(uint32_t k)
{
    uint32_t e, fk;
    if (up_used(k))
        return up_engine(k);
    return sl_fac(k, &e, &fk) ? eng_safe(e) : 0u;
}
static void sl_name(uint32_t k, char *b)
{
    uint32_t e, fk;
    if (up_used(k) || !sl_fac(k, &e, &fk)) {
        up_name(k, b);
        if (!b[0])
            str_cpy(b, "INIT", 13);
        return;
    }
    str_cpy(b, ds_name(e, fk), 13);
}
static uint32_t sl_cat(uint32_t k)
{
    uint32_t e, fk;
    if (up_used(k))
        return up_cat(k);
    return sl_fac(k, &e, &fk) ? preset_cat(e, fk) : CAT_OTHER;
}
static int sl_load(uint32_t k)
{
    uint32_t e, fk;
    if (k >= UP_SLOTS)
        return 0;
    if (up_used(k) && !up_load(k))
        return 1;
    if (!sl_fac(k, &e, &fk)) {
        e = 0;
        fk = 0;
    }
    if (e != TSEL->eng_req)
        select_engine(e);
    apply_preset(fk);
    return 1;
}
static void sl_values(uint32_t k, int16_t *v)
{
    uint32_t e, fk, i;
    if (up_used(k)) {
        const up_rec_t *r = up_rec(k);
        up_values(r, v);
        for (i = 0; i < NX; i++)
            v[XW_BASE + i] = up_xval(r, i);
        return;
    }
    if (!sl_fac(k, &e, &fk)) {
        e = 0;
        fk = 0;
    }
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)(i < P_E0 ? TP[i].def : ENGINES[e]->edit[i - P_E0].def);
    for (i = 0; i < NX; i++)
        v[XW_BASE + i] = XTP[i].def;
    if (ds_get(e, fk)) {
        ds_put(ds_get(e, fk), v, 0);
        ds_put(ds_get(e, fk), v, 1);
        ds_put(ds_get(e, fk), v, 2);
    }
    (void)mod_legacy_move_p(v);
    mod_vel_row_p(v);
}

static void sl_reload_parts(uint32_t mask)
{
    uint32_t i, was = song.sel;
    for (i = 0; i < NSHOWN; i++) {
        if (!((mask >> i) & 1u) || !trk[i].user || up_used((uint32_t)trk[i].user - 1u))
            continue;
        song.sel = (uint8_t)i;
        sl_load((uint32_t)trk[i].user - 1u);
    }
    song.sel = (uint8_t)was;
    sync_reload = 1;
    ui.force = 1;
}
static int sl_restore(uint32_t k)
{
    uint32_t i, m = 0;
    int rc;
    if (k >= UP_SLOTS)
        return 1;
    if (!up_used(k))
        return 0;
    for (i = 0; i < NSHOWN; i++)
        m |= (uint32_t)(trk[i].user == k + 1u) << i;
    rc = up_put(k, 0);
    if (rc == 0 || rc == 3)
        sl_reload_parts(m);
    return rc;
}
static int sl_restore_all(void)
{
    uint32_t c, i, m = 0;
    int rc = 0, r;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 2;
    }
    for (i = 0; i < NSHOWN; i++)
        m |= (uint32_t)(trk[i].user && up_used((uint32_t)trk[i].user - 1u)) << i;
    for (c = 0; c < PT_NCH; c++) {
        r = pt_wipe(c);
        if (r == 2) {
            rc = 2;
            break;
        }
        if (r == 3)
            rc = 3;
    }
    up_gen++;
    sl_reload_parts(m);
    return rc;
}

static uint32_t slot_of(const track_t *t)
{
    uint32_t e = t->eng_req % NENGINES, r;
    if (t->user)
        return t->user - 1u < UP_SLOTS ? (uint32_t)t->user - 1u : UP_SLOTS;
    r = ds_list_rank(e, t->preset);
    return r < UP_SLOTS && !up_used(r) ? r : UP_SLOTS;
}
static uint32_t slot_home(const track_t *t)
{
    uint32_t r;
    if (slot_of(t) < UP_SLOTS)
        return slot_of(t);
    r = ds_list_rank(t->eng_req % NENGINES, t->preset);
    return r < UP_SLOTS ? r : 0u;
}

_Static_assert(UP_MB_N == MB_N, "morph.c MB_N");
static void up_adopt(uint32_t pi, uint32_t k)
{
    trk[pi].user = (uint8_t)(k + 1u);
    mph[pi].user = trk[pi].user;
    foot_mu &= (uint8_t)~(1u << pi);
}
static uint8_t both_names;
static int up_patch_save_part(uint32_t pi, uint32_t k)
{
    track_t *t = &trk[pi];
    uint8_t bv[MBV_MAX];
    int16_t ref[EXT_P_LEN];
    char nm[16];
    uint32_t i;
    int rc;
    if (k >= UP_SLOTS)
        return 1;
    if (save_nm[0] && !both_names)
        str_cpy(nm, save_nm, sizeof nm);
    else if (t->user)
        sl_name((uint32_t)t->user - 1u, nm);
    else
        str_cpy(nm, ds_name(t->eng_req % NENGINES, t->preset), 13);
    if (!nm[0] || str_eq(nm, "INIT"))
        up_auto_name(nm, t->eng_req, k);
    (void)morph_ready(pi);
    memset(ref, 0, sizeof ref);
    for (i = 0; i < P_COUNT; i++)
        ref[i] = motion_base_value(t, i);
    for (i = 0; i < NX; i++)
        ref[XW_BASE + i] = (int16_t)clamp(XV(t, i), -64, 127);
    up_bv_n = morph_bv_make(pi, ref, bv);
    up_bv_in = up_bv_n ? bv : 0;
    rc = up_store_trk(t, k, nm, 0);
    up_bv_in = 0;
    up_bv_n = 0;
    if (rc == 0 || rc == 3)
        up_adopt(pi, k);
    return rc == 3 ? 0 : rc;
}
static void patch_save_do(uint32_t both)
{
    uint32_t pi, first = both ? 0u : song.sel < NSHOWN ? song.sel : 0u, end = both ? NSHOWN : first + 1u, n = 0;
    char l[6];
    int rc = 0;
    if (song.playing || transport_req == 1u) {
        ui_message("STOP TO SAVE");
        return;
    }
    both_names = (uint8_t)both;
    for (pi = first; pi < end && !rc; pi++, n++)
        rc = up_patch_save_part(pi, both ? slot_home(&trk[pi]) : ui.svs % UP_SLOTS);
    both_names = 0;
    save_nm[0] = 0;
    up_slot_label(l, ui.svs % UP_SLOTS);
    if (rc)
        ui_message("SAVE ERROR");
    else if (n > 1u)
        ui_message("SAVED 1+2");
    else
        ui_say("SAVED ", l);
    up_gen++;
    ui.force = 1;
}

static void patch_restore_do(uint32_t k)
{
    char l[6];
    if (k >= UP_SLOTS || k != slot_of(TSEL))
        return;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return;
    }
    up_slot_label(l, k);
    sl_load(k);
    ui_say("RESTORED ", l);
    ui.force = 1;
}
static void patch_restore_all_do(void)
{
    int rc = sl_restore_all();
    if (rc == 0)
        ui_message("ALL RESTORED");
    else if (rc == 3)
        ui_message("RESTORED (RAM)");
    else if (rc != 2)
        ui_message("RESTORE ERROR");
    else if (!transport_busy())
        ui_message("RESTORE ERROR");
    ui.force = 1;
}

static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat)
{
    char l[6];
    int rc;
    up_slot_label(l, k);
    if (op == 3u && !up_used(k)) {
        ui_message("DEFAULT SOUND");
        return;
    }
    if (op && (song.playing || transport_req == 1u)) {
        ui_message("STOP TO SAVE");
        return;
    }
    if (op == 0u) {
        sl_load(k);
        ui_say("LOADED ", l);
        return;
    }
    rc = op == 1u ? sl_restore(k) : op == 3u ? up_rename_cat(k, name, cat) : up_store_cat(k, name, cat);
    if (rc == 3)
        ui_message(op == 1u ? "RESTORED (RAM)" : op == 3u ? "RENAMED (RAM)" : "SAVED (RAM)");
    else if (rc)
        ui_message(op == 1u ? "RESTORE ERROR" : "SAVE ERROR");
    else
        ui_say(op == 1u ? "RESTORED " : op == 3u ? "RENAMED " : "SAVED ", l);
    ui.force = 1;
}
static void up_ui(uint32_t op, uint32_t k) { up_ui_named(op, k, 0, 0); }
#endif

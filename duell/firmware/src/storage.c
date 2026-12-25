/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define ST_MAGIC 0x554C4546u
#define ST_SECTOR 4096u
#define ST_PAYLOAD_OFF 256u
#define ST_PAYLOAD_MAX (ST_SECTOR - ST_PAYLOAD_OFF)
#define ST_PAYLOAD_END 0xF00u

#define OBJ_FM6VB 32u
enum { OBJ_SETTINGS, OBJ_PROJECT0, OBJ_UPRESET0 = OBJ_PROJECT0 + 4, OBJ_FM6BANK = OBJ_UPRESET0 + 2, OBJ_UPFM6,
       OBJ_AUTOSAVE, OBJ_PATSLOT0, OBJ_MULTI0 = OBJ_PATSLOT0 + 3,
       OBJ_PATCH0 = OBJ_MULTI0 + 8,
       OBJ_WTAB0 = OBJ_PATCH0 + 6,
       OBJ_PATCHX0 = OBJ_FM6VB + 1,
       OBJ_VELO = OBJ_PATCHX0 + 16,
       OBJ_COUNT = OBJ_VELO + 1 };
_Static_assert(OBJ_WTAB0 + 3 <= OBJ_FM6VB, "the object ids below the voice bank's");
#define OBJ_RETIRED(obj) (((obj) >= OBJ_PROJECT0 && (obj) < OBJ_PROJECT0 + 4u) || ((obj) >= OBJ_UPRESET0 && (obj) <= OBJ_UPFM6) || \
                          ((obj) >= OBJ_WTAB0 + 3u && (obj) <= OBJ_FM6VB))

typedef struct {
    uint32_t magic;
    uint16_t type, slot;
    uint32_t seq, len, crc, rsv[2];
    uint32_t hcrc;
} st_hdr_t;
_Static_assert(sizeof(st_hdr_t) == 32u, "storage commit record layout");

static int st_read(uint32_t off, void *dst, uint32_t n);
static int st_erase(uint32_t off);
static int st_prog(uint32_t off, const void *src, uint32_t n);

static uint32_t st_crc32_add(uint32_t c, const void *p, uint32_t n)
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return c;
}
static uint32_t st_crc32(const void *p, uint32_t n) { return ~st_crc32_add(0xFFFFFFFFu, p, n); }

#if BOARD_SMK37
#define ST_SMK_NOWHERE 0xFFFFF000u
static uint32_t st_sector(uint32_t obj, uint32_t copy)
{
    if (obj == OBJ_SETTINGS)
        return SMK_SETTINGS_AT + copy * ST_SECTOR;
    if (obj == OBJ_VELO || obj >= OBJ_COUNT || OBJ_RETIRED(obj))
        return ST_SMK_NOWHERE;
    if (obj >= OBJ_PATCHX0) {
        uint32_t i = obj - OBJ_PATCHX0;
        return (i < SMK_PATCHX_LO_N ? SMK_PATCHX_LO_AT + i * 2u * ST_SECTOR
                                    : SMK_PATCHX_HI_AT + (i - SMK_PATCHX_LO_N) * 2u * ST_SECTOR) + copy * ST_SECTOR;
    }
    if (obj >= OBJ_WTAB0)
        return SMK_WTAB_AT + (obj - OBJ_WTAB0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_PATCH0)
        return SMK_PATCH_AT + (obj - OBJ_PATCH0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_MULTI0)
        return SMK_MULTI_AT + (obj - OBJ_MULTI0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_PATSLOT0)
        return SMK_PATSLOT_AT + (obj - OBJ_PATSLOT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj == OBJ_AUTOSAVE)
        return SMK_AUTOSAVE_AT + copy * ST_SECTOR;
    return ST_SMK_NOWHERE;
}
#else
static uint32_t st_sector(uint32_t obj, uint32_t copy)
{
    if (obj == OBJ_SETTINGS)
        return 0xFC000u + copy * ST_SECTOR;
    if (obj >= OBJ_PATCHX0)
        return 0xA6000u + (obj - OBJ_PATCHX0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_WTAB0)
        return 0xA0000u + (obj - OBJ_WTAB0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_PATCH0) {
        uint32_t c = obj - OBJ_PATCH0;
        if (c < 3u)
            return 0xC8000u + c * 2u * ST_SECTOR + copy * ST_SECTOR;
        if (c < 5u)
            return 0xDC000u + (c - 3u) * 2u * ST_SECTOR + copy * ST_SECTOR;
        return copy ? 0xFE000u : 0x9F000u;
    }
    if (obj >= OBJ_MULTI0)
        return (obj - OBJ_MULTI0 < 4u ? 0x97000u + (obj - OBJ_MULTI0) * 2u * ST_SECTOR
                                      : 0xCE000u + (obj - OBJ_MULTI0 - 4u) * 2u * ST_SECTOR) + copy * ST_SECTOR;
    if (obj >= OBJ_PATSLOT0)
        return 0xD6000u + (obj - OBJ_PATSLOT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj == OBJ_FM6BANK || obj == OBJ_UPFM6)
        return copy ? 0xFE000u : 0x9F000u;
    if (obj == OBJ_AUTOSAVE)
        return 0xE5000u + copy * ST_SECTOR;
    if (obj >= OBJ_UPRESET0)
        return 0xDC000u + (obj - OBJ_UPRESET0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    return 0x97000u + (obj - OBJ_PROJECT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
}
#endif

_Static_assert(sizeof st_buf == ST_PAYLOAD_MAX, "st_buf (core.h)");

static int st_head(uint32_t obj, uint32_t copy, st_hdr_t *h)
{
    if (obj >= OBJ_COUNT || OBJ_RETIRED(obj) || copy > 1u)
        return -1;
#if BOARD_SMK37
    if (obj == OBJ_VELO)
        return -1;
#endif
    if (st_read(st_sector(obj, copy), h, sizeof *h))
        return -1;
    if (h->magic != ST_MAGIC || h->type != obj || h->slot != copy || h->len > ST_PAYLOAD_MAX ||
        h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return 0;
}

static int st_body(uint32_t obj, uint32_t copy, const st_hdr_t *h)
{
    if (st_read(st_sector(obj, copy) + ST_PAYLOAD_OFF, st_buf, h->len) || st_crc32(st_buf, h->len) != h->crc)
        return -1;
    return 0;
}

static int st_current(uint32_t obj, st_hdr_t *h)
{
    st_hdr_t a, b;
    int va = st_head(obj, 0, &a) == 0, vb = st_head(obj, 1, &b) == 0;
    if (vb && (!va || (b.seq != a.seq && b.seq - a.seq < 0x80000000u))) {
        if (st_body(obj, 1, &b) == 0) {
            *h = b;
            return 1;
        }
        vb = 0;
    }
    if (va && st_body(obj, 0, &a) == 0) {
        *h = a;
        return 0;
    }
    if (vb && st_body(obj, 1, &b) == 0) {
        *h = b;
        return 1;
    }
    return -1;
}

static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    uint32_t i;
    st_hdr_t h;
    if (obj >= OBJ_COUNT || st_current(obj, &h) < 0 || h.len > max)
        return -1;
    for (i = 0; i < h.len; i++)
        ((uint8_t *)dst)[i] = st_buf[i];
    return (int)h.len;
}

#ifndef ST_DUCK_BEGIN
#define ST_DUCK_BEGIN() ((void)0)
#define ST_DUCK_END() ((void)0)
#endif
static int st_save_to_x(uint32_t obj, const void *src, uint32_t len, int to)
{
    uint32_t seq, base, off;
    int cur, rc;
    st_hdr_t h;
    if (obj >= OBJ_COUNT || OBJ_RETIRED(obj) || len > ST_PAYLOAD_MAX || to > 1)
        return -1;
    cur = st_current(obj, &h);
    seq = cur < 0 ? 0u : h.seq;
    if (to < 0)
        to = cur == 0 ? 1 : 0;
    base = st_sector(obj, (uint32_t)to);
    for (off = 0; off < len; off++)
        st_buf[off] = ((const uint8_t *)src)[off];
    if ((rc = st_erase(base)) != 0)
        return rc;
    for (off = 0; off < len; off += 256u) {
        uint32_t n = len - off > 256u ? 256u : len - off;
        if ((rc = st_prog(base + ST_PAYLOAD_OFF + off, st_buf + off, n)) != 0)
            return rc;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)obj;
    h.slot = (uint16_t)to;
    h.seq = seq + 1u;
    h.len = len;
    h.crc = st_crc32(st_buf, len);
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if ((rc = st_prog(base, &h, sizeof h)) != 0)
        return rc;
    {
        st_hdr_t chk;
        uint32_t c = (uint32_t)to;
        if (st_head(obj, c, &chk) || memcmp(&chk, &h, sizeof h) || st_body(obj, c, &chk))
            return -7;
    }
    return 0;
}
static int st_save_to(uint32_t obj, const void *src, uint32_t len, int to)
{
    int rc;
    ST_DUCK_BEGIN();
    rc = st_save_to_x(obj, src, len, to);
    ST_DUCK_END();
    return rc;
}

static int st_save(uint32_t obj, const void *src, uint32_t len) { return st_save_to(obj, src, len, -1); }

static int st_blank(uint32_t off)
{
    uint32_t i, j;
    for (i = 0; i < ST_SECTOR; i += 256u) {
        if (st_read(off + i, st_buf, 256u))
            return 0;
        for (j = 0; j < 256u; j++)
            if (st_buf[j] != 0xFFu)
                return 0;
    }
    return 1;
}
static int st_wipe(uint32_t obj)
{
    st_hdr_t h;
    uint32_t k;
    int cur, rc;
    if (obj >= OBJ_COUNT || OBJ_RETIRED(obj))
        return -1;
    cur = st_current(obj, &h);
    for (k = 0; k < 2u; k++) {
        uint32_t off = st_sector(obj, cur == 0 ? 1u - k : k);
        if (!st_blank(off) && (rc = st_erase(off)) != 0)
            return rc;
    }
    return 0;
}

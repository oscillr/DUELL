/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#if BOARD_SMK37
#define FVB_HOME SMK_VBANK_AT
#else
#define FVB_HOME 0xE7000u
#endif
#define FVB_INFO 224u
#define FVB_VOICES 256u
#define FVB_MAGIC 0x56364D46u
typedef struct {
    uint32_t magic;
    uint16_t ver, n;
    uint32_t used;
    char name[12];
    uint32_t rsv[2];
} fvb_info_t;
_Static_assert(sizeof(fvb_info_t) == FVB_VOICES - FVB_INFO, "FM6 voice bank header");
#define FVB_LEN (FVB_VOICES - FVB_INFO + FM6_NBANK * UPF_PK)
_Static_assert(FVB_INFO + FVB_LEN == 0xF00u, "the sector's tail (0xF00..) stays erased");

static struct {
    uint32_t used;
    uint8_t on, copy;
} fvb_tx __attribute__((section(".pool")));

static void fm6_bank_changed(void)
{
    uint32_t tr;
    for (tr = 0; tr < NTRK; tr++)
        if (trk[tr].eng_req == ENGI_FM6 && fm6_bank_slot(fm6_slot[tr]) >= 0)
            fm6_adopt(tr);
}

#if FELUCCA_FLASH
_Static_assert(FVB_LEN <= ST_PAYLOAD_MAX, "the payload fits st_buf");
static uint32_t fvb_stage(void) { return st_sector(OBJ_AUTOSAVE, fvb_tx.copy); }

static int fvb_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    while (n) {
        uint32_t k = 256u - (off & 255u);
        if (k > n)
            k = n;
        if (st_prog(off, s, k))
            return -1;
        off += k;
        s += k;
        n -= k;
    }
    return 0;
}

static int fvb_valid(uint32_t base, uint32_t slot, st_hdr_t *h)
{
    const fvb_info_t *in = (const fvb_info_t *)st_buf;
    if (st_read(base, h, sizeof *h) || h->magic != ST_MAGIC || h->type != OBJ_FM6VB || h->slot != slot ||
        h->len != FVB_LEN || h->hcrc != st_crc32(h, sizeof *h - 4u) || st_read(base + FVB_INFO, st_buf, FVB_LEN) ||
        st_crc32(st_buf, FVB_LEN) != h->crc)
        return -1;
    return in->magic == FVB_MAGIC && in->ver == 1u && in->n == FM6_NBANK ? 0 : -1;
}

static int fvb_commit(uint32_t base, uint32_t slot, uint32_t seq)
{
    st_hdr_t h;
    h.magic = ST_MAGIC;
    h.type = OBJ_FM6VB;
    h.slot = (uint16_t)slot;
    h.seq = seq;
    h.len = FVB_LEN;
    h.crc = st_crc32(st_buf, FVB_LEN);
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    return st_prog(base, &h, sizeof h);
}

static int fvb_read(uint32_t k, uint8_t *pk)
{
    uint8_t d[UPF_PK];
    if (k >= FM6_NBANK || !((fm6_bank_used >> k) & 1u) || st_read(FVB_HOME + FVB_VOICES + k * UPF_PK, d, UPF_PK))
        return 1;
    upf_pk_get(d, pk);
    return 0;
}

static void fvb_boot(void)
{
    st_hdr_t h, s, t;
    uint32_t c, best = 2u;
    int home;
    fm6_bank_used = 0;
    fm6_bank_read = fvb_read;
    if (!flash_ok)
        return;
    home = fvb_valid(FVB_HOME, 0, &h);
    for (c = 0; c < 2u; c++)
        if (!fvb_valid(st_sector(OBJ_AUTOSAVE, c), 1, &t) && (home || (t.seq != h.seq && t.seq - h.seq < 0x80000000u)) &&
            (best > 1u || (t.seq != s.seq && t.seq - s.seq < 0x80000000u))) {
            s = t;
            best = c;
        }
    if (best < 2u && !fvb_valid(st_sector(OBJ_AUTOSAVE, best), 1, &s) && !st_erase(FVB_HOME) &&
        !fvb_prog(FVB_HOME + FVB_INFO, st_buf, FVB_LEN))
        fvb_commit(FVB_HOME, 0, s.seq);
    if (!fvb_valid(FVB_HOME, 0, &h))
        fm6_bank_used = ((const fvb_info_t *)st_buf)->used;
}

static int fvb_tx_ok(void)
{
    uint8_t b[32];
    uint32_t i, x = 0xFFu;
    if (!fvb_tx.on || st_read(fvb_stage(), b, sizeof b))
        return 0;
    for (i = 0; i < sizeof b; i++)
        x &= b[i];
    if (x != 0xFFu)
        fvb_tx.on = 0;
    return fvb_tx.on;
}

static uint32_t fvb_begin(void)
{
    st_hdr_t h;
    fvb_tx.on = 0;
    if (!flash_ok)
        return 4;
    fvb_tx.copy = st_current(OBJ_AUTOSAVE, &h) == 0 ? 1u : 0u;
    if (st_erase(fvb_stage()))
        return 4;
    fvb_tx.used = 0;
    fvb_tx.on = 1;
    return 0;
}

static uint32_t fvb_write(uint32_t k, const uint8_t *pk)
{
    uint8_t d[UPF_PK];
    if (!fvb_tx_ok())
        return 5;
    if (k >= FM6_NBANK || ((fvb_tx.used >> k) & 1u))
        return 1;
    upf_pk_put(pk, d);
    if (fvb_prog(fvb_stage() + FVB_VOICES + k * UPF_PK, d, UPF_PK)) {
        fvb_tx.on = 0;
        return 4;
    }
    fvb_tx.used |= 1u << k;
    return 0;
}

static uint32_t fvb_end(const uint8_t *name, uint32_t crc)
{
    fvb_info_t *in = (fvb_info_t *)st_buf;
    st_hdr_t h;
    uint32_t k, c = 0xFFFFFFFFu, seq, base = fvb_stage();
    if (!fvb_tx_ok())
        return 5;
    fvb_tx.on = 0;
    for (k = 0; k < FM6_NBANK; k++)
        if ((fvb_tx.used >> k) & 1u) {
            uint8_t d[UPF_PK], pk[FM6_PACKED];
            if (st_read(base + FVB_VOICES + k * UPF_PK, d, UPF_PK))
                return 4;
            upf_pk_get(d, pk);
            c = st_crc32_add(c, pk, FM6_PACKED);
        }
    if (~c != crc)
        return 2;
    seq = fvb_valid(FVB_HOME, 0, &h) ? 0u : h.seq;
    for (k = 0; k < 2u; k++)
        if (!fvb_valid(st_sector(OBJ_AUTOSAVE, k), 1, &h) && h.seq - seq < 0x80000000u)
            seq = h.seq;
    seq++;
    if (st_read(base + FVB_INFO, st_buf, FVB_LEN))
        return 4;
    memset(in, 0, sizeof *in);
    in->magic = FVB_MAGIC;
    in->ver = 1;
    in->n = FM6_NBANK;
    in->used = fvb_tx.used;
    for (k = 0; k < 10u; k++)
        in->name[k] = (char)(name[k] >= 32u && name[k] <= 126u ? name[k] : ' ');
    if (fvb_prog(base + FVB_INFO, in, sizeof *in) || fvb_commit(base, 1, seq) || fvb_valid(base, 1, &h))
        return 4;
    fvb_boot();
    fm6_bank_changed();
    return fvb_valid(FVB_HOME, 0, &h) || h.seq != seq ? 4u : 0u;
}

static const fvb_info_t *fvb_info(void)
{
    st_hdr_t h;
    return flash_ok && !fvb_valid(FVB_HOME, 0, &h) ? (const fvb_info_t *)st_buf : 0;
}
#else
static void fvb_boot(void) {}
static uint32_t fvb_begin(void) { return 4; }
static uint32_t fvb_write(uint32_t k, const uint8_t *pk) { (void)k; (void)pk; return 5; }
static uint32_t fvb_end(const uint8_t *name, uint32_t crc) { (void)name; (void)crc; return 5; }
static const fvb_info_t *fvb_info(void) { return 0; }
#endif

/* SPDX-License-Identifier: GPL-3.0-only */
enum { ED_PATCH_RAW = 84 };
static uint8_t ed_pr_put, ed_pr_slot, ed_pr_gen;
static uint32_t ed_pr_len, ed_pr_crc, ed_pr_pos, ed_pr_ms, ed_pr_usb;
#define ed_pr_rec ED_BK_RAW

static uint32_t ed_pr_write(const uint8_t *a, uint32_t n)
{
    uint32_t off, count, rc;
    if (n < 2u || a[0] < 2u || a[0] > 5u || a[1] >= UP_SLOTS)
        return 1;
    if (a[0] == 2u) {
        uint32_t len = (uint32_t)a[2] | (uint32_t)a[3] << 7;
        if (n != 9u || a[8] > 15u || len < PT_FIX || len > PT_WORST)
            return 1;
        if (ed_flash_stop())
            return 3;
        ed_bk_put = 0;
        ed_bk_valid = 0;
        ed_wt_put = 0;
        ed_pr_gen = ++proj_wire_gen;
        ed_pr_put = 1; ed_pr_slot = a[1]; ed_pr_pos = 0; ed_pr_len = len;
        ed_pr_crc = ed_bk_r32(a + 4);
        ed_pr_usb = usb.resets; ed_pr_ms = fm1_ms;
        return 0;
    }
    if (!ed_pr_put || ed_pr_slot != a[1] || ed_pr_usb != usb.resets || fm1_ms - ed_pr_ms > 15000u || ed_pr_gen != proj_wire_gen) {
        ed_pr_put = 0;
        return 5;
    }
    ed_pr_ms = fm1_ms;
    if (a[0] == 5u) {
        ed_pr_put = 0;
        return n == 2u ? 0u : 1u;
    }
    if (a[0] == 4u) {
        if (n != 2u)
            return 1;
        if (ed_flash_stop())
            return 3;
        if (ed_pr_pos != ed_pr_len || st_crc32(ed_pr_rec, ed_pr_len) != ed_pr_crc)
            rc = 2;
        else {
            int r = up_put_raw(a[1], ed_pr_rec, ed_pr_len);
            rc = r == 0 ? 0u : r == 1 ? 1u : r == 2 && song.playing ? 3u : 4u;
        }
        ed_pr_put = 0;
        return rc;
    }
    off = (uint32_t)a[2] | (uint32_t)a[3] << 7;
    if (n < 6u || off != ed_pr_pos)
        return 1;
    count = ed_unpack7(a + 4, n - 4u, ed_smp_buf, 128u);
    if (!count || count > 112u || count > ed_pr_len - ed_pr_pos)
        return 1;
    if (ed_flash_stop())
        return 3;
    memcpy(ed_pr_rec + ed_pr_pos, ed_smp_buf, count);
    ed_pr_pos += count;
    return 0;
}

static int ed_patchraw_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint8_t *rec = pt_enc;
    if (cmd != ED_PATCH_RAW)
        return 0;
    if (n < 2u) {
        ed_b(n ? a[0] : 127u); ed_b(127u); ed_b(1);
        return 1;
    }
    if (a[0] == 0u || a[0] == 1u) {
        uint32_t len = a[1] < UP_SLOTS ? up_raw_get(a[1], rec) : 0u, rc = a[1] >= UP_SLOTS ? 1u : 0u;
        if (a[0] == 0u) {
            ed_b(0); ed_b(a[1]); ed_b(n != 2u ? 1u : rc);
            ed_b(len ? 1u : 0u); ed_b(len); ed_b(len >> 7);
            ed_bk_u32(len ? st_crc32(rec, len) : 0u);
        } else {
            uint32_t off = n >= 4u ? (uint32_t)a[2] | (uint32_t)a[3] << 7 : 0u, count = n == 5u ? a[4] : 0u;
            if (n != 5u || rc || !len || !count || count > 112u || off > len || count > len - off)
                rc = 1;
            ed_b(1); ed_b(a[1]); ed_b(rc); ed_b(off); ed_b(off >> 7); ed_b(rc ? 0u : count);
            if (!rc)
                ed_bk_pack(rec + off, count);
        }
        return 1;
    }
    {
        uint32_t rc = ed_pr_write(a, n);
        ed_b(a[0]); ed_b(a[1]); ed_b(rc);
    }
    return 1;
}

/* SPDX-License-Identifier: GPL-3.0-only */
enum { ED_WT_LIST = 81, ED_WT_GET, ED_WT_PUT };
#define ED_WT_DATA (WV_F * WV_H)
static uint8_t ed_wt_slot, ed_wt_gen;
static uint32_t ed_wt_crc, ed_wt_pos, ed_wt_ms, ed_wt_usb;

static uint32_t ed_wt_write(const uint8_t *a, uint32_t n)
{
    uint32_t i, off, count, rc;
    if (n < 2u || a[0] > 4u || a[1] >= WV_NU)
        return 1;
    if (a[0] == 0u) {
        if (n != 15u || a[14] > 15u)
            return 1;
        for (i = 0; i < 8u; i++)
            if (a[2u + i] && (a[2u + i] < 32u || a[2u + i] > 126u))
                return 1;
        if (ed_flash_stop())
            return 3;
        ed_bk_put = 0;
        ed_bk_valid = 0;
        ed_wt_gen = ++proj_wire_gen;
        ED_BK_RAW[0] = WT_VER; ED_BK_RAW[1] = WV_F; ED_BK_RAW[2] = WV_H; ED_BK_RAW[3] = 0;
        for (i = 0; i < 8u; i++)
            ED_BK_RAW[4u + i] = a[2u + i];
        ed_wt_put = 1; ed_wt_slot = a[1]; ed_wt_pos = 0;
        ed_wt_crc = ed_bk_r32(a + 10);
        ed_wt_usb = usb.resets; ed_wt_ms = fm1_ms;
        return 0;
    }
    if (a[0] == 4u) {
        if (n != 2u)
            return 1;
        if (ed_flash_stop())
            return 3;
        ed_wt_put = 0;
        return (uint32_t)wt_erase(a[1]);
    }
    if (!ed_wt_put || ed_wt_slot != a[1] || ed_wt_usb != usb.resets || fm1_ms - ed_wt_ms > 15000u || ed_wt_gen != proj_wire_gen) {
        ed_wt_put = 0;
        return 5;
    }
    ed_wt_ms = fm1_ms;
    if (a[0] == 3u) {
        ed_wt_put = 0;
        return n == 2u ? 0u : 1u;
    }
    if (a[0] == 2u) {
        if (n != 2u)
            return 1;
        if (ed_flash_stop())
            return 3;
        if (ed_wt_pos != ED_WT_DATA || st_crc32(ED_BK_RAW + 12, ED_WT_DATA) != ed_wt_crc)
            rc = 2;
        else
            rc = (uint32_t)wt_store(a[1], ED_BK_RAW, sizeof(wt_obj_t));
        ed_wt_put = 0;
        return rc;
    }
    off = (uint32_t)a[2] | (uint32_t)a[3] << 7;
    if (n < 6u || off != ed_wt_pos)
        return 1;
    count = ed_unpack7(a + 4, n - 4u, ed_smp_buf, 256u);
    if (!count || count > ED_WT_DATA - ed_wt_pos)
        return 1;
    if (ed_flash_stop())
        return 3;
    memcpy(ED_BK_RAW + 12 + ed_wt_pos, ed_smp_buf, count);
    ed_wt_pos += count;
    return 0;
}

static int ed_wt_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t u, i;
    if (cmd == ED_WT_LIST) {
        ed_b(WV_NU); ed_b(WV_F); ed_b(WV_H);
        for (u = 0; u < WV_NU; u++) {
            const wt_obj_t *o = (wt_used >> u & 1u) ? wt_get(u) : 0;
            int used = o != 0;
            ed_b(used);
            for (i = 0; used && i < 8u && o->name[i]; i++)
                ed_b((uint8_t)o->name[i]);
            ed_b(0);
            ed_bk_u32(used ? st_crc32(o->amp, ED_WT_DATA) : 0u);
        }
        return 1;
    }
    if (cmd == ED_WT_GET) {
        uint32_t off = n >= 3u ? (uint32_t)a[1] | (uint32_t)a[2] << 7 : 0u, count = n == 4u ? a[3] : 0u;
        uint32_t rc = n != 4u || a[0] >= WV_NU || !(wt_used >> a[0] & 1u) || !count || count > 127u || off > ED_WT_DATA || count > ED_WT_DATA - off ? 1u : 0u;
        ed_b(n ? a[0] : 127u); ed_b(rc); ed_b(off); ed_b(off >> 7); ed_b(rc ? 0u : count);
        if (!rc) {
            const wt_obj_t *o = wt_get(a[0]);
            if (!o)
                memset(ed_smp_buf, 0, 128);
            ed_bk_pack(o ? o->amp + off : ed_smp_buf, count);
        }
        return 1;
    }
    if (cmd == ED_WT_PUT) {
        uint32_t rc = ed_wt_write(a, n);
        ed_b(n ? a[0] : 127u); ed_b(n >= 2u ? a[1] : 127u); ed_b(rc);
        return 1;
    }
    return 0;
}

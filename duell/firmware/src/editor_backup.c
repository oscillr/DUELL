/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define ED_BK_MUL0 13u
#define ED_BK_PAT0 21u
#define ED_BK_WT0 24u
#define ED_BK_PATCH 40u
#define ED_BK_PPAGE 32u
static const uint8_t ED_BK_IDS[24] = {0, 1, 2, 3, 4, 5, 8, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 32, 33, 34};
static uint8_t ed_bk_slot;
static uint8_t ed_wt_put;
static int ed_bk_wt(uint32_t id) { return id >= ED_BK_WT0 && id < ED_BK_WT0 + WV_NU ? (int)(id - ED_BK_WT0) : -1; }
static int ed_bk_multi(uint32_t id) { return id >= ED_BK_MUL0 && id < ED_BK_MUL0 + MU_NOBJ ? (int)(id - ED_BK_MUL0) : -1; }
static int ed_bk_pat(uint32_t id) { return id >= ED_BK_PAT0 && id < ED_BK_PAT0 + PS_NOBJ ? (int)(id - ED_BK_PAT0) : -1; }
#define ED_BK_N ((uint32_t)sizeof ED_BK_IDS)
#define ED_BK_MAX ((uint32_t)sizeof proj_wire_u.raw)
#define ED_BK_RAW (proj_wire_u.raw)
_Static_assert(sizeof proj_wire_u.raw >= PT_CAP, "backup staging");
static uint8_t ed_bk_valid, ed_bk_put, ed_bk_id, ed_bk_gen;
static uint32_t ed_bk_len, ed_bk_crc, ed_bk_pos, ed_bk_ms, ed_bk_usb;
static void ed_bk_u32(uint32_t n) { for (uint32_t i = 0; i < 5u; i++) ed_b((n >> (i * 7u)) & 127u); }
static uint32_t ed_bk_r32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28;
}
static void ed_bk_pack(const uint8_t *p, uint32_t n)
{
    while (n) {
        uint32_t k = n > 7u ? 7u : n, mask = 0;
        for (uint32_t i = 0; i < k; i++) mask |= (uint32_t)(p[i] >> 7) << i;
        ed_b(mask);
        for (uint32_t i = 0; i < k; i++) ed_b(p[i]);
        p += k; n -= k;
    }
}
static int ed_bk_mul_ok(const uint8_t *b, uint32_t len)
{
    uint32_t magic, l[2], h, at = MU_HDR, i;
    if (len < MU_HDR || len > MU_OBJ_MAX)
        return 0;
    memcpy(&magic, b, 4);
    l[0] = mu_rd16(b + 4);
    l[1] = mu_rd16(b + 6);
    if (magic != MU_MAGIC || l[0] > MU_REC_MAX || l[1] > MU_REC_MAX || MU_HDR + l[0] + l[1] != len)
        return 0;
    for (h = 0; h < 2u; at += l[h++]) {
        if (!l[h])
            continue;
        if (l[h] < MU_G_AT || !MU_VER_OK(b[at]) || b[at + 1] != P_COUNT)
            return 0;
        for (i = 0; i < PROJ_NAME_LEN; i++)
            if (b[at + MU_NAME_AT + i] && (b[at + MU_NAME_AT + i] < 32u || b[at + MU_NAME_AT + i] > 126u))
                return 0;
    }
    return 1;
}
static int ed_bk_mul_empty(const uint8_t *b) { return !mu_rd16(b + 4) && !mu_rd16(b + 6); }
static int ed_bk_pat_ok(uint32_t o, const uint8_t *b, uint32_t len) { return ps_obj_ok(o, b, len); }
_Static_assert(sizeof(project_t) >= sizeof(persist_t) && __alignof__(project_t) >= __alignof__(persist_t), "the settings record is built in proj_scratch");
static const uint8_t *ed_bk_settings_rec(void)
{
    persist_t *p = (persist_t *)(void *)&proj_scratch;
#if FELUCCA_FLASH
    persist_base(p);
#else
    memset(p, 0, sizeof *p);
#endif
    settings_export(p);
    return (const uint8_t *)p;
}
static const uint8_t *ed_bk_object(uint32_t id, uint32_t *len)
{
    *len = 0;
    if (ed_bk_multi(id) >= 0) {
        uint32_t o = (uint32_t)ed_bk_multi(id), n;
        const uint8_t *p;
#if FELUCCA_FLASH
        st_hdr_t h;
        if (!flash_ok || st_current(OBJ_MULTI0 + o, &h) < 0)
            return ED_BK_RAW;
        n = h.len;
        p = st_buf;
#else
        n = mu_ram_len[o];
        p = mu_ram[o];
#endif
        if (!ed_bk_mul_ok(p, n) || ed_bk_mul_empty(p))
            return ED_BK_RAW;
        *len = n;
        return p;
    }
    if (ed_bk_wt(id) >= 0) {
        uint32_t u = (uint32_t)ed_bk_wt(id);
        const wt_obj_t *o = (wt_used >> u & 1u) ? wt_get(u) : 0;
        if (!o)
            return ED_BK_RAW;
        *len = sizeof(wt_obj_t);
        return (const uint8_t *)o;
    }
    if (ed_bk_pat(id) >= 0) {
        uint32_t o = (uint32_t)ed_bk_pat(id);
        *len = ps_used_len(o);
        return ps_bank[o];
    }
    if (id == 0u) { *len = sizeof(project_store_t); return ED_BK_RAW; }
    if (id == 1u) { *len = sizeof(persist_t); return ed_bk_settings_rec(); }
    if (id >= 2u && id <= 5u)
        return ED_BK_RAW;
    if (id == 8u)
        return ED_BK_RAW;
    if (id >= 32u && id <= 34u)
        return ED_BK_RAW;
    return 0;
}
static const uint8_t *ed_bk_patch(uint32_t k, uint32_t *len)
{
    *len = k < UP_SLOTS ? up_raw_get(k, pt_enc) : 0u;
    return pt_enc;
}
static uint32_t ed_bk_capture(void)
{
    if (ed_flash_stop()) return 3;
    ed_wt_put = 0;
    project_capture(&proj_scratch);
    if (!proj_pack((project_store_t *)ED_BK_RAW, &proj_scratch)) return 2;
    ed_bk_gen = ++proj_wire_gen;
    ed_bk_put = 0; ed_bk_valid = 1; ed_bk_usb = usb.resets;
    return 0;
}
static int ed_bk_panel_valid(const panel_t *p)
{
    uint32_t b = 0, e = 0;
    if (p->magic != PANEL_MAGIC) return 0;
    for (uint32_t i = 0; i < NB; i++) {
        if (p->btn[i] >= NB || (b & (1u << p->btn[i]))) return 0;
        b |= 1u << p->btn[i];
    }
    for (uint32_t i = 0; i < NE; i++) {
        if (p->enc[i] >= NE || (e & (1u << p->enc[i])) || (p->dir[i] != 1 && p->dir[i] != -1)) return 0;
        e |= 1u << p->enc[i];
    }
    return 1;
}
static uint32_t ed_bk_commit(void)
{
    uint8_t *raw = ED_BK_RAW;
    uint32_t obj;
    if (ed_bk_pos != ed_bk_len || st_crc32(raw, ed_bk_len) != ed_bk_crc) return 2;
    if ((ed_bk_id >= 2u && ed_bk_id <= 5u) || ed_bk_id == 8u)
        return 0;
    if (ed_bk_id == 0u) {
        if (ed_bk_len && !proj_import(&proj_scratch, raw, (int)ed_bk_len)) return 2;
        if (ed_bk_len) {
            proj_bound(&proj_scratch);
            if (!proj_pack((project_store_t *)raw, &proj_scratch)) return 2;
            ed_bk_len = sizeof(project_store_t);
        }
        if (!ed_bk_len) return 2;
        return project_restore_runtime(&proj_scratch) ? 2u : 0u;
    } else if (ed_bk_id == 1u) {
        const persist_t *p = (const persist_t *)raw;
        if (ed_bk_len != sizeof *p || p->magic != PERSIST_MAGIC || !palette_stored_ok(p->palette) ||
            !leds_stored_ok(p->zoom) || !hold_stored_ok(p->bold) || p->favorites.filter > 1u || !ed_bk_panel_valid(&p->panel)) return 2;
        obj = OBJ_SETTINGS;
    } else if (ed_bk_multi(ed_bk_id) >= 0) {
        uint32_t o = (uint32_t)ed_bk_multi(ed_bk_id);
        if (!ed_bk_len) {
            uint32_t magic = MU_MAGIC;
            memcpy(raw, &magic, 4);
            memset(raw + 4, 0, 4);
            ed_bk_len = MU_HDR;
        } else if (!ed_bk_mul_ok(raw, ed_bk_len)) return 2;
        if (mu_obj_write(o, ed_bk_len)) return 4;
        mu_obj_read(o);
        mu_note(o);
        sync_reload = 1; ui.force = 1;
        return 0;
    } else if (ed_bk_wt(ed_bk_id) >= 0) {
        uint32_t u = (uint32_t)ed_bk_wt(ed_bk_id);
        if (!ed_bk_len)
            return wt_erase(u) ? 4u : 0u;
        return (uint32_t)wt_store(u, raw, ed_bk_len);
    } else if (ed_bk_pat(ed_bk_id) >= 0) {
        uint32_t o = (uint32_t)ed_bk_pat(ed_bk_id);
        if (!ed_bk_len) {
            ps_reset_obj(o);
            sync_reload = 1; ui.force = 1;
            return 0;
        }
        if (!ed_bk_pat_ok(o, raw, ed_bk_len)) return 2;
#if FELUCCA_FLASH
        if (!flash_ok || st_save(OBJ_PATSLOT0 + o, raw, ed_bk_len)) return 4;
#endif
        memcpy(ps_bank[o], raw, ed_bk_len);
        ps_obj_check(o, (int)ed_bk_len);
        ps_dirty &= (uint8_t)~(1u << o);
        sync_reload = 1; ui.force = 1;
        return 0;
    } else if (ed_bk_id == ED_BK_PATCH) {
        int r = ed_bk_len ? up_put_raw(ed_bk_slot, raw, ed_bk_len) : sl_restore(ed_bk_slot);
        sync_reload = 1; ui.force = 1;
        return r == 0 || r == 3 ? 0u : r == 1 ? 2u : song.playing ? 3u : 4u;
    } else return 1;
#if FELUCCA_FLASH
    if (!flash_ok || st_save(obj, raw, ed_bk_len)) return 4;
#else
    (void)obj;
#endif
    {
        persist_t *q = (persist_t *)(void *)&proj_scratch;
        memcpy(q, raw, sizeof *q);
        settings_import(q, sizeof *q);
        panel_init(); settings_init(); palette_set(settings.palette);
#if FELUCCA_FLASH
        persist_note(q); persist_pending = 0;
#endif
    }
    sync_reload = 1; ui.force = 1;
    return 0;
}
static int proj_store_len(uint32_t len) { return len == sizeof(project_store_t); }
static uint32_t ed_bk_write(const uint8_t *a, uint32_t n)
{
    if (n < 2u || a[0] > 3u || (a[1] > 5u && a[1] != 8u && a[1] != ED_BK_PATCH && ed_bk_multi(a[1]) < 0 && ed_bk_pat(a[1]) < 0 && ed_bk_wt(a[1]) < 0)) return 1;
    if (a[0] == 0u) {
        if (n != (a[1] == ED_BK_PATCH ? 13u : 12u) || a[6] > 15u || a[11] > 15u) return 1;
        uint32_t len = ed_bk_r32(a + 2);
        if (len > ED_BK_MAX || (a[1] == 0u && !proj_store_len(len)) ||
            (a[1] == 1u && len != sizeof(persist_t)) ||
            (a[1] == ED_BK_PATCH && (a[12] >= UP_SLOTS || (len && (len < PT_FIX || len > PT_WORST)))) ||
            (ed_bk_multi(a[1]) >= 0 && len && (len < MU_HDR || len > MU_OBJ_MAX)) ||
            (ed_bk_pat(a[1]) >= 0 && len && (len < PS_HDR || len > PS_OBJ_MAX)) ||
            (ed_bk_wt(a[1]) >= 0 && len && len != sizeof(wt_obj_t))) return 1;
        if (ed_flash_stop()) return 3;
        ed_wt_put = 0;
        ed_bk_valid = 0; ed_bk_put = 1; ed_bk_id = a[1]; ed_bk_len = len; ed_bk_gen = ++proj_wire_gen;
        ed_bk_slot = a[1] == ED_BK_PATCH ? a[12] : 0u;
        ed_bk_crc = ed_bk_r32(a + 7); ed_bk_pos = 0;
        ed_bk_usb = usb.resets; ed_bk_ms = fm1_ms;
        return 0;
    }
    if (!ed_bk_put || ed_bk_id != a[1] || ed_bk_usb != usb.resets || fm1_ms - ed_bk_ms > 15000u ||
        ed_bk_gen != proj_wire_gen) {
        ed_bk_put = 0; return 5;
    }
    ed_bk_ms = fm1_ms;
    if (a[0] == 3u) { ed_bk_put = 0; return n == 2u ? 0u : 1u; }
    if (a[0] == 2u) {
        if (n != 2u) return 1;
        if (ed_flash_stop()) return 3;
        uint32_t rc = ed_bk_commit(); ed_bk_put = 0; return rc;
    }
    if (n < 9u || a[6] > 15u || ed_bk_r32(a + 2) != ed_bk_pos) return 1;
    uint32_t count = ed_unpack7(a + 7, n - 7u, ed_smp_buf, 256u);
    if (!count || count > ed_bk_len - ed_bk_pos) return 1;
    if (ed_flash_stop()) return 3;
    memcpy(ED_BK_RAW + ed_bk_pos, ed_smp_buf, count); ed_bk_pos += count;
    return 0;
}
static int ed_backup_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd == ED_BACKUP_LIST && n == 1u) {
        uint32_t pg = a[0], rc = pg >= 1u && pg <= UP_SLOTS / ED_BK_PPAGE ? 0u : 1u, k, cnt = 0;
        if (!rc && (!ed_bk_valid || ed_bk_usb != usb.resets))
            rc = 5u;
        else if (!rc && transport_busy())
            rc = 3u;
        if (!rc)
            for (k = (pg - 1u) * ED_BK_PPAGE; k < pg * ED_BK_PPAGE; k++)
                cnt += (uint32_t)up_used(k);
        ed_b(1); ed_b(rc); ed_b(rc ? 0u : cnt);
        if (!rc)
            for (k = (pg - 1u) * ED_BK_PPAGE; k < pg * ED_BK_PPAGE; k++)
                if (up_used(k)) {
                    uint32_t len;
                    const uint8_t *p = ed_bk_patch(k, &len);
                    ed_b(k); ed_bk_u32(len); ed_bk_u32(st_crc32(p, len));
                }
        return 1;
    }
    if (cmd == ED_BACKUP_LIST) {
        uint32_t rc = n ? 1u : ed_bk_capture();
        ed_b(1); ed_b(rc); ed_b(rc ? 0u : ED_BK_N);
        if (!rc) for (uint32_t i = 0; i < ED_BK_N; i++) {
            uint32_t len;
            const uint8_t *p = ed_bk_object(ED_BK_IDS[i], &len);
            ed_b(ED_BK_IDS[i]); ed_bk_u32(len); ed_bk_u32(st_crc32(p, len));
            fm1_wdt_feed();
        }
        return 1;
    }
    if (cmd == ED_BACKUP_GET) {
        uint32_t len = 0, off = n >= 6u ? ed_bk_r32(a + 1) : 0u;
        int isp = n && a[0] == ED_BK_PATCH;
        uint32_t count = n == (isp ? 9u : 8u) ? (uint32_t)a[6] | (uint32_t)a[7] << 7 : 0u;
        const uint8_t *p = !n ? 0 : isp ? (n == 9u && a[8] < UP_SLOTS ? ed_bk_patch(a[8], &len) : 0) : ed_bk_object(a[0], &len);
        uint32_t rc = (!ed_bk_valid || ed_bk_usb != usb.resets || (n && !a[0] && ed_bk_gen != proj_wire_gen)) ? 5u : transport_busy() ? 3u :
            n != (isp ? 9u : 8u) || a[5] > 15u || !p || !count || count > 256u || off > len || count > len - off ? 1u : 0u;
        ed_b(n ? a[0] : 127u); ed_b(rc); ed_bk_u32(off); ed_b(rc ? 0u : count & 127u); ed_b(rc ? 0u : count >> 7);
        if (!rc) ed_bk_pack(p + off, count);
        return 1;
    }
    if (cmd == ED_BACKUP_PUT) {
        uint32_t rc = ed_bk_write(a, n);
        ed_b(n ? a[0] : 127u); ed_b(n >= 2u ? a[1] : 127u); ed_b(rc);
        return 1;
    }
    return 0;
}

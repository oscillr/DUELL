/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef WT_HOST_STUB
#define wt_get wt_get_store
#elif !FELUCCA_FLASH
static wt_obj_t wt_ram[WV_NU];
#endif
static const wt_obj_t *wt_get(uint32_t u)
{
#if FELUCCA_FLASH
    st_hdr_t h;
    const wt_obj_t *o = (const wt_obj_t *)(const void *)st_buf;
    return flash_ok && st_current(OBJ_WTAB0 + u, &h) >= 0 && h.len == sizeof *o && wt_obj_ok(st_buf, sizeof *o) ? o : 0;
#else
    return (wt_used >> u & 1u) ? &wt_ram[u] : 0;
#endif
}
static void wt_boot(void)
{
    uint32_t u;
    wt_used = 0;
    for (u = 0; u < WV_NU; u++) {
#if FELUCCA_FLASH
        wt_used |= (uint8_t)((wt_get(u) != 0) << u);
#else
        memset(&wt_ram[u], 0, sizeof wt_ram[u]);
#endif
    }
    wt_names();
}

static int wt_store(uint32_t u, const uint8_t *obj, uint32_t len)
{
    if (u >= WV_NU || !wt_obj_ok(obj, len))
        return 2;
#if FELUCCA_FLASH
    if (!flash_ok || st_save(OBJ_WTAB0 + u, obj, len))
        return 4;
#endif
#if !FELUCCA_FLASH
    memcpy(&wt_ram[u], obj, len);
#endif
    wt_used |= (uint8_t)(1u << u);
    wt_changed(u);
    return 0;
}

static int wt_erase(uint32_t u)
{
    if (u >= WV_NU)
        return 2;
#if FELUCCA_FLASH
    if (!flash_ok || st_wipe(OBJ_WTAB0 + u))
        return 4;
#endif
#if !FELUCCA_FLASH
    memset(&wt_ram[u], 0, sizeof wt_ram[u]);
#endif
    wt_used &= (uint8_t)~(1u << u);
    wt_changed(u);
    return 0;
}

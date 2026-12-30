/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static uint8_t flash_ok;
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    uint8_t *d = dst;
#if DUELL_TWOCORE
    tc_flash_park();
#endif
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
static void audio_silence(void)
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}
static uint8_t st_ducks;
static void st_duck_begin(void)
{
    if (!st_ducks++)
        audio_duck();
}
static void st_duck_end(void)
{
    if (st_ducks && !--st_ducks)
        audio_unduck();
}
#define ST_DUCK_BEGIN() st_duck_begin()
#define ST_DUCK_END() st_duck_end()
#if FL_LED_STEPS
static void st_led_snapshot(void)
{
    uint32_t f, c;
    for (f = 0; f < FL_LED_FR; f++) {
        fm1__mid_ph = (uint8_t)(fm1__mid_ph + 1u >= fm1__mid_n ? 0u : fm1__mid_ph + 1u);
        fm1__keys_frame();
        for (c = 0; c < FM1_NCOL; c++)
            fl_led_pic[f][c] = (uint8_t)FM1__LIT(c);
    }
}
#endif
static int st_erase_hw(uint32_t off, uint32_t *took)
{
#if FL_LED_STEPS
    st_led_snapshot();
    fl_led_c0 = fm1__tick_col;
    return fl_erase4k_led(off, took);
#else
    fm1__led_lines(0);
    return FL_FAR(fl_erase4k_ram)(off, took);
#endif
}
static int st_erase(uint32_t off)
{
    uint32_t took = 0, f;
    int rc;
#if DUELL_TWOCORE
    tc_flash_park();
#endif
    if (!FL_STORE_OK(off, 0x1000u))
        return -8;
    st_duck_begin();
    f = irq_save();
    audio_silence();
    rc = st_erase_hw(off, &took);
    irq_restore(f);
    st_duck_end();
    felucca_dbg.erase_last_us = took;
    felucca_dbg.erases++;
    if (took > felucca_dbg.erase_max_us)
        felucca_dbg.erase_max_us = took;
    return rc;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    int rc = 0, burst = n > 256u;
#if DUELL_TWOCORE
    tc_flash_park();
#endif
    if (!FL_STORE_OK(off, n))
        return -8;
    if (burst)
        st_duck_begin();
    while (n && !rc) {
        uint32_t k = 256u - (off & 0xFFu), took = 0, f;
        k = k > n ? n : k;
        f = irq_save();
        rc = FL_FAR(fl_prog_ram)(off, s, k, &took);
        irq_restore(f);
        if (took > felucca_dbg.prog_max_us)
            felucca_dbg.prog_max_us = took;
        off += k;
        s += k;
        n -= k;
    }
    if (burst)
        st_duck_end();
    return rc;
}

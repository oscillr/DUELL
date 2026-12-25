/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static int32_t master_knob = 512 * 16;
#if BOARD_SMK37
static void master_poll(void)
{
    uint32_t v = smk_volume(), g = v >= 100u ? MASTER_TOP * 16u : master_of_knob16(v * 1016u * 16u / 100u);
    (void)master_knob;
    master_g16 = g;
    song.master_q12 = g >> 4;
}
static void master_boot(void) { master_poll(); }
#else
static void master_poll(void)
{
#if DUELL_VELO
    static uint32_t seen;
    int32_t a = fm1_an.pot_n != seen ? fm1_an.pot : -1;
    seen = fm1_an.pot_n;
#else
    int32_t a = fm1_adc_read(FM1_ADC_MASTER);
#endif
    if (a >= 0) {
        master_knob += (a * 16 - master_knob) / 8;
        uint32_t g = master_of_knob16((uint32_t)master_knob);
        master_g16 = g;
        song.master_q12 = g >> 4;
    }
}
static void master_boot(void)
{
    uint32_t i;
    (void)fm1_adc_read(FM1_ADC_MASTER);
    for (i = 0; i < 3u; i++) {
        int32_t a = fm1_adc_read(FM1_ADC_MASTER);
        if (a >= 0) {
            master_knob = a * 16;
            master_g16 = master_of_knob16((uint32_t)a * 16u);
            song.master_q12 = master_g16 >> 4;
            return;
        }
    }
}
#endif

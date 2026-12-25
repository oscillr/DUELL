/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { ED_LEARN_GET = 78, ED_LEARN_SET };
static void ed_learn_list(void)
{
    uint32_t i, cc, l;
    ed_b(ML_N);
    for (i = 0; i < ML_N; i++) {
        cc = ml_nth(i);
        l = cc < MAP_N ? map_line(cc) : MAP_EMPTY;
        if (cc >= MAP_N || MAP_TARGET(l) >= P_COUNT) {
            ed_b(0); ed_b(0); ed_b(0); ed_b(0);
            continue;
        }
        ed_b(1); ed_b(cc); ed_b(MAP_RULE(l)); ed_b(MAP_TARGET(l));
    }
}
static uint32_t ed_map_save(void);
static int ed_learn_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t rc = 1, ch = 0;
    char who[40];
    who[0] = 0;
    if (cmd == ED_LEARN_GET) {
        ed_learn_list();
        return 1;
    }
    if (cmd != ED_LEARN_SET)
        return 0;
    if ((n == 4u || (n == 5u && a[4] <= 1u)) && a[0] == 0u) {
        rc = ml_learn_f(a[1], a[2], a[3], n == 5u ? a[4] : 0u, who);
        rc = rc == 1u ? 0u : rc == 3u ? 6u : rc ? 1u : 5u;
        ch = !rc;
    } else if (n == 2u && a[0] == 1u) {
        rc = 0;
        ch = (uint32_t)ml_drop(a[1], NTRK, P_COUNT);
    } else if (n == 1u && a[0] == 2u) {
        rc = 0;
        ch = (uint32_t)ml_clear_all();
    }
    if (ch) {
        ui.force = 1;
        ui.foot_sig = 0;
    }
    ed_b(rc ? rc : ed_map_save());
    ed_learn_list();
    if (rc == 6u)
        ed_str(who, 40);
    return 1;
}

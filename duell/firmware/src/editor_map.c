/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
enum { ED_MAP_GET = 85, ED_MAP_SET, ED_MAP_ARM, ED_MAP_RESET };
static void ed_map_line(uint32_t l)
{
    ed_b(l);
    ed_b(l >> 7);
    ed_b(l >> 14);
}
static uint32_t ed_map_save(void)
{
    uint32_t rc = ed_ui_save();
#if FELUCCA_FLASH
    if (!rc && persist_saved_map != persist_map_crc(midi_map))
        rc = 3;
#endif
    return rc;
}
static int ed_map_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t i, rc, code, cc;
    char who[40];
    if (cmd < ED_MAP_GET || cmd > ED_MAP_RESET)
        return 0;
    who[0] = 0;
    if (cmd == ED_MAP_GET) {
        if (n == 1u && a[0] < 4u) {
            ed_b(a[0]);
            ed_b(MAP_REC_VER);
            for (i = 0; i < 32u; i++)
                ed_map_line(map_line(32u * a[0] + i));
        } else if (n == 3u && a[0] == 4u) {
            map_info_t r;
            code = a[1] | (uint32_t)a[2] << 7;
            ed_b(4); ed_b(a[1]); ed_b(a[2]);
            if (map_code_ok(code)) {
                map_target_info(code, TSEL, &r);
                ed_b(r.kind); ed_b(r.saved); ed_b(r.automation); ed_b(r.inert);
                map_name(MAP_LINE(code, MAP_R_CHANNEL, MAP_W_TYPED), who);
                ed_str(who, 40);
            } else {
                ed_b(0); ed_b(0); ed_b(0); ed_b(0);
                ed_str("", 1);
            }
        } else {
            ed_b(n ? a[0] : 0x7Fu);
        }
        return 1;
    }
    if (cmd == ED_MAP_SET) {
        rc = MAP_E_BAD;
        cc = n >= 2u ? a[1] : 0u;
        if (n == 6u && a[0] == 0u && a[5] <= 1u)
            rc = map_set(cc, a[2] | (uint32_t)a[3] << 7, a[4], MAP_W_TYPED, a[5], who);
        else if (n == 2u && a[0] == 1u)
            rc = map_clear(cc);
        if (!rc) {
            ui.force = 1;
            ui.foot_sig = 0;
        }
        ed_b(rc);
        ed_b(rc ? 0u : ed_map_save());
        ed_b(cc);
        ed_map_line(map_line(cc));
        ed_str(who, 40);
        return 1;
    }
    if (cmd == ED_MAP_ARM) {
        rc = 3;
        if (!n) {
            ml_off();
            rc = 0;
        } else if (n == 3u) {
            code = a[0] | (uint32_t)a[1] << 7;
            if (map_code_ok(code) && a[2] < 4u && map_rule_ok(code, a[2])) {
                ml_arm_row(code, a[2]);
                rc = 0;
            }
        }
        ed_b(rc);
        return 1;
    }
    if (n)
        ed_b(3);
    else {
        map_reset();
        ui.force = 1;
        ui.foot_sig = 0;
        ed_b(0);
        ed_b(ed_map_save());
    }
    return 1;
}

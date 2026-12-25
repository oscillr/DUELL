/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { ED_MENU_DESC = 72, ED_MENU_SET };
#define ED_MODS 0x60u
#define ED_BM 0x64u
#define ED_BM_TAB "MASTER"
#define ED_CP 0x68u
#define ED_SC 0x6Cu
#define ED_MS 0x70u
#define ED_CHS (ED_MS + 1u)
#define ED_AW (ED_MS + 2u)
#define ED_SCL (ED_MS + 3u)
#if FELUCCA_CDC
#define ED_ROW_SERIAL(row) ((row) == MI_SERIAL)
#else
#define ED_ROW_SERIAL(row) 0
#endif
enum { EDM_ENUM, EDM_INT, EDM_TENTHS };
static const uint8_t ED_MENU[][2] = {
    {MI_MODE, 58}, {MI_XFADE, 62}, {MI_SPLIT, 63},
    {MI_MODERECALL, 27},
#if DUELL_VELO
    {MI_KEYVEL, 44}, {MI_AFTERT, 45},
#endif
#if SMK_SCREEN
    {MI_PADWAIT, 70}, {MI_PADSTR, 71},
#endif
    {MI_TUNE, 22},
    {MI_CLICK, 12}, {MI_CLKLVL, 13}, {MI_COUNTIN, 14}, {MI_CHADD, 20}, {MI_PREVIEW, 19},
    {MI_RSMART, 59}, {MI_RARP, 60}, {MI_RPITCH, 61},
    {MI_PERFK2, 47}, {MI_PERFK3, 48}, {MI_PERFK4, 49},
    {MI_QMAC1, 50}, {MI_QMAC2, 51}, {MI_QMAC3, 52}, {MI_QMAC4, 53},
    {MI_PERFLEAVE, 32},
    {ED_SCL + 0u, 66}, {ED_SCL + 1u, 67}, {ED_SCL + 2u, 68},
    {MI_CHORDS, 69},
    {ED_MODS + 0u, 28}, {ED_MODS + 1u, 29},
    {ED_MODS + 2u, 30}, {ED_MODS + 3u, 31},
    {MI_P1CH, 55}, {MI_P2CH, 56}, {MI_MIDIIN, 57}, {MI_EXTSS, 72}, {MI_MIDIPRE, 54},
    {ED_SC + 0u, 38}, {ED_SC + 1u, 39},
    {ED_SC + 2u, 40}, {ED_SC + 3u, 41},
    {MI_COLOR, 0}, {MI_LEDS, 4}, {MI_SCLLED, 16}, {MI_ANIM, 3}, {MI_SCROFF, 17},
    {MI_ACCEL, 6}, {MI_HOLD, 5},
    {MI_HOMEPG, 25}, {MI_RESTORE, 15},
#if FELUCCA_CDC
    {MI_SERIAL, 11},
#endif
    {ED_BM, 33},
    {ED_CP + 0u, 34}, {ED_CP + 1u, 35},
    {ED_CP + 2u, 36}, {ED_CP + 3u, 37},
    {ED_MS + 0u, 42},
    {ED_CHS, 64},
    {ED_AW, 65},
};
_Static_assert(MI_COUNT < ED_MODS && ED_MODS + 4u <= ED_BM && ED_BM < ED_CP && ED_CP + 4u <= ED_SC && ED_SC + 4u <= ED_MS, "editor_menu.c: the MODULES rows, BASS MONO, COMP, SIDECHAIN and WIDTH are no MI_ row");
#define ED_MENU_N NELEM(ED_MENU)

static uint32_t ed_menu_save(void)
{
    settings_save();
#if FELUCCA_FLASH
    if (!flash_ok || persist_pending == 2u) return 3;
    if (persist_pending == 1u) return 4;
    {
        persist_t p;
        persist_base(&p);
        settings_export(&p);
        return persist_is_saved(&p) ? 0u : 3u;
    }
#else
    return 3;
#endif
}

static uint32_t ed_menu_defer(void)
{
#if FELUCCA_FLASH
    persist_t p;
    if (!flash_ok || persist_pending == 2u)
        return 3;
    persist_base(&p);
    settings_export(&p);
    if (persist_is_saved(&p))
        return persist_pending ? 4u : 0u;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    return 4;
#else
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    return 3;
#endif
}

static int ed_menu_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t i, row, k;
    int32_t v, lo;
    if (cmd == ED_MENU_DESC) {
        ed_b(a[0]);
        if (a[0] >= ED_MENU_N) {
            ed_b(127);
            return 1;
        }
        row = ED_MENU[a[0]][0];
        if (row == ED_BM) {
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(song.bm > 0 && song.bm <= (int16_t)BM_N ? song.bm : 0);
            ed_v(0);
            ed_v((int32_t)BM_N);
            ed_str("BASS MONO", PV_LEN);
            for (i = 0; i <= BM_N; i++)
                ed_str(N_BM[i], PV_LEN);
            ed_b(MTAB_COUNT + 1u);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row == ED_CHS) {
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(song.chs ? 1 : 0);
            ed_v(0);
            ed_v(1);
            ed_str(GP[G_CHS].label, PV_LEN);
            ed_str("OFF", PV_LEN);
            ed_str("ON", PV_LEN);
            ed_b(MTAB_COUNT + 1u);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row == ED_AW) {
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_INT);
            ed_v(song.ms[1]);
            ed_v(0);
            ed_v(GP[G_AW].max);
            ed_str(GP[G_AW].label, PV_LEN);
            ed_str("%", PV_LEN);
            ed_b(MTAB_COUNT + 1u);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row >= ED_SCL && row < ED_SCL + 3u) {
            static const char *const ED_SCL_LB[3] = {"SCALE", "ROOT", "OFF-SCALE"};
            k = row - ED_SCL;
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(k == 0u ? scale_g : k == 1u ? root_g : offscale_g == OS_PLAY ? 1 : 0);
            ed_v(0);
            ed_v(k == 0u ? SCALE_D.max : k == 1u ? 11 : 1);
            ed_str(ED_SCL_LB[k], PV_LEN);
            for (i = 0; i <= (k == 0u ? (uint32_t)SCALE_D.max : k == 1u ? 11u : 1u); i++) {
                char nm[PV_LEN];
                uint32_t j;
                str_cpy(nm, k == 0u ? val_shown(&SCALE_D, N_SCALE[i]) : k == 1u ? N_NOTE[i] : N_OFFSCALE[i], PV_LEN);
                for (j = 0; nm[j]; j++)
                    if (nm[j] == '\n')
                        nm[j] = ' ';
                ed_str(nm, PV_LEN);
            }
            ed_b(MTAB_PLAYING);
            ed_str(MTAB_NAME[MTAB_PLAYING], PV_LEN);
            return 1;
        }
        if (row >= ED_MS) {
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_INT);
            ed_v(song.ms[0]);
            ed_v(0);
            ed_v(GP[G_WD].max);
            ed_str(GP[G_WD].label, PV_LEN);
            ed_str("%", PV_LEN);
            ed_b(MTAB_COUNT + 1u);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row >= ED_SC) {
            k = row - ED_SC;
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_INT);
            ed_v((int32_t)sc_get(k) + ((k & 1u) ? 0 : 1));
            ed_v((k & 1u) ? 0 : 1);
            ed_v((k & 1u) ? 127 : 16);
            ed_str(k == 0u ? "P1 CH" : k == 1u ? "P1 NOTE" : k == 2u ? "P2 CH" : "P2 NOTE", PV_LEN);
            ed_str("", PV_LEN);
            ed_b(MTAB_SCHAIN);
            ed_str(MTAB_NAME[MTAB_SCHAIN], PV_LEN);
            return 1;
        }
        if (row >= ED_CP) {
            char nm[PV_LEN + 8], u[8];
            const char *unit;
            k = row - ED_CP;
            ed_b(ED_MENU[a[0]][1]);
            ed_b(k == 1u ? EDM_ENUM : EDM_INT);
            ed_v(song.cp[k] + (k == 0u ? -40 : 0));
            ed_v(k == 0u ? -40 : 0);
            ed_v(GP[G_CT + k].max - (k == 0u ? 40 : 0));
            ed_str(GP[G_CT + k].label, PV_LEN);
            if (k == 0u) {
                ed_str("dB", PV_LEN);
            } else if (k != 1u) {
                ed_str("", PV_LEN);
            } else {
                for (i = 0; i <= (uint32_t)GP[G_CT + k].max; i++) {
                    unit = "";
                    param_format(&GP[G_CT + k], (int32_t)i, nm, &unit);
                    str_cpy(u, unit, 8);
                    if (u[0] && u[0] != ':')
                        str_cpy(nm + str_len(nm), " ", 2), str_cpy(nm + str_len(nm), u, 6);
                    ed_str(nm, PV_LEN + 8);
                }
            }
            ed_b(MTAB_COUNT + 1u);
            ed_str(ED_BM_TAB, PV_LEN);
            return 1;
        }
        if (row >= ED_MODS) {
            k = row - ED_MODS;
            ed_b(ED_MENU[a[0]][1]);
            ed_b(EDM_ENUM);
            ed_v(k < 2u ? (int32_t)mods_run_get(k) : (int32_t)!((mods_get() >> k) & 1u));
            ed_v(0);
            ed_v(k < 2u ? 2 : 1);
            ed_str(MODS_NAME[k], PV_LEN);
            ed_str("OFF", PV_LEN);
            if (k < 2u) {
                ed_str("FOLLOWS PATCH", PV_LEN);
                ed_str("KEEPS RUNNING", PV_LEN);
            } else {
                ed_str("ON", PV_LEN);
            }
            ed_b(MTAB_MODULES);
            ed_str(MTAB_NAME[MTAB_MODULES], PV_LEN);
            return 1;
        }
        k = menu_n(row);
        lo = row == MI_TUNE ? TUNE_MIN : 0;
        ed_b(ED_MENU[a[0]][1]);
        ed_b(row == MI_TUNE ? EDM_TENTHS : row == MI_XFADE || row == MI_SPLIT ? EDM_INT : EDM_ENUM);
        ed_v((int32_t)menu_get(row) + lo);
        ed_v(lo);
        ed_v((int32_t)k - 1 + lo);
        ed_str(MI_NAME[row], PV_LEN);
        if (row == MI_TUNE)
            ed_str("Hz", PV_LEN);
        else if (row == MI_XFADE || row == MI_SPLIT)
            ed_str(row == MI_XFADE ? "%" : "", PV_LEN);
        else
            for (i = 0; i < k; i++)
                ed_str(menu_vname(row, i), PV_LEN);
        ed_b(MI_TAB[row]);
        ed_str(MTAB_NAME[MI_TAB[row]], PV_LEN);
        return 1;
    }
    if (cmd != ED_MENU_SET)
        return 0;
    (void)n;
    v = ed_rv(a + 1);
    for (i = 0; i < ED_MENU_N && ED_MENU[i][1] != a[0]; i++)
        ;
    if (i == ED_MENU_N) {
        ed_b(1); ed_b(a[0]); ed_v(v);
        return 1;
    }
    row = ED_MENU[i][0];
    if (row == ED_BM) {
        ms_sync();
        song.bm = (int16_t)clamp(v, 0, (int32_t)BM_N);
        ms_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.bm);
        return 1;
    }
    if (row == ED_CHS) {
        song.chs = (int16_t)clamp(v, 0, 1);
        ed_b(0);
        ed_b(a[0]);
        ed_v(song.chs);
        return 1;
    }
    if (row == ED_AW) {
        ms_sync();
        song.ms[1] = (int16_t)clamp(v, 0, GP[G_AW].max);
        ms_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.ms[1]);
        return 1;
    }
    if (row >= ED_SCL && row < ED_SCL + 3u) {
        k = row - ED_SCL;
        if (k == 0u)
            scale_g = (int16_t)clamp(v, 0, SCALE_D.max);
        else if (k == 1u)
            root_g = (int16_t)clamp(v, 0, 11);
        else
            offscale_g = (uint8_t)(v ? OS_PLAY : OS_SNAP);
        ui.force = 1;
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(k == 0u ? scale_g : k == 1u ? root_g : offscale_g == OS_PLAY ? 1 : 0);
        return 1;
    }
    if (row >= ED_MS) {
        ms_sync();
        song.ms[0] = (int16_t)clamp(v, 0, GP[G_WD].max);
        ms_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.ms[0]);
        return 1;
    }
    if (row >= ED_SC) {
        k = row - ED_SC;
        sc_put(k, (uint32_t)clamp(v - ((k & 1u) ? 0 : 1), 0, (k & 1u) ? 127 : 15));
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v((int32_t)sc_get(k) + ((k & 1u) ? 0 : 1));
        return 1;
    }
    if (row >= ED_CP) {
        k = row - ED_CP;
        song.cp[k] = (int16_t)clamp(v + (k == 0u ? 40 : 0), 0, GP[G_CT + k].max);
        cmp_sync();
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(song.cp[k] + (k == 0u ? -40 : 0));
        return 1;
    }
    if (row >= ED_MODS) {
        k = row - ED_MODS;
        if (k < 2u)
            mods_run_put(k, (uint32_t)clamp(v, 0, 2));
        else
            mods_put(1u << k, v <= 0);
        ed_b(ed_menu_defer());
        ed_b(a[0]);
        ed_v(k < 2u ? (int32_t)mods_run_get(k) : (int32_t)!((mods_get() >> k) & 1u));
        return 1;
    }
    lo = row == MI_TUNE ? TUNE_MIN : 0;
    menu_put(row, (uint32_t)(clamp(v, lo, lo + (int32_t)menu_n(row) - 1) - lo));
#if FELUCCA_CDC
    if (row == MI_SERIAL)
        menu_serial_at = fm1_ms | 1u;
#endif
    ui.force = 1;
    ed_b(MI_PROJECT(row) ? 0u : menu_n(row) == 2u || ED_ROW_SERIAL(row) ? ed_menu_save() : ed_menu_defer());
    ed_b(a[0]);
    ed_v((int32_t)menu_get(row) + lo);
    return 1;
}

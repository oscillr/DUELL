/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { MI_MODE, MI_XFADE, MI_SPLIT, MI_MODERECALL,
#if DUELL_VELO
       MI_KEYVEL,
       MI_AFTERT,
#endif
#if SMK_SCREEN
       MI_PADWAIT, MI_PADSTR,
#endif
       MI_TUNE,
       MI_CLICK, MI_CLKLVL, MI_COUNTIN, MI_CHADD, MI_PREVIEW,
       MI_RSMART, MI_RARP, MI_RPITCH,
       MI_PERFK1, MI_PERFK2, MI_PERFK3, MI_PERFK4,
#if SMK_SCREEN
       MI_PK1, MI_PK2, MI_PK3, MI_PK4, MI_PK5, MI_PK6, MI_PK7, MI_PK8,
#endif
       MI_QMAC1, MI_QMAC2, MI_QMAC3, MI_QMAC4,
       MI_PERFLEAVE,
       MI_CHORDS,
       MI_ARP, MI_SEQ, MI_SENDS, MI_PFX,
       MI_P1CH, MI_P2CH, MI_MIDIIN,
#if FELUCCA_USB_HOST
       MI_USBHOST,
#endif
       MI_EXTSS,
       MI_MIDIPRE,
       MI_MLEARN, MI_SCHAIN,
       MI_COLOR, MI_LEDS, MI_SCLLED, MI_ANIM, MI_SCROFF, MI_NOTESLEFT, MI_CPU,
       MI_ACCEL, MI_HOLD,
       MI_HOMEPG, MI_RESTORE, MI_PANEL,
#if FELUCCA_CDC
       MI_SERIAL,
#endif
#if DUELL_TEST_MODE
       MI_TEST,
#endif
       MI_GUIDE,
       MI_ABOUT, MI_ERASE,
       MI_SC1CH, MI_SC1NT, MI_SC2CH, MI_SC2NT,
       MI_COUNT };
static int menu_valued(uint32_t row);
#if DUELL_TEST_MODE
#define MI_READONLY(row) ((row) == MI_TEST || (row) == MI_GUIDE || (row) == MI_ABOUT)
#else
#define MI_READONLY(row) ((row) == MI_GUIDE || (row) == MI_ABOUT)
#endif
#define MI_OPENS(row) ((row) == MI_SCHAIN || (row) == MI_MLEARN)
static int menu_valued(uint32_t row) { return row < MI_COUNT && row != MI_PANEL && row != MI_ERASE && !MI_READONLY(row) && !MI_OPENS(row); }
#define MI_PROJECT(row) ((row) == MI_TUNE || (row) == MI_MIDIIN || ((row) >= MI_MODE && (row) <= MI_SPLIT) || ((row) >= MI_RSMART && (row) <= MI_RPITCH))
static const char *const MI_NAME[MI_COUNT] = {"MODE", "XFADE", "SPLIT", "MULTI LOAD",
#if DUELL_VELO
                                              "KEY VELOCITY", "AFTERTOUCH",
#endif
#if SMK_SCREEN
                                              "PAD WAIT", "PAD STRENGTH",
#endif
                                              "TUNE",
                                              "CLICK", "CLICK LEVEL", "COUNT-IN", "STEP KEYS", "STEP PREVIEW",
                                              "MORPH SMART", "MORPH ARP", "MORPH PITCH",
                                              "PERFORM K1", "PERFORM K2", "PERFORM K3", "PERFORM K4",
#if SMK_SCREEN
                                              "PERFORM KNOB 1", "PERFORM KNOB 2", "PERFORM KNOB 3", "PERFORM KNOB 4", "PERFORM KNOB 5", "PERFORM KNOB 6", "PERFORM KNOB 7", "PERFORM KNOB 8",
#endif
                                              "QUICK K1", "QUICK K2", "QUICK K3", "QUICK K4",
                                              "PERF LEAVE",
                                              "CHORDS", "ARP", "SEQ", "SENDS", "PART FX",
                                              "PART 1 CHANNEL", "PART 2 CHANNEL", "MIDI IN",
#if FELUCCA_USB_HOST
                                              "USB HOST",
#endif
                                              "MIDI START/STOP", "MIDI PRESET", "MIDI LEARN", "SIDECHAIN",
                                              "COLOR", "LEDS", "SCALE LEDS", "ANIMATION", "SCREEN OFF", "NOTES LEFT", "CPU METER",
                                              "KNOB ACCEL", "BUTTON HOLD",
                                              "HOME OPENS", "RESTORE LAST", "BUTTON MAP",
#if FELUCCA_CDC
                                              "USB SERIAL",
#endif
#if DUELL_TEST_MODE
                                              "TEST",
#endif
#if DUELL_BENCH
                                              "BENCH",
#else
                                              "GUIDE",
#endif
                                              "ABOUT", "ERASE DATA",
                                              "PART 1 CHANNEL", "PART 1 NOTE", "PART 2 CHANNEL", "PART 2 NOTE"};
static const char *const MI_LABEL[MI_COUNT] = {
    [MI_LEDS] = "LIGHTS", [MI_SCLLED] = "SCALE LIGHTS", [MI_PERFLEAVE] = "LEAVING PERFORM",
    [MI_ACCEL] = "KNOB ACCELERATION",
    [MI_MODERECALL] = "MULTI LOAD\n", [MI_RESTORE] = "RESTORE LAST\n",
    [MI_PERFK2] = "PERFORM KNOB 2", [MI_PERFK3] = "PERFORM KNOB 3", [MI_PERFK4] = "PERFORM KNOB 4",
    [MI_RSMART] = "SMART", [MI_RARP] = "ARP", [MI_RPITCH] = "PITCH",
#if SMK_SCREEN
    [MI_PK1] = "KNOB 1\nOR NOTE REPEAT HELD + A KNOB",
    [MI_PK2] = "KNOB 2", [MI_PK3] = "KNOB 3", [MI_PK4] = "KNOB 4",
    [MI_PK5] = "KNOB 5", [MI_PK6] = "KNOB 6", [MI_PK7] = "KNOB 7", [MI_PK8] = "KNOB 8",
#endif
    [MI_QMAC1] = "QUICK MACRO\nKNOB 1", [MI_QMAC2] = "QUICK MACRO\nKNOB 2", [MI_QMAC3] = "QUICK MACRO\nKNOB 3", [MI_QMAC4] = "QUICK MACRO\nKNOB 4",
#if FELUCCA_CDC
    [MI_SERIAL] = "USB SERIAL\nDEVELOPER CONSOLE"
#endif
};
static const char *menu_label(uint32_t row)
{
    return row >= MI_COUNT ? "" : MI_LABEL[row] ? MI_LABEL[row] : MI_NAME[row];
}
enum { MTAB_PLAYING, MTAB_RECORDING, MTAB_MORPH, MTAB_PERFORM, MTAB_MODULES, MTAB_MIDI, MTAB_SYSTEM, MTAB_SCHAIN, MTAB_COUNT };
#define MTAB_LIST MTAB_SCHAIN
#define MPAGE_UNITS 8u
static const char *const MTAB_NAME[MTAB_COUNT] = {"PLAYING", "RECORDING", "MORPH", "PERFORM", "MODULES", "MIDI", "SYSTEM", "SIDECHAIN"};
static const uint8_t MI_TAB[MI_COUNT] = {
    MTAB_PLAYING, MTAB_PLAYING, MTAB_PLAYING, MTAB_PLAYING,
#if DUELL_VELO
    MTAB_PLAYING, MTAB_PLAYING,
#endif
#if SMK_SCREEN
    MTAB_PLAYING, MTAB_PLAYING,
#endif
#if SMK_SCREEN
    0xFFu,
#else
    MTAB_PLAYING,
#endif
#if SMK_SCREEN
    0xFFu, 0xFFu, 0xFFu, MTAB_RECORDING, MTAB_RECORDING,
#else
    MTAB_RECORDING, MTAB_RECORDING, MTAB_RECORDING, MTAB_RECORDING, MTAB_RECORDING,
#endif
    MTAB_MORPH, MTAB_MORPH, MTAB_MORPH,
#if SMK_SCREEN
    0xFFu, 0xFFu, 0xFFu, 0xFFu,
    MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM,
#else
    0xFFu, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM,
#endif
    MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM, MTAB_PERFORM,
    MTAB_PERFORM,
    MTAB_MODULES, MTAB_MODULES, MTAB_MODULES, MTAB_MODULES, MTAB_MODULES,
    MTAB_MIDI, MTAB_MIDI, MTAB_MIDI,
#if FELUCCA_USB_HOST
    MTAB_MIDI,
#endif
    MTAB_MIDI, MTAB_MIDI, MTAB_MIDI, MTAB_MIDI,
    MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, MTAB_SYSTEM, 0xFFu,
    MTAB_SYSTEM, MTAB_SYSTEM,
    MTAB_SYSTEM, MTAB_SYSTEM, 0xFFu,
#if FELUCCA_CDC
    MTAB_SYSTEM,
#endif
#if DUELL_TEST_MODE
    MTAB_SYSTEM,
#endif
    MTAB_SYSTEM,
    MTAB_SYSTEM,
    MTAB_SYSTEM,
    MTAB_SCHAIN, MTAB_SCHAIN, MTAB_SCHAIN, MTAB_SCHAIN,
};
static int menu_shown(uint32_t row)
{
    return row < MI_COUNT && MI_TAB[row] < MTAB_COUNT && !((row == MI_SCHAIN || MI_TAB[row] == MTAB_SCHAIN) && (mods_off & MODS_PFX)) &&
           !((row == MI_XFADE || (row == MI_SPLIT && !SMK_SCREEN)) && duell_mode_req != DM_LAYER);
}
#define TUNE_N ((uint32_t)(TUNE_MAX - TUNE_MIN + 1))
typedef char mtab_fits_ui[sizeof ui.menu_row >= MTAB_COUNT ? 1 : -1];
static uint32_t mtab_first(uint32_t t)
{
    uint32_t i = 0;
    while (i < MI_COUNT && MI_TAB[i] != t)
        i++;
    return i;
}
static uint32_t mtab_end(uint32_t t)
{
    uint32_t i = MI_COUNT;
    while (i && MI_TAB[i - 1u] != t)
        i--;
    return i;
}
#if SMK_SCREEN
static const char *menu_vname(uint32_t row, uint32_t v);
static uint32_t menu_get(uint32_t row);
static int smk_pk_long(uint32_t row)
{
    const char *l = menu_label(row);
    char l1[24];
    uint32_t n = 0;
    if (row < MI_PK1 || row > MI_PK8)
        return 0;
    while (l[n] && l[n] != '\n' && n + 1u < sizeof l1) {
        l1[n] = l[n];
        n++;
    }
    l1[n] = 0;
    return 224 - text_w(&AF_M, menu_vname(row, menu_get(row))) < 16 + text_w(&AF_M, l1) + 8;
}
#endif
static uint32_t menu_units(uint32_t row)
{
    const char *l = menu_label(row);
    if (!menu_shown(row))
        return 0;
    while (*l && *l != '\n')
        l++;
#if SMK_SCREEN
    if (smk_pk_long(row))
        return *l ? 3u : 2u;
#endif
    return *l ? 2u : 1u;
}
static uint32_t menu_place(uint32_t row, uint32_t *unit)
{
    uint32_t i = mtab_first(MI_TAB[row % MI_COUNT]), pg = 0, u = 0, n;
    for (;; i++) {
        n = menu_units(i);
        if (n && u + n > MPAGE_UNITS) {
            pg++;
            u = 0;
        }
        if (i >= row % MI_COUNT)
            break;
        u += n;
    }
    if (unit)
        *unit = u;
    return pg;
}
static uint32_t mtab_pages(uint32_t t)
{
    return menu_place(mtab_end(t) - 1u, 0) + 1u;
}
typedef struct { uint8_t row; uint32_t bit; const char *name[2]; } menu_flag_t;
static const menu_flag_t MENU_FLAGS[] = {
    {MI_ACCEL, PREF_ACCEL, {"OFF", "ON"}},
#if FELUCCA_CDC
    {MI_SERIAL, PREF_SERIAL_OFF, {"ON", "OFF"}},
#endif
    {MI_RESTORE, PREF_RESTORE_OFF, {"ON", "OFF"}},
    {MI_SCLLED, PREF_SCALE_LEDS_OFF, {"AUTO", "OFF"}},
    {MI_PREVIEW, PREF_PREVIEW, {"OFF", "ON"}},
    {MI_CPU, PREF_CPU_OFF, {"ON", "OFF"}},
    {MI_MODERECALL, PREF_MODE_RECALL, {"KEEPS MODE", "SETS MODE"}},
    {MI_CHADD, PREF_CHORD_ADD, {"WRITE", "ADD"}},
};
static const char *const HOLD_N[4] = {"0.3 s", "0.4 s", "0.5 s", "0.6 s"};
static const char *const CLICK_N[3] = {"OFF", "REC", "ON"};
static const char *const CLKLVL_N[3] = {"LOW", "MID", "HIGH"};
static const char *const COUNTIN_N[3] = {"OFF", "1 BAR", "2 BARS"};
static const char *const SCROFF_N[5] = {"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"};
static const char *const ANIM_N[3] = {"ON", "OFF", "IDLE"};
static const uint8_t ANIM_ORD[3] = {1, 0, 2};
static const char *const HOMEPG_N[HP_COUNT] = {"MORPH", "MACROS 1/2", "MACROS 2/2", "PERFORM"};       

#if FELUCCA_CDC
static uint32_t menu_serial_at;
#endif
static void usb_serial_apply(void)
{
#if FELUCCA_CDC
    if (menu_serial_at && fm1_ms - (menu_serial_at & ~1u) < 200u)
        return;
    menu_serial_at = 0;
#if DUELL_BENCH
    usb_cdc_switch(FELUCCA_CDC_DEFAULT);
#else
    usb_cdc_switch(FELUCCA_CDC_DEFAULT && !(ui_prefs & PREF_SERIAL_OFF));
#endif
#endif
}
static const menu_flag_t *menu_flag(uint32_t row)
{
    uint32_t i;
    for (i = 0; i < NELEM(MENU_FLAGS); i++)
        if (MENU_FLAGS[i].row == row)
            return &MENU_FLAGS[i];
    return 0;
}

#if SMK_SCREEN
static void smk_pk_name(uint32_t kind, uint32_t part, uint32_t id, char *b);
static uint32_t smk_pk_at(uint32_t i, uint32_t *kind, uint32_t *part, uint32_t *id)
{
    uint32_t n = 0, p, d;
    for (p = 0; p < 2u; p++) {
        for (d = MAC_TIMBRE; d <= MAC_MOTION; d++, n++)
            if (n == i) {
                *kind = SPK_MACRO; *part = p; *id = d;
                return i;
            }
        for (d = 1; d < MD_N; d++) {
            uint32_t lid = mod_lock_id(d);
            if (!lid || lid >= EXT_P_LEN || d == MD_SPACE || d == MD_MORPH || mod_dst_removed(eng_idx(trk[p].eng_req), (int32_t)d))
                continue;
            if (MD_ENGINE(d)) {
                const param_desc_t *e = track_desc(&trk[p], lid);
                if (!e || !e->label || e->label[0] == '-' || e->max == e->min)
                    continue;
            }
            if (n++ == i) {
                *kind = SPK_TRACK; *part = p; *id = lid;
                return i;
            }
        }
    }
    for (d = MAC_SPACE; d <= MAC_KILL; d++, n++)
        if (n == i) {
            *kind = SPK_MACRO; *part = 0; *id = d;
            return i;
        }
    return n;
}
static uint32_t smk_pk_n(void)
{
    uint32_t k, p, d;
    return smk_pk_at(0xFFFFu, &k, &p, &d);
}
static uint32_t smk_pk_index(uint32_t knob)
{
    uint32_t part, id, kind = smk_pf_get(knob, &part, &id), i, n = smk_pk_n(), k2, p2, d2;
    if (kind == SPK_MACRO && (id == MAC_SPACE || id == MAC_KILL))
        part = 0;
    for (i = 0; i < n; i++) {
        smk_pk_at(i, &k2, &p2, &d2);
        if (k2 == kind && p2 == part && d2 == id)
            return i;
    }
    return 0;
}
#endif
static uint32_t menu_n(uint32_t row)
{
#if DUELL_VELO
    if (row == MI_KEYVEL || row == MI_AFTERT)
        return SC_TYPE_N + 1u;
#endif
    if (row == MI_MODE)
        return DM_N;
#if SMK_SCREEN
    if (row >= MI_PK1 && row <= MI_PK8)
        return smk_pk_n();
#endif
#if SMK_SCREEN
    if (row == MI_PADWAIT)
        return 12u;
    if (row == MI_PADSTR)
        return 6u;
#endif
    if (row == MI_XFADE)
        return 101u;
    if (row == MI_SPLIT)
        return 129u;
    return row == MI_COLOR ? NPALETTES : (row >= MI_CLICK && row <= MI_COUNTIN) ? 3u :
           row == MI_HOLD ? 4u : row == MI_LEDS ? LEDS_COUNT : row == MI_SCROFF ? NELEM(SCROFF_N) :
           row == MI_TUNE ? TUNE_N : row == MI_ANIM ? 3u : row == MI_HOMEPG ? (uint32_t)(SMK_SCREEN ? 2 : HP_COUNT) :
           row >= MI_PERFK1 && row <= MI_QMAC4 ? (uint32_t)MAC_N : row == MI_MIDIPRE ? (uint32_t)MPRE_N :
           row == MI_P1CH || row == MI_P2CH || row == MI_SC1CH || row == MI_SC2CH ? 16u : row == MI_SC1NT || row == MI_SC2NT ? 128u :
           row == MI_ARP || row == MI_SEQ ? 3u : 2u;
}
static uint32_t menu_get(uint32_t row)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t i = 0;
    if (f)
        return ((ui_prefs | (uint32_t)ui_rec_prefs << 8 | (uint32_t)ui_prefs2 << 16) & f->bit) != 0;
    switch (row) {
    case MI_COLOR: return settings.palette % NPALETTES;
    case MI_MODE: return (uint32_t)DM_LAYER - (duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT);
    case MI_XFADE: return mix_xf <= 100u ? mix_xf : 100u;
#if SMK_SCREEN
    case MI_PADWAIT: return pad_wait_get();
    case MI_PADSTR: return pad_str_get();
#endif
    case MI_SPLIT: return mix_split <= 128u ? mix_split : 0u;
    case MI_RSMART: return !(morph.cfg & MC_WILD);
    case MI_RARP: return (morph.cfg & MC_ARP) != 0u;
    case MI_RPITCH: return (morph.cfg & MC_PIT) != 0u;
    case MI_HOLD: return settings_hold % 4u;
    case MI_SCROFF: return scr_get();
    case MI_ANIM: return ui_prefs & PREF_ANIM_OFF ? 1u : (ui_idle & 1u) ? 2u : 0u;
    case MI_HOMEPG: return SMK_SCREEN ? (home_pg() == HP_PERF) : home_pg();
    case MI_P1CH: case MI_P2CH: return midi_ch_get(row - MI_P1CH);
    case MI_MIDIIN: return song.g[G_ROUTE] == 1;
#if FELUCCA_USB_HOST
    case MI_USBHOST: return usb_host_active();
#endif
    case MI_EXTSS: return extss_on_get();
    case MI_CHORDS: return chords_on_get();
    case MI_ARP: case MI_SEQ: return mods_run_get(row - MI_ARP);
    case MI_SENDS: case MI_PFX: return !((mods_get() >> (row - MI_ARP)) & 1u);
    case MI_SC1CH: case MI_SC1NT: case MI_SC2CH: case MI_SC2NT: return sc_get(row - MI_SC1CH);
    case MI_PERFLEAVE: return perf_keep();
#if SMK_SCREEN
    case MI_PK1: case MI_PK2: case MI_PK3: case MI_PK4: case MI_PK5: case MI_PK6: case MI_PK7: case MI_PK8:
        return smk_pk_index(row - MI_PK1);
#endif
    case MI_PERFK1: case MI_PERFK2: case MI_PERFK3: case MI_PERFK4: case MI_QMAC1: case MI_QMAC2: case MI_QMAC3: case MI_QMAC4:
        return mac_pick(row - MI_PERFK1);
    case MI_MIDIPRE: return mac_preset_get();
    case MI_NOTESLEFT: return notes_show_on();
#if DUELL_VELO
    case MI_KEYVEL: return keyvel_on() ? 1u + keyvel_type() : 0u;
    case MI_AFTERT: return aftert_on() ? 1u + aftert_type() : 0u;
#endif
    case MI_CLICK: case MI_CLKLVL: case MI_COUNTIN: return rp_get(row - MI_CLICK);
    case MI_TUNE: return (uint32_t)((song.g[G_TUNE] >= TUNE_MIN && song.g[G_TUNE] <= TUNE_MAX ? song.g[G_TUNE] : TUNE_DEF) - TUNE_MIN);
    case MI_LEDS:
        while (i + 1u < LEDS_COUNT && LEDS_MENU[i] != settings_leds)
            i++;
        return i;
    }
    return 0;
}
static const char *menu_vname(uint32_t row, uint32_t v)
{
    const menu_flag_t *f = menu_flag(row);
    if (f)
        return f->name[v & 1u];
    switch (row) {
    case MI_COLOR: return UI_PALETTES[v % NPALETTES].name;
    case MI_MODE: return DM_NAME[DM_LAYER - (v < DM_N ? v : 0u)];
#if SMK_SCREEN
    case MI_PADWAIT: case MI_PADSTR: {
        static char b[8];
        if (row == MI_PADSTR && !v)
            return "OFF";
        fmt_int(b, (int32_t)(5u * (row == MI_PADWAIT ? v + 1u : v)));
        str_cpy(b + str_len(b), row == MI_PADWAIT ? " ms" : " %", 4);
        return b;
    }
#endif
    case MI_XFADE: {
        static char b[8];
        fmt_int(b, (int32_t)v);
        str_cpy(b + str_len(b), " %", 3);
        return b;
    }
    case MI_SPLIT: {
        static char b[8];
        if (!v && SMK_SCREEN && duell_mode_req != DM_LAYER)
            v = 67u;
        if (!v)
            return "OFF";
        note_name(b, v - 1u);
        return b;
    }
    case MI_RSMART: case MI_RARP: case MI_RPITCH: return v & 1u ? "ON" : "OFF";
    case MI_HOLD: return HOLD_N[v & 3u];
    case MI_CLICK: return CLICK_N[v % 3u];
    case MI_CLKLVL: return CLKLVL_N[v % 3u];
    case MI_COUNTIN: return COUNTIN_N[v % 3u];
    case MI_SCROFF: return SCROFF_N[v % NELEM(SCROFF_N)];
    case MI_ANIM: return ANIM_N[v % 3u];
    case MI_HOMEPG: return HOMEPG_N[SMK_SCREEN ? (v & 1u ? HP_PERF : HP_MORPH) : v % HP_COUNT];
    case MI_MIDIIN: return v & 1u ? "ANY CHANNEL" : "PART CHANNEL";
#if FELUCCA_USB_HOST
    case MI_USBHOST: return v & 1u ? "ON" : "OFF";
#endif
    case MI_CHORDS: case MI_EXTSS: return v & 1u ? "ON" : "OFF";
    case MI_ARP: case MI_SEQ: return v == 0u ? "OFF" : v == 1u ? "ON" : "KEEPS RUNNING";
    case MI_SENDS: case MI_PFX: return v & 1u ? "ON" : "OFF";
    case MI_P1CH: case MI_P2CH: case MI_SC1CH: case MI_SC2CH: case MI_SC1NT: case MI_SC2NT: {
        static char b[PV_LEN];
        const char *u;
        if (row == MI_SC1NT || row == MI_SC2NT)
            param_format(&SC_NOTE_D, (int16_t)v, b, &u);
        else
            fmt_int(b, (int32_t)v + 1);
        return b;
    }
#if DUELL_VELO
    case MI_KEYVEL: case MI_AFTERT: {
        static const char *const TYPE_N[6] = {"OFF", "SOFTER", "SOFT", "NORMAL", "HARD", "HARDER"};
        return TYPE_N[v % 6u];
    }
#endif
    case MI_NOTESLEFT: return v & 1u ? "ON" : "OFF";
    case MI_PERFLEAVE: return v & 1u ? "KEEP" : "FADE";
#if SMK_SCREEN
    case MI_PK1: case MI_PK2: case MI_PK3: case MI_PK4: case MI_PK5: case MI_PK6: case MI_PK7: case MI_PK8: {
        static char b[32];
        uint32_t kind, part, id;
        smk_pk_at(v, &kind, &part, &id);
        if (kind == SPK_TRACK && mod_lock_dst(id)) {
            const char *m = mod_dst_name(&trk[part & 1u], (int32_t)mod_lock_dst(id));
            uint32_t j;
            for (j = 0; m[j] && j + 3u < sizeof b; j++)
                b[j] = m[j] == '\n' ? ' ' : m[j];
            str_cpy(b + j, part ? " 2" : " 1", 3);
        } else
            smk_pk_name(kind, part, id, b);
        return b;
    }
#endif
    case MI_PERFK1: case MI_PERFK2: case MI_PERFK3: case MI_PERFK4: case MI_QMAC1: case MI_QMAC2: case MI_QMAC3: case MI_QMAC4:
        return MAC_NAME[v <= MAC_DEPTH ? v : 0u];
    case MI_MIDIPRE: return MPRE_NAME[v < MPRE_N ? v : 0u];
    case MI_LEDS: return LEDS_NAME[LEDS_MENU[v % LEDS_COUNT]];
    case MI_TUNE: {
        static char b[8];
        fmt_fix(b, (int32_t)(v % TUNE_N) + TUNE_MIN, 1);
        return b;
    }
    }
    return "";
}
static void menu_put(uint32_t row, uint32_t v)
{
    const menu_flag_t *f = menu_flag(row);
    if (f) {
        if (f->bit & PREF_X)
            ui_prefs2 = (uint8_t)(v ? ui_prefs2 | f->bit >> 16 : ui_prefs2 & ~(f->bit >> 16));
        else if (f->bit & PREF_REC)
            ui_rec_prefs = (uint8_t)(v ? ui_rec_prefs | f->bit >> 8 : ui_rec_prefs & ~(f->bit >> 8));
        else
            ui_prefs = (uint8_t)(v ? ui_prefs | f->bit : ui_prefs & ~f->bit);
        return;
    }
    switch (row) {
    case MI_COLOR:
        settings.palette = v;
        palette_set(v);
        ui.force = 1;
        break;
    case MI_HOLD: settings_hold = (uint8_t)v; break;
    case MI_MODE:
        if ((uint32_t)DM_LAYER - (v < DM_N ? v : 0u) != duell_mode_req) {
            duell_mode_req = (uint8_t)(DM_LAYER - (v < DM_N ? v : 0u));
            ui.force = 1;
        }
        break;
    case MI_XFADE: mix_xf = (uint8_t)(v <= 100u ? v : 100u); break;
#if SMK_SCREEN
    case MI_PADWAIT: pad_set_put(v, pad_str_get()); break;
    case MI_PADSTR: pad_set_put(pad_wait_get(), v); break;
#endif
    case MI_SPLIT: mix_split = (uint8_t)(v <= 128u ? v : 0u); break;
    case MI_RSMART: case MI_RARP: case MI_RPITCH:
        (void)morph_do(row == MI_RSMART ? MQ_SMART : row == MI_RARP ? MQ_ARP : MQ_PITCH, morph_mask(song.sel), v & 1u);
        break;
    case MI_SCROFF: scr_put(v); break;
    case MI_ANIM:
        ui_prefs = (uint8_t)(v == 1u ? ui_prefs | PREF_ANIM_OFF : ui_prefs & ~PREF_ANIM_OFF);
        ui_idle = (uint8_t)(v == 2u ? ui_idle | 1u : ui_idle & ~1u);
        break;
    case MI_HOMEPG: if (SMK_SCREEN) v = v & 1u ? HP_PERF : HP_MORPH;
        ui_home_pg = (uint8_t)(v == HP_PERF ? HP_PERF_CODE : v == HP_MAC1 ? HP_MAC1_CODE : v == HP_MAC2 ? HP_MAC2_CODE : HP_MORPH); break;
    case MI_P1CH: case MI_P2CH: midi_ch_put(row - MI_P1CH, v); break;
    case MI_MIDIIN: song.g[G_ROUTE] = (int16_t)(v & 1u); break;
#if FELUCCA_USB_HOST
    case MI_USBHOST: usb_host_switch(v & 1u); break;
#endif
    case MI_EXTSS: extss_put(v); break;
    case MI_CHORDS: chords_put(v); break;
    case MI_ARP: case MI_SEQ: mods_run_put(row - MI_ARP, v); break;
    case MI_SENDS: case MI_PFX: mods_put(1u << (row - MI_ARP), !v); break;
    case MI_SC1CH: case MI_SC1NT: case MI_SC2CH: case MI_SC2NT: sc_put(row - MI_SC1CH, v); break;
    case MI_LEDS: settings_leds = LEDS_MENU[v]; break;
#if DUELL_VELO
    case MI_KEYVEL:
        ui_idle = (uint8_t)(v ? ui_idle | KEYVEL_ON_BIT : ui_idle & ~KEYVEL_ON_BIT);
        if (v)
            ui_sense_type = (uint8_t)((ui_sense_type & ~7u) | (v <= SC_TYPE_N ? v : SC_TYPE_NORMAL + 1u));
        sense_enable(v != 0u);
        sense_vel_type_set(keyvel_type());
        break;
    case MI_AFTERT:
        ui_idle = (uint8_t)(v ? ui_idle & ~AFTERT_OFF_BIT : ui_idle | AFTERT_OFF_BIT);
        if (v)
            ui_sense_type = (uint8_t)((ui_sense_type & ~(7u << 3)) | ((v <= SC_TYPE_N ? v : SC_TYPE_NORMAL + 1u) << 3));
        sense_at_enable(v != 0u);
        sense_at_type_set(aftert_type());
        break;
#endif
    case MI_NOTESLEFT: ui_notes_off = (uint8_t)(v ? ui_notes_off & ~NOTES_OFF_BIT : ui_notes_off | NOTES_OFF_BIT); break;
    case MI_PERFLEAVE: ui_idle = (uint8_t)(v ? ui_idle | PERF_KEEP_BIT : ui_idle & ~PERF_KEEP_BIT); break;
#if SMK_SCREEN
    case MI_PK1: case MI_PK2: case MI_PK3: case MI_PK4: case MI_PK5: case MI_PK6: case MI_PK7: case MI_PK8: {
        uint32_t kind, part, id;
        if (v < smk_pk_n()) {
            smk_pk_at(v, &kind, &part, &id);
            smk_pf_put(row - MI_PK1, kind, part, id);
        }
        break;
    }
#endif
    case MI_PERFK1: case MI_PERFK2: case MI_PERFK3: case MI_PERFK4: case MI_QMAC1: case MI_QMAC2: case MI_QMAC3: case MI_QMAC4:
        mac_pick_put(row - MI_PERFK1, v);
        break;
    case MI_MIDIPRE: mac_preset_put(v); break;
    case MI_CLICK: case MI_CLKLVL: case MI_COUNTIN: rp_put(row - MI_CLICK, v); break;
    case MI_TUNE: song.g[G_TUNE] = (int16_t)((int32_t)v + TUNE_MIN); break;
    }
}
static uint32_t menu_step(uint32_t row, int32_t s)
{
    const menu_flag_t *f = menu_flag(row);
    uint32_t v = menu_get(row), n = menu_n(row);
    if (row == MI_TUNE || row == MI_XFADE)
        return (uint32_t)clamp((int32_t)v + s, 0, (int32_t)n - 1);
    if (row == MI_SPLIT)
        return (uint32_t)clamp(v == 0u && s ? 67 + (s > 0 ? s - 1 : s + 1) : (int32_t)v + s, SMK_SCREEN && duell_mode_req != DM_LAYER ? 1 : 0, (int32_t)n - 1);
    if (row == MI_ANIM)
        return ANIM_ORD[clamp((int32_t)ANIM_ORD[v % 3u] + (s > 0) - (s < 0), 0, 2)];
    if (f && str_eq(f->name[0], "ON"))
        s = -s;
    if (s > 0)
        return v + 1u < n ? v + 1u : row == MI_COLOR ? 0u : v;
    if (s < 0)
        return v ? v - 1u : row == MI_COLOR ? n - 1u : 0u;
    return v;
}

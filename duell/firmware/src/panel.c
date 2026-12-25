/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC,
       B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
static const char *const B_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE",
                                        "ARP", "SEQ", "PLAY", "REC", "OCT -", "OCT +"};
static const char *const E_NAME[NE] = {"SELECT", "ALGORITHM", "PRESETS", "KNOB 1", "KNOB 2",
                                        "KNOB 3", "KNOB 4"};
#define PANEL_MAGIC 0x50414E35u

typedef struct {
    uint32_t magic;
    uint8_t btn[NB];
    uint8_t enc[NE];
    int8_t dir[NE];
} panel_t;
panel_t panel __attribute__((section(".noinit")));

#if BOARD_SMK37
enum { SMK_B_KNOB_BANK = 0, SMK_B_FADER_BANK = 1, SMK_B_LEFT = 2, SMK_B_RIGHT = 3, SMK_B_NOTE_REPEAT = 7, SMK_B_CHORD = 9, SMK_B_BT = 11 };
#define SMK_B_EXTRA ((1u << SMK_B_KNOB_BANK) | (1u << SMK_B_FADER_BANK) | (1u << SMK_B_LEFT) | (1u << SMK_B_RIGHT) | (1u << SMK_B_CHORD) | (1u << SMK_B_NOTE_REPEAT) | (1u << SMK_B_BT))
#define PANEL_NBTN FM1_NBTN
static const panel_t PANEL_DEFAULT = {
    PANEL_MAGIC,
    {14, 8, 29, 30, 13, 10, 12, 31, 6, 15, 16, 17, 4, 5},
    {0, 1, 2, 3, 4, 5, 6},
    {1, 1, 1, 1, 1, 1, 1},
};
static void panel_init(void) { panel = PANEL_DEFAULT; }
#else
#define PANEL_NBTN 14u
static const panel_t PANEL_DEFAULT = {
    PANEL_MAGIC,
    {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1},
    {0, 1, 6, 2, 3, 4, 5},
    {1, 1, 1, 1, 1, 1, 1},
};

static void panel_init(void)
{
    uint32_t i, buttons = 0, encoders = 0, ok = panel.magic == PANEL_MAGIC;
    for (i = 0; ok && i < NB; i++) {
        ok = panel.btn[i] < NB && !(buttons & (1u << panel.btn[i]));
        if (ok) buttons |= 1u << panel.btn[i];
    }
    for (i = 0; ok && i < NE; i++) {
        ok = panel.enc[i] < NE && !(encoders & (1u << panel.enc[i])) &&
             (panel.dir[i] == 1 || panel.dir[i] == -1);
        if (ok) encoders |= 1u << panel.enc[i];
    }
    if (!ok)
        panel = PANEL_DEFAULT;
}
#endif

static uint32_t panel_btn_of(uint32_t matrix_id)
{
    uint32_t b;
    for (b = 0; b < NB; b++)
        if (panel.btn[b] == matrix_id)
            return b;
    return NB;
}

static uint8_t panel_moved;
#if BOARD_SMK37
static int32_t smk_sel_steps;
static int32_t smk_knob(uint32_t k);
static int32_t smk_preset_take(void);
static int32_t panel_enc(uint32_t role)
{
    int32_t s = 0;
    if (role == EN_SELECT) {
        s = smk_sel_steps;
        smk_sel_steps = 0;
    } else if (role == EN_PRESET) {
        s = smk_preset_take();
    } else if (role >= EN_K1 && role <= EN_K4) {
        s = smk_knob(role - EN_K1);
    }
    if (s)
        panel_moved = 1;
    return s;
}
#else
static int32_t panel_enc(uint32_t role)
{
    int32_t s = fm1_enc_take(panel.enc[role]) * panel.dir[role];
    if (s)
        panel_moved = 1;
#if DUELL_PANEL_OUT
    if (s)
        po_knob(role >= EN_K1 ? role - EN_K1 : role == EN_SELECT ? 4u : role == EN_ALGO ? 5u : 6u, s);
#endif
    return s;
}
#endif

#define SETTINGS_MAGIC 0x53455434u
#define SETTINGS_MAGIC_OLD 0x53455433u
struct { uint32_t magic, palette, rsv, zoom; } settings __attribute__((section(".noinit")));

static void settings_save(void);

#define HOLD_TAG 0x484C4400u
#define HOLD_DEF 1u
static const uint16_t HOLD_MS[4] = {300, 400, 500, 600};
static uint8_t settings_hold = HOLD_DEF;
static uint32_t hold_from_stored(uint32_t v) { return (v & ~3u) == HOLD_TAG ? v & 3u : HOLD_DEF; }
static uint32_t hold_to_stored(uint32_t old, uint32_t i)
{
    return i % 4u != HOLD_DEF ? HOLD_TAG | (i & 3u) : old > 1u ? 0u : old;
}
static int hold_stored_ok(uint32_t v) { return v <= 1u || (v & ~3u) == HOLD_TAG; }

#define LEDS_TAG 0x4C454400u
enum { LEDS_DIM, LEDS_INV, LEDS_OFF, LEDS_DIM_LO, LEDS_COUNT };
static const uint8_t LEDS_MENU[LEDS_COUNT] = {LEDS_OFF, LEDS_DIM_LO, LEDS_DIM, LEDS_INV};
static const char *const LEDS_NAME[LEDS_COUNT] = {"MEDIUM", "MAX", "OFF", "LOW"};
static uint8_t settings_leds = LEDS_DIM;
static uint32_t leds_from_stored(uint32_t v) { return (v & ~3u) == LEDS_TAG && (v & 3u) < LEDS_COUNT ? v & 3u : LEDS_DIM; }
static uint32_t leds_to_stored(uint32_t old, uint32_t m)
{
    return m != LEDS_DIM && m < LEDS_COUNT ? LEDS_TAG | m : old > 1u ? 0u : old;
}
static int leds_stored_ok(uint32_t v) { return v <= 1u || ((v & ~3u) == LEDS_TAG && (v & 3u) < LEDS_COUNT); }

static void settings_init(void)
{
    if (settings.magic == SETTINGS_MAGIC_OLD && settings.palette < 20u) {
        settings.magic = SETTINGS_MAGIC;
        settings.palette = palette_from_stored(settings.palette);
    }
    if (settings.magic != SETTINGS_MAGIC || settings.palette >= NPALETTES) {
        settings.magic = SETTINGS_MAGIC;
        settings.palette = UI_DEFAULT_INDEX;
        settings.rsv = 0;
        settings.zoom = 0;
    }
    palette_set(settings.palette);
}

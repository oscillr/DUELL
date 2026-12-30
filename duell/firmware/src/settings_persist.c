/* SPDX-License-Identifier: GPL-3.0-only */
static void settings_defaults(uint8_t *s)
{
    if (!(s[23] & MULTI_SETS_BIT)) {
        s[23] = (uint8_t)(s[23] | MULTI_SETS_BIT);
        s[24] = (uint8_t)(s[24] | PREF_MODE_RECALL >> 16);
    }
    if (s[24] & (PREF_DEFAULTS >> 16))
        return;
    s[30] = (uint8_t)(s[30] | PREF_ACCEL | PREF_SERIAL_OFF);
    if ((s[28] & 3u) == 0u)
        s[28] = (uint8_t)(s[28] | 1u);
    s[10] &= 1u;
    s[10] = (uint8_t)(s[10] | 0x40u);
#if SMK_SCREEN
    s[23] = (uint8_t)(s[23] | 0x08u);
#endif
    s[24] = (uint8_t)(s[24] | PREF_DEFAULTS >> 16);
}
#define PERSIST_LEAD_FIELDS \
    uint32_t magic, palette, rsv, zoom; \
    panel_t panel; \
    uint32_t bold;
#define PERSIST_HEAD_FIELDS \
    PERSIST_LEAD_FIELDS \
    struct { uint8_t defaults[16][32]; uint32_t user, filter, user_hi[3]; } favorites;
typedef struct { PERSIST_LEAD_FIELDS } persist_lead_t;
typedef struct { PERSIST_HEAD_FIELDS } persist_head_t;
typedef struct {
    PERSIST_HEAD_FIELDS
    uint16_t map[MAP_N];
    uint8_t map_tail[64];
} persist_t;
_Static_assert(sizeof(persist_t) == sizeof(persist_head_t) + 2u * MAP_N + 64u, "persist_head_t is the record before the map");
_Static_assert(__builtin_offsetof(persist_t, favorites) == sizeof(persist_lead_t), "persist_lead_t is the record before the favorites");
#define PERSIST_MAGIC 0x50455234u
#define MAP_REC_VER 1u
_Static_assert(sizeof(persist_t) == 4u * 4u + sizeof(panel_t) + 4u + 16u * 32u + 4u * 5u + 2u * MAP_N + 64u, "persist_t: the settings record's size is fixed (tests/settings_test.c, tests/midimap_test.c)");

static int settings_import(persist_t *p, int n)
{
    if (n != (int)sizeof *p || p->magic != PERSIST_MAGIC) return 0;
    {
        uint32_t b = p->favorites.defaults[15][28], f;
        for (f = 0; f < 3u; f++)
            if (((b >> (2u * f)) & 3u) == 3u)
                b &= ~(3u << (2u * f));
        p->favorites.defaults[15][28] = (uint8_t)b;
    }
    settings_defaults(p->favorites.defaults[15]);
    if ((p->favorites.defaults[15][22] & 7u) > 5u || ((p->favorites.defaults[15][22] >> 3) & 7u) > 5u || (p->favorites.defaults[15][22] >> 6))
        p->favorites.defaults[15][22] = 0;
    if (p->favorites.defaults[15][27] > 7u)
        p->favorites.defaults[15][27] = 0;
    if (p->favorites.defaults[15][11] > CAT_N + 14u)
        p->favorites.defaults[15][11] = 0;
    {
        uint8_t *a = p->favorites.defaults[ENGI_ANALOG], *o = p->favorites.defaults[ENGI_TRIO];
        uint32_t f;
        for (f = 0; f < 12u; f++)
            if (o[f >> 3] >> (f & 7u) & 1u)
                a[(20u + f) >> 3] |= (uint8_t)(1u << ((20u + f) & 7u));
        memset(o, 0, sizeof p->favorites.defaults[ENGI_TRIO]);
        if (p->favorites.defaults[15][11] == CAT_N + ENGI_TRIO)
            p->favorites.defaults[15][11] = CAT_N + ENGI_ANALOG;
    }
    p->magic = PERSIST_MAGIC;
    cmp_set = p->rsv;
    p->palette = palette_to_stored(palette_from_stored(p->palette));
    settings.magic = SETTINGS_MAGIC;
    settings.palette = palette_from_stored(p->palette);
    settings.rsv = 0;
    settings.zoom = p->zoom;
    settings_hold = (uint8_t)hold_from_stored(p->bold);
    settings_leds = (uint8_t)leds_from_stored(p->zoom);
#ifdef FELUCCA_FAVORITES
    memcpy(&favorites, &p->favorites, sizeof favorites);
    favorites.filter = favorites.filter == 1u;
    memset(favorites.defaults[FAV_WAVE_ROW], 0, FAV_WAVE_AT);
#endif
    if (p->panel.magic == PANEL_MAGIC) panel = p->panel;
    if (p->favorites.defaults[14][0] == MAP_REC_VER) {
        memcpy(midi_map, p->map, sizeof midi_map);
        map_sanitize();
        map_old = !(p->favorites.defaults[14][1] & 2u);
        if (p->favorites.defaults[14][2] != MIDI_MAP_DEFAULTS_REV)
            map_merge_new();
    } else {
        map_defaults();
    }
    return 1;
}

static void settings_export(persist_t *p)
{
    p->magic = PERSIST_MAGIC;
    p->palette = palette_to_stored(settings.palette);
    p->rsv = cmp_set;
    p->zoom = settings.zoom = leds_to_stored(settings.zoom, settings_leds);
    p->panel = panel;
    p->bold = hold_to_stored(p->bold, settings_hold);
#ifdef FELUCCA_FAVORITES
    favorites.defaults[15][25] = 1u;
    (void)map_line(0);
    favorites.defaults[14][0] = MAP_REC_VER;
    favorites.defaults[14][1] = (memcmp(midi_map, MIDI_MAP_DEFAULTS, sizeof midi_map) != 0) | 2u;
    favorites.defaults[14][2] = MIDI_MAP_DEFAULTS_REV;
    memcpy(&p->favorites, &favorites, sizeof favorites);
#endif
    memcpy(p->map, midi_map, sizeof p->map);
    memset(p->map_tail, 0, sizeof p->map_tail);
}

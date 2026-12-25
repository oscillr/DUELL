/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define FELUCCA_FAVORITES 1
typedef struct {
    uint8_t defaults[16][32];
    uint32_t user, filter;
    uint32_t user_hi[3];
} favorites_t;
#define FAV_USER_WORD(k) ((k) < 32u ? &favorites.user : &favorites.user_hi[(k) / 32u - 1u])
static favorites_t favorites __attribute__((section(".pool")));
#define FAV_WAVE_ROW 1u
#define FAV_WAVE_AT 16u
static uint8_t *fav_byte(uint32_t engine, uint32_t preset)
{
    if (engine == ENGI_WAVE)
        return preset < 8u * (32u - FAV_WAVE_AT) ? &favorites.defaults[FAV_WAVE_ROW][FAV_WAVE_AT + preset / 8u] : 0;
    return engine < NENGINES && engine < 14u && preset < 256u ? &favorites.defaults[engine][preset / 8u] : 0;
}
static int favorite_has(uint32_t engine, uint32_t preset)
{
    const uint8_t *b;
    if (engine == NENGINES)
        return preset < UP_SLOTS && ((*FAV_USER_WORD(preset) >> (preset % 32u)) & 1u);
    b = fav_byte(engine, preset);
    return b && ((*b >> (preset % 8u)) & 1u);
}
static int favorite_set(uint32_t engine, uint32_t preset, int on)
{
    uint8_t *b;
    if (engine > NENGINES || (engine == NENGINES ? preset >= UP_SLOTS : !fav_byte(engine, preset)))
        return 0;
    if (favorite_has(engine, preset) == !!on) return 0;
    if (engine == NENGINES) {
        uint32_t *w = FAV_USER_WORD(preset);
        if (on) *w |= 1u << (preset % 32u);
        else *w &= ~(1u << (preset % 32u));
    } else {
        b = fav_byte(engine, preset);
        if (on) *b |= (uint8_t)(1u << (preset % 8u));
        else *b &= (uint8_t)~(1u << (preset % 8u));
    }
    return 1;
}

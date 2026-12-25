/* SPDX-License-Identifier: GPL-3.0-only */
typedef struct {
    const char *name;
    uint8_t eng, cat, flags, np;
    uint8_t bamt;
    uint16_t at;
    uint16_t bseed;
} ds_sound_t;
#define DSF_MONO 1u
#define DSF_ARP 2u
#define DSF_KEYS 4u
#include "duell_sounds.h"
_Static_assert(DS_NENG >= NENGINES && DS_N <= 255u, "duell_sounds.h: DS_ENG_AT covers every engine, DS_LIST bytes");

static uint32_t ds_count(uint32_t e) { return e < NENGINES ? (uint32_t)(DS_ENG_AT[e + 1u] - DS_ENG_AT[e]) : 0u; }
static const ds_sound_t *ds_get(uint32_t e, uint32_t k) { return k < ds_count(e) ? &DS_SOUNDS[DS_ENG_AT[e] + k] : 0; }
static const char *ds_name(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s ? s->name : "INIT";
}
static uint32_t ds_cat_of(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s ? s->cat : 0u;
}
static int ds_arp_id(uint32_t id) { return id >= P_AMODE && id <= P_AORDER; }
static int ds_key_id(uint32_t id) { return id == P_CHRD || id == P_VOIC; }
static uint32_t hf_code(const uint8_t *bits, uint32_t *pos, const uint8_t *cnt, const uint8_t *sym, uint32_t maxl)
{
    int32_t code = 0, first = 0, index = 0;
    uint32_t l;
    for (l = 1; l <= maxl; l++) {
        code |= (int32_t)(bits[*pos >> 3] >> (*pos & 7u) & 1u);
        (*pos)++;
        if (code - first < (int32_t)cnt[l])
            return sym[index + code - first];
        index += cnt[l];
        first = (first + cnt[l]) << 1;
        code <<= 1;
    }
    return 0;
}
static int32_t ds_pair_next(uint32_t *pos, uint32_t *id)
{
    *id += hf_code(DS_BITS, pos, DS_HD_CNT, DS_HD_SYM, DS_HD_MAXL);
    return (int8_t)hf_code(DS_BITS, pos, DS_HV_CNT, DS_HV_SYM, DS_HV_MAXL);
}
static void ds_put(const ds_sound_t *s, int16_t *p, int kind)
{
    uint32_t i, pos = s->at, id = 0xFFFFFFFFu;
    for (i = 0; i < s->np; i++) {
        int32_t v = ds_pair_next(&pos, &id);
        if (id < P_COUNT && (ds_arp_id(id) ? 1 : ds_key_id(id) ? 2 : 0) == kind)
            p[id] = (int16_t)v;
        else if (id >= XW_BASE && id < XW_BASE + NX && !kind)
            p[id] = (int16_t)v;
    }
}
static int32_t ds_value(const ds_sound_t *s, uint32_t id, int32_t def)
{
    uint32_t i, pos, q = 0xFFFFFFFFu;
    for (i = 0, pos = s ? s->at : 0u; s && i < s->np; i++) {
        int32_t v = ds_pair_next(&pos, &q);
        if (q == id)
            return v;
        if (q > id)
            break;
    }
    return def;
}

static uint32_t ds_list_n(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < DS_N; i++)
        n += (uint32_t)eng_ok(DS_SOUNDS[DS_LIST[i]].eng);
    return n;
}
static uint32_t ds_list_at(uint32_t n, uint32_t *k)
{
    uint32_t i;
    for (i = 0; i < DS_N; i++) {
        const ds_sound_t *s = &DS_SOUNDS[DS_LIST[i]];
        if (eng_ok(s->eng) && !n--) {
            *k = DS_LIST[i] - DS_ENG_AT[s->eng];
            return s->eng;
        }
    }
    *k = 0;
    return 0;
}
static uint32_t ds_list_rank(uint32_t e, uint32_t k)
{
    uint32_t i, n = 0;
    if (k >= ds_count(e) || !eng_ok(e))
        return 0xFFFFFFFFu;
    for (i = 0; i < DS_N; i++) {
        if (DS_LIST[i] == DS_ENG_AT[e] + k)
            return n;
        n += (uint32_t)eng_ok(DS_SOUNDS[DS_LIST[i]].eng);
    }
    return 0xFFFFFFFFu;
}

static uint32_t ds_hash(uint32_t e, uint32_t k)
{
    uint32_t x = (e + 1u) * 0x9E3779B1u ^ (k + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return 1u + x % 65535u;
}
static uint32_t ds_seed(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s && s->bseed ? s->bseed : ds_hash(e, k);
}
#if !DUELL_BENCH
static const uint8_t *ds_endb(uint32_t e, uint32_t k)
{
    uint32_t g;
    if (!ds_get(e, k))
        return 0;
    g = DS_ENG_AT[e] + k;
    return DS_ENDB_AT[g + 1u] > DS_ENDB_AT[g] ? DS_ENDB + DS_ENDB_AT[g] : 0;
}
#endif
static uint32_t ds_amount(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s && s->bamt ? s->bamt : 12u;
}

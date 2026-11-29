/* SPDX-License-Identifier: GPL-3.0-only */
/* DUELL default sounds (owner, 2026-10-11): the sounds the browser lists, in place of Felucca's presets (engine_t.presets,
 * which stay compiled for the host tests' renders and nothing else of the product reads).
 *
 * Format (build/gen/duell_sounds.h, written by tools/gen_duell_sounds.py from tools/duell_sounds.py): a sound is a name
 * (<= 12 characters), its engine, category (category.c CAT_*), flags, and a SPARSE list of (P_ id, value) pairs (DUELL 1.4:
 * packed as Huffman codes in DS_BITS, read one after another by ds_pair_next; the values are the same bit for bit), on top of INIT: every sound parameter at its default (params.c TP; the engine's EDIT defaults for P_E0..P_E7).
 * Arp settings and the trim are pairs like any other (ui.c apply_preset_to: a default sound sets its TRIM, its loudness
 * (0.2.19: the PATCH TRIM; the player's mixer LEVEL is not a sound's), and an arp sound lends the arp: ds_arp).
 *
 * Identity: sound k of engine e (k = its default index, append-only per engine in duell_sounds.py) is DS_SOUNDS[DS_ENG_AT[e]
 * + k]; t->preset holds k (as it held the preset number), favourites (favorites.c), saved copies (upreset.c up_shadow) and
 * the End B seed (ds_seed) use (e, k). An engine with no sound: k is 0 and the sound is INIT (ui.c apply_preset_to).
 * The browse order is DS_LIST (category-major: BASS LEAD PAD PLUCK KEYS FX OTHER, then ENGINE_ORDER, then name), engines
 * this build hides (eng_ok) left out.
 *
 * End B of a default sound (morph.c morph_rebase_part): a sound loaded with no End B of its own (not a stored sound) rolls
 * B from seed ds_seed(e, k) at AMOUNT ds_amount(e, k), SMART (never WILD), PITCH and ARP off, part 1's stream: the same B on
 * every load, on either part. Both are the sound's own (duell_sounds.py 'bseed', 'bamt': the AMOUNT by category, the seed
 * picked by tests/sound_audit.c SOUND_BSEED=1 so B sits within a few dB of A's loudness and its brightness in both SPLIT and
 * STEREO); a sound without a 'bseed' uses a hash of (e, k). A stored sound keeps its saved B (or a fresh roll, as before). */
typedef struct {
    const char *name;
    uint8_t eng, cat, flags, np; /* engine index, CAT_*, DSF_*, pairs */
    uint8_t bamt;                /* End B: the AMOUNT (%) */
    uint16_t at;                 /* the bit in DS_BITS where its pairs start (DUELL 1.4: the pairs packed, ds_pair_next) */
    uint16_t bseed;              /* End B: the seed (0: the hash of (engine, index)) */
} ds_sound_t;
#define DSF_MONO 1u              /* (informative: the generator wrote VOICE LEG) */
#define DSF_ARP 2u               /* sets the arp (a pair in P_AMODE .. P_AORDER) */
#define DSF_KEYS 4u              /* sets the chord keys (a pair in P_CHRD, P_VOIC; never a scale: it is the instrument's, core.h): lent like the arp (ui.c ds_keys) */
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
    return s ? s->cat : 0u;      /* (none: the caller's default) */
}
static int ds_arp_id(uint32_t id) { return id >= P_AMODE && id <= P_AORDER; }
static int ds_key_id(uint32_t id) { return id == P_CHRD || id == P_VOIC; }
/* one canonical Huffman code from the bit stream bits at bit *pos (cnt: codes per length 1..maxl, sym: the symbols by length). DUELL 1.4:
 * the default sounds' pairs (DS_BITS) and the default multis (multi.c dm_get, DM_BITS) are stored so (tools/gen_duell_sounds.py canon) */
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
    return 0;                    /* (never: the generator's stream) */
}
/* the next pair of a sound: *id steps on from the pair before (start it at 0xFFFFFFFF), the value is returned */
static int32_t ds_pair_next(uint32_t *pos, uint32_t *id)
{
    *id += hf_code(DS_BITS, pos, DS_HD_CNT, DS_HD_SYM, DS_HD_MAXL);
    return (int8_t)hf_code(DS_BITS, pos, DS_HV_CNT, DS_HV_SYM, DS_HV_MAXL);
}
/* sound s's pairs into p (kind: 1 the arp's pairs only, 2 the scale / chord keys' only, 0 every other one) */
static void ds_put(const ds_sound_t *s, int16_t *p, int kind)
{
    uint32_t i, pos = s->at, id = 0xFFFFFFFFu;
    for (i = 0; i < s->np; i++) {
        int32_t v = ds_pair_next(&pos, &id);
        if (id < P_COUNT && (ds_arp_id(id) ? 1 : ds_key_id(id) ? 2 : 0) == kind)
            p[id] = (int16_t)v;
        else if (id >= XW_BASE && id < XW_BASE + NX && !kind)   /* an extension slot (ext.h XV): a pair of wide id 128 + k (cloud job B) */
            p[id] = (int16_t)v;
    }
}
static int32_t ds_value(const ds_sound_t *s, uint32_t id, int32_t def)   /* sound s's value of id, def if it has none */
{
    uint32_t i, pos, q = 0xFFFFFFFFu;
    for (i = 0, pos = s ? s->at : 0u; s && i < s->np; i++) {
        int32_t v = ds_pair_next(&pos, &q);
        if (q == id)
            return v;
        if (q > id)              /* (ascending ids: past it) */
            break;
    }
    return def;
}

/* the browse list: DS_LIST without the engines this build hides */
static uint32_t ds_list_n(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < DS_N; i++)
        n += (uint32_t)eng_ok(DS_SOUNDS[DS_LIST[i]].eng);
    return n;
}
static uint32_t ds_list_at(uint32_t n, uint32_t *k)    /* entry n -> its engine, *k its default index */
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
static uint32_t ds_list_rank(uint32_t e, uint32_t k)   /* (e, k)'s entry, 0xFFFFFFFF none */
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

/* the hash seed of (e, k): 1..65535 (so neighbours roll unalike) */
static uint32_t ds_hash(uint32_t e, uint32_t k)
{
    uint32_t x = (e + 1u) * 0x9E3779B1u ^ (k + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return 1u + x % 65535u;
}
/* the End B seed of default sound (e, k): 1..65535, fixed: its 'bseed', else the hash */
static uint32_t ds_seed(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s && s->bseed ? s->bseed : ds_hash(e, k);
}
#if !DUELL_BENCH
/* the End B of default sound (e, k) as exact values: its block (build/gen/duell_sounds.h DS_ENDB, the format of a patch record's End B, morph.c morph_bv_load), 0 = none (rolled from the seed).
 * The bench builds keep the seed roll (flash) */
static const uint8_t *ds_endb(uint32_t e, uint32_t k)
{
    uint32_t g;
    if (!ds_get(e, k))
        return 0;
    g = DS_ENG_AT[e] + k;
    return DS_ENDB_AT[g + 1u] > DS_ENDB_AT[g] ? DS_ENDB + DS_ENDB_AT[g] : 0;
}
#endif
/* the End B AMOUNT of default sound (e, k) (%) */
static uint32_t ds_amount(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s && s->bamt ? s->bamt : 12u;
}

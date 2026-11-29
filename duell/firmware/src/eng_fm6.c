/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM6: classic 6-operator FM. The synthesis is msfa (Dexed's core), ported to integer C in fm6_core.c
 * (Apache-2.0); this file is the Felucca engine around it.
 *
 * The patch is the sound: every track has one (fm6_patch, the generic 155-byte single-voice layout: six
 * operators with their 4-rate / 4-level envelopes, keyboard level and rate scaling, velocity, ratio or
 * fixed frequency, detune; 32 algorithms, feedback, LFO, pitch envelope, transpose). It is edited in the
 * web editor (EDITOR_PROTOCOL.md FM6_*: a .syx voice sent to a track), loaded from the default slots, and saved inside
 * projects (FUN8) and user presets (up_fm6.c). Whatever is loaded becomes the track's patch.
 * On the device the eight EDIT values are macros on top of it:
 *   ALG   PAT = the patch's algorithm, 1..32 another one
 *   FB    added to the patch's feedback (0..7)
 *   MLVL  the output level of every operator that is not a carrier (-36 .. +36 dB): the brightness
 *   MRAT  added to the coarse ratio of the modulators (ratio mode only)
 *   MEG   the modulators' envelope times: + slower (rates down to 40 steps), - faster
 *   VMOD  added to the modulators' velocity sensitivity (0..7)
 *   DTUN  spreads the carriers apart in pitch (up to about +-36 cents between the outer ones)
 *   SLOT  F1..F8 load a default patch; OWN (8) is the track's own patch: what a project, a user preset or the
 *         editor put there. A load shows F n when the patch is that default one unchanged, else OWN (fm6_adopt).
 *         B1..B32 (9..40, 1.4.1) load a voice of the 32-voice bank in flash (fm6_vbank.c) as F n do; a bank slot
 *         without a voice is skipped by the knob (params.c enum_step) and refused anywhere else (fm6_poll).
 *         Turning SLOT from OWN to F n / B n keeps the own patch aside; back to OWN brings it back (fm6_poll).
 *         Before 1.0.3 the values 8..34 were F1..F8 then B1..B27, a flash bank (retired: its patches moved into
 *         the user presets, up_fm6.c). A stored value is never a bank slot: projects, user presets and motion
 *         load 9..40 as 8, OWN (params.c param_fit), and the patch comes with the project / the record. So a
 *         project or a preset made with a bank voice sounds the same after the bank is replaced
 * The operator envelopes are the voice's amplitude and end it (engine_t.ownenv / done): the track's ADSR curve,
 * ENV DEST and the matrix's ENV do nothing here. DUELL 1.1 (owner 2026-10-25): the four AMP ENV knobs ATTACK DECAY
 * SUSTAIN RELEASE move the envelopes of the carrier operators by their distance from the numbers the patch gives
 * (fm6_env_derive, fm6_sync); a knob on that number leaves the DX7 voice exactly as it is. The track's FLT moves MLVL (ENV / LFO -> FLT, the
 * matrix's CUT), SHP the feedback, PIT the pitch (bend, glide, tune: the voice's pitch and fine factor).
 * Six voices per part at most (engine_t.poly).
 *
 * State: per voice an fm6_note_t (in the part's engine memory as PHYS's slots, engines.c eng_mem; fm6_note_of:
 * voice_t.s[] is too small), per part the patch, the patch through the macros (fm6_eff, rebuilt in the audio ISR when either
 * changes) and the LFO (once a block). */
#include "fm6_core.c"
#include "felucca_fm6.h"         /* tools/gen_fm6_patches.py: FM6_INIT, FM6_DEFAULT[] */

#define ENGI_FM6 12u             /* engines.c ENGINES[] (append-only) */
#define FM6_POLY 12              /* engine_t.poly: the voices a part's memory is given for FM6 (owner, 2026-11-06: "12"). The 6 of before was the original Felucca author's number, nothing measured behind it. What SOUNDS is
                                  * the voice pool's (budget.c) */
#define FM6_POLY_COMB 6          /* .. and with a TWIN COMB on the part (owner, 2026-11-06: "limit fm-6 to 6, if it's with comb"): the COMB's lines start after these 6 records (chain_f2.c f2_line), where they
                                  * always did: 711 samples a line, lowest COMB note 62 Hz. Records 7 .. 12 and the lines are the SAME memory: fm6_comb says whose it is this block */
#define FM6_OWN FM6_NDEFAULT     /* SLOT: the track's own patch (F1..F8 before it) */
#define FM6_NBANK 32u            /* SLOT: B1..B32 after OWN, the voice bank (fm6_vbank.c) */
/* DUELL 0.2.17: FM6_NXF more default patches (felucca_fm6.h FM6_XDEFAULT: F9, F10) at SLOT 41 and up, AFTER B32, so the SLOT values of
 * F1..F8, OWN (8) and B1..B32 (9..40) mean what they meant. Like a bank slot a stored value is never one of them (params.c param_fit:
 * above OWN is OWN, the patch comes with the project / the record), the default sounds that use them (FM BASS 2, TUBE BELLS) load them */
#define FM6_XBASE (FM6_OWN + FM6_NBANK + 1u)
#define FM6_PACKED 128u

static uint8_t fm6_patch[NTRK][FP_SIZE + 1u];   /* the tracks' patches (main loop writes, then fm6_pgen) */
static volatile uint8_t fm6_pgen[NTRK];          /* +1 after each write of fm6_patch[t] */
static uint8_t fm6_slot[NTRK];                   /* the SLOT value last loaded (main loop); 0xFF = none */
static uint8_t fm6_own[NTRK][FM6_PACKED] __attribute__((section(".pool")));   /* the own patch while SLOT shows a default one (fm6_poll) */
static uint8_t fm6_own_ok;                       /* bit tr: fm6_own[tr] holds it */
static struct {                                  /* the patch through the macros: the audio ISR's copy */
    uint8_t p[FP_SIZE + 1u];
    uint8_t gen, alg, fb, ok;
    int16_t e[7];                                /* P_E0..P_E6 it was made with */
    int16_t env[4];                              /* the AMP ENV knobs (P_ATK, P_DEC, P_SUS, P_REL) it was made with (fm6_env_derive) */
    uint32_t mk;                                 /* the morph's key it was made with (fm6_morph: 0 = none) */
    int32_t dt[6];                               /* DTUN: per operator, Q24 log2 */
} fm6_eff[NLIVE];                              /* (DUELL: the shown parts; a hidden part never sounds) */
/* DUELL MORPH (morph.c morph_fm6): the blend of the track's patch bytes (operator levels and EGs, pitch EG, LFO), written
 * into fm6_eff's copy of the patch (never into fm6_patch). fm6_morph(tr, 0) = the blend's key (0: nothing morphed; a
 * changed key rebuilds fm6_eff), fm6_morph(tr, p) = apply it to the 155 bytes p. Set by morph.c; null = no morph */
static uint32_t (*fm6_morph)(uint32_t tr, uint8_t *p);
static fm6_lfo_t fm6_lfo[NLIVE];
static int32_t fm6_lfo_v[NLIVE], fm6_lfo_d[NLIVE]; /* this block's LFO value and delay (Q24) */
ENG_MEM_FITS("FM6", sizeof(fm6_note_t) * FM6_POLY);
/* 1 = on this part the memory above FM6's first FM6_POLY_COMB records is the COMB's lines; 0 = it is FM6's records 7 .. 12. Written only by voice.c f2_fm6_share (once a block in the part's control
 * step, core 0, before any voice of the block renders); FM6 (fm6_note_of) and the COMB (chain_f2.c f2_comb_ok) both obey it, so the two never use that memory in the same block */
static uint8_t fm6_comb[NLIVE];
/* the voice bank (fm6_vbank.c; in the pool, zeroed at boot: no bank without the store) */
static uint32_t fm6_bank_used __attribute__((section(".pool")));   /* bit k: B k+1 holds a voice */
static int (*fm6_bank_read)(uint32_t k, uint8_t *pk) __attribute__((section(".pool")));   /* voice k -> pk, 0 = read */

/* SLOT value s is a bank slot (B1..B32): its voice number, else -1 */
static int32_t fm6_bank_slot(int32_t s)
{
    return s > (int32_t)FM6_OWN && s <= (int32_t)(FM6_OWN + FM6_NBANK) ? s - (int32_t)FM6_OWN - 1 : -1;
}
/* SLOT value s is one of the default patches behind the bank (F9..): its number in FM6_XDEFAULT, else -1 */
static int32_t fm6_xslot(int32_t s)
{
    return s >= (int32_t)FM6_XBASE && s < (int32_t)(FM6_XBASE + FM6_NXF) ? s - (int32_t)FM6_XBASE : -1;
}
/* SLOT value s can load: a default slot (F1..F8, F9..), OWN, or a bank slot with a voice */
static int fm6_slot_ok(int32_t s)
{
    int32_t k = fm6_bank_slot(s);
    return k < 0 ? (s >= 0 && s <= (int32_t)FM6_OWN) || fm6_xslot(s) >= 0 : (int)((fm6_bank_used >> k) & 1u);
}

/* ------------------------------------------------------- patch formats --- */
/* the highest value of each byte of the 155-byte voice */
static uint32_t fm6_max(uint32_t i)
{
    static const uint8_t OPMAX[21] = {99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14};
    static const uint8_t VMAX[19] = {99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};
    if (i < 126u)
        return OPMAX[i % 21u];
    if (i < FP_NAME)
        return VMAX[i - 126u];
    return 126u;
}

/* every value inside its range (a name byte outside 32..126 becomes a space) */
static void fm6_sanitize(uint8_t *v)
{
    uint32_t i;
    for (i = 0; i < FP_SIZE; i++) {
        if (i >= FP_NAME)
            v[i] = v[i] < 32u || v[i] > 126u ? ' ' : v[i];
        else if (v[i] > fm6_max(i))
            v[i] = (uint8_t)fm6_max(i);
    }
    v[FP_SIZE] = 0;
}

/* 128-byte packed record (the 32-voice bank's) -> 155-byte voice; bits a record does not use are ignored */
static void fm6_unpack(const uint8_t *b, uint8_t *v)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = b + k * 17u;
        uint8_t *d = v + k * FP_OP;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[FP_LC] = o[11] & 3u;
        d[FP_RC] = (o[11] >> 2) & 3u;
        d[FP_RS] = o[12] & 7u;
        d[FP_DET] = (o[12] >> 3) & 15u;
        d[FP_AMS] = o[13] & 3u;
        d[FP_KVS] = (o[13] >> 2) & 7u;
        d[FP_OL] = o[14] & 0x7Fu;
        d[FP_MODE] = o[15] & 1u;
        d[FP_FC] = (o[15] >> 1) & 31u;
        d[FP_FF] = o[16] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        v[FP_PR1 + i] = b[102 + i] & 0x7Fu;              /* pitch EG, algorithm */
    v[FP_ALG] &= 31u;
    v[FP_FB] = b[111] & 7u;
    v[FP_OKS] = (b[111] >> 3) & 1u;
    for (i = 0; i < 4u; i++)
        v[FP_LFS + i] = b[112 + i] & 0x7Fu;
    v[FP_LKS] = b[116] & 1u;
    v[FP_LFW] = (b[116] >> 1) & 7u;
    v[FP_LPMS] = (b[116] >> 4) & 7u;
    v[FP_TRNSP] = b[117] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        v[FP_NAME + i] = b[118 + i] & 0x7Fu;
    fm6_sanitize(v);
}

/* 155-byte voice -> 128-byte packed record (7-bit bytes: it travels in SysEx as it is) */
static void fm6_pack(const uint8_t *v, uint8_t *b)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = v + k * FP_OP;
        uint8_t *d = b + k * 17u;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[11] = (uint8_t)((o[FP_LC] & 3u) | (o[FP_RC] & 3u) << 2);
        d[12] = (uint8_t)((o[FP_RS] & 7u) | (o[FP_DET] & 15u) << 3);
        d[13] = (uint8_t)((o[FP_AMS] & 3u) | (o[FP_KVS] & 7u) << 2);
        d[14] = o[FP_OL] & 0x7Fu;
        d[15] = (uint8_t)((o[FP_MODE] & 1u) | (o[FP_FC] & 31u) << 1);
        d[16] = o[FP_FF] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        b[102 + i] = v[FP_PR1 + i] & 0x7Fu;
    b[110] &= 31u;
    b[111] = (uint8_t)((v[FP_FB] & 7u) | (v[FP_OKS] & 1u) << 3);
    for (i = 0; i < 4u; i++)
        b[112 + i] = v[FP_LFS + i] & 0x7Fu;
    b[116] = (uint8_t)((v[FP_LKS] & 1u) | (v[FP_LFW] & 7u) << 1 | (v[FP_LPMS] & 7u) << 4);
    b[117] = v[FP_TRNSP] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        b[118 + i] = v[FP_NAME + i] & 0x7Fu;
}

/* ------------------------------------------- the AMP ENV knobs (DUELL 1.1) --- */
/* Owner 2026-10-25 (FM6_ENV_MAP_V2.md): the part's AMP ENV knobs ATTACK, DECAY, SUSTAIN, RELEASE carry and move the envelopes of the CARRIER operators. The knob's stored value T (0..127, as on
 * every engine: a higher value is longer or higher) is compared with D, the value the loaded patch itself gives (fm6_env_derive: the numbers of the loudest carrier); the sound changes only by
 * T - D, so a knob on D is bit for bit the DX7 voice. The knob shows the DX7 number 0..99 (params.c F_N99): ATTACK, DECAY and RELEASE as 99 minus the DX7 rate (the knob inverts the rate), SUSTAIN
 * as the DX7 level L3. Nothing per sample: D is made in the main loop (fm6_env_look) and in fm6_sync only when something changed */
static int32_t fm6_rate_d(int32_t r) { return ((99 - r) * 127 + 49) / 99; }    /* a DX7 rate -> the knob's stored value (a higher value is slower) */
static int32_t fm6_level_d(int32_t l) { return (l * 127 + 49) / 99; }          /* a DX7 level -> the knob's stored value */
/* the four stored values patch p (155 bytes) gives with algorithm alg: those of its loudest carrier (the highest output level FP_OL; a tie: the one fm6_sync visits first, OP1's side).
 * ATTACK from R1; DECAY from the falling stage with the bigger drop (L1 to L2: R2, L2 to L3: R3), R2 on a tie or no drop; SUSTAIN from L3; RELEASE from R4 */
static void fm6_env_derive(const uint8_t *p, uint32_t alg, int32_t *d)
{
    uint32_t car = fm6_carriers(alg), k, best = 0;
    int32_t top = -1, drop2, drop3;
    const uint8_t *op;
    for (k = 0; k < 6u; k++) {
        uint32_t ki = 5u - k;
        if (((car >> ki) & 1u) && (int32_t)p[ki * FP_OP + FP_OL] > top) {
            top = p[ki * FP_OP + FP_OL];
            best = ki;
        }
    }
    op = p + best * FP_OP;
    drop2 = (int32_t)op[FP_L1] - (int32_t)op[FP_L1 + 1];
    drop3 = (int32_t)op[FP_L1 + 1] - (int32_t)op[FP_L1 + 2];
    d[0] = fm6_rate_d(op[FP_R1]);
    d[1] = fm6_rate_d(drop3 > drop2 ? op[FP_R1 + 2] : op[FP_R1 + 1]);
    d[2] = fm6_level_d(op[FP_L1 + 2]);
    d[3] = fm6_rate_d(op[FP_R1 + 3]);
}
/* the knob's distance from D in DX7 steps (rate steps or levels), rounded away from zero: the first knob step off D already changes the sound */
static int32_t fm6_env_steps(int32_t x) { return x >= 0 ? (x * 99 + 126) / 127 : -((-x * 99 + 126) / 127); }
static uint8_t fm6_dlast[NTRK][4];               /* the numbers the patch gave when the main loop last looked (not saved) */
static uint8_t fm6_dok;                          /* bit tr: fm6_dlast[tr] is valid */
enum { FM6_LOOK_FOLLOW, FM6_LOOK_NEW, FM6_LOOK_KEEP };
/* main loop: the knobs of part tr against its patch. NEW (a sound was loaded): the knobs go on the numbers of the new patch. KEEP (a project or a user preset brought its own knobs with its patch):
 * the knobs stay, the numbers are noted. FOLLOW (every main loop pass): when an edit of the patch or the ALG macro moved the numbers, every knob moves by the same amount (clamped to 0..127), so a knob
 * that was on the number still is, and a knob that had been moved keeps its distance. A part that was not looked at before is KEEP */
static void fm6_env_look(uint32_t tr, int mode)
{
    static const uint8_t ID[4] = {P_ATK, P_DEC, P_SUS, P_REL};
    track_t *t;
    int32_t d[4];
    uint32_t k, e0;
    tr %= NTRK;
    t = &trk[tr];
    if (t->eng_req != ENGI_FM6)
        return;
    e0 = (uint32_t)t->p[P_E0];
    fm6_env_derive(fm6_patch[tr], e0 >= 1u && e0 <= 32u ? e0 - 1u : fm6_patch[tr][FP_ALG] & 31u, d);
    if (mode == FM6_LOOK_FOLLOW && !((fm6_dok >> tr) & 1u))
        mode = FM6_LOOK_KEEP;
    for (k = 0; k < 4u; k++) {
        if (mode == FM6_LOOK_NEW)
            t->p[ID[k]] = (int16_t)d[k];
        else if (mode == FM6_LOOK_FOLLOW && d[k] != (int32_t)fm6_dlast[tr][k])
            t->p[ID[k]] = (int16_t)clamp(t->p[ID[k]] + d[k] - (int32_t)fm6_dlast[tr][k], 0, 127);
        fm6_dlast[tr][k] = (uint8_t)d[k];
    }
    fm6_dok |= (uint8_t)(1u << tr);
}
/* (2026-11-25) the AMP ENV knobs a default FM6 sound shows once loaded (fm6_load_slot: FM6_LOOK_NEW, the numbers its carriers give) into v, from v's SLOT's default patch;
 * 0: a SLOT with no default patch (a bank voice, OWN: the load keeps v's own). The footer's EDITED mark (ui_draw.c snd_differs) */
static int fm6_env_of_slot(int16_t *v)
{
    static const uint8_t ID[4] = {P_ATK, P_DEC, P_SUS, P_REL};
    uint8_t p[FP_SIZE + 1u];
    int32_t d[4], s = v[P_E7], x = fm6_xslot(s);
    uint32_t e0 = (uint32_t)v[P_E0], k;
    if (x >= 0)
        fm6_unpack(FM6_XDEFAULT[x], p);
    else if (s >= 0 && s < (int32_t)FM6_NDEFAULT)
        fm6_unpack(FM6_DEFAULT[s], p);
    else
        return 0;
    fm6_sanitize(p);
    fm6_env_derive(p, e0 >= 1u && e0 <= 32u ? e0 - 1u : p[FP_ALG] & 31u, d);
    for (k = 0; k < 4u; k++)
        v[ID[k]] = (int16_t)d[k];
    return 1;
}
/* a card is one of part t's four AMP ENV knobs on FM6: 0..3 (ATTACK .. RELEASE), else -1 (the reset puts such a knob on the number the patch gives, ui_input.c reset_desc) */
static int32_t fm6_env_knob(const track_t *t, const int16_t *vp)
{
    if (t->eng_req != ENGI_FM6 || vp < &t->p[P_ATK] || vp > &t->p[P_REL])
        return -1;
    return (int32_t)(vp - &t->p[P_ATK]);
}
/* the number the patch gives for part t's knob k */
static int32_t fm6_env_value(const track_t *t, uint32_t k)
{
    int32_t d[4];
    uint32_t tr = (uint32_t)(t - trk) % NTRK, e0 = (uint32_t)t->p[P_E0];
    fm6_env_derive(fm6_patch[tr], e0 >= 1u && e0 <= 32u ? e0 - 1u : fm6_patch[tr][FP_ALG] & 31u, d);
    return d[k & 3u];
}

/* ---------------------------------------------------- the track's patch --- */
/* track tr's patch = v (155 bytes, sanitized). Main loop: the ISR takes it at its next block */
static void fm6_set_patch(uint32_t tr, const uint8_t *v)
{
    uint8_t s[FP_SIZE + 1u];
    tr %= NTRK;
    memcpy(s, v, FP_SIZE);
    fm6_sanitize(s);                                /* not in place: fm6_sync must never copy an unsanitized byte */
    memcpy(fm6_patch[tr], s, FP_SIZE + 1u);
    RING_PUBLISH();
    fm6_pgen[tr]++;
}

/* SLOT value s < FM6_NDEFAULT: that default patch into track tr; a bank slot: its voice (0 = loaded; 1 = the bank
 * has none there, nothing changed) */
static int fm6_load_slot(uint32_t tr, uint32_t s)
{
    uint8_t v[FP_SIZE + 1u], pk[FM6_PACKED];
    int32_t k = fm6_bank_slot((int32_t)s), x = fm6_xslot((int32_t)s);
    if (x >= 0) {
        memcpy(pk, FM6_XDEFAULT[x], FM6_PACKED);
    } else if (k < 0) {
        s %= FM6_NDEFAULT;
        memcpy(pk, FM6_DEFAULT[s], FM6_PACKED);
    } else if (!fm6_slot_ok((int32_t)s) || !fm6_bank_read || fm6_bank_read((uint32_t)k, pk)) {
        return 1;
    }
    fm6_unpack(pk, v);
    fm6_set_patch(tr, v);
    fm6_slot[tr % NTRK] = (uint8_t)s;
    fm6_env_look(tr, FM6_LOOK_NEW);                  /* a sound was loaded: the AMP ENV knobs show what its carriers do */
    return 0;
}

/* the SLOT value a patch shows: the default patch it equals unchanged (F n; the one at the SLOT s it had first, then on from there;
 * then F9.. behind the bank), else OWN. The search unpacks up to FM6_NDEFAULT + FM6_NXF patches: a project load does it before it
 * turns the interrupts off (project.c) */
static int32_t fm6_adopt_slot(const uint8_t *patch, int32_t s)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t k, f = s >= 0 && s < (int32_t)FM6_NDEFAULT ? (uint32_t)s : 0u;
    for (k = 0; k < FM6_NDEFAULT; k++) {
        fm6_unpack(FM6_DEFAULT[(f + k) % FM6_NDEFAULT], v);
        if (!memcmp(v, patch, FP_SIZE))
            return (int32_t)((f + k) % FM6_NDEFAULT);
    }
    for (k = 0; k < FM6_NXF; k++) {
        fm6_unpack(FM6_XDEFAULT[k], v);
        if (!memcmp(v, patch, FP_SIZE))
            return (int32_t)(FM6_XBASE + k);
    }
    return (int32_t)FM6_OWN;
}

/* track tr's patch was just put in as its own (a project, a user preset, the editor, a conversion): an FM6 track's
 * SLOT shows the default patch it equals unchanged (F n; the SLOT it had first), else OWN; nothing reloads over it
 * (fm6_poll) */
static void fm6_adopt(uint32_t tr)
{
    track_t *t = &trk[tr % NTRK];
    int32_t s = t->p[P_E7];
    tr %= NTRK;
    fm6_own_ok &= (uint8_t)~(1u << tr);
    if (t->eng_req == ENGI_FM6) {
        s = fm6_adopt_slot(fm6_patch[tr], s);
        t->p[P_E7] = (int16_t)s;
    }
    fm6_slot[tr] = (uint8_t)s;
    fm6_env_look(tr, FM6_LOOK_KEEP);                 /* (a project, a user preset: its own AMP ENV knobs stay) */
}

/* a default sound load put a SLOT value in (a preset, an engine change): its patch (OWN: the patch stays) */
static void fm6_track_loaded(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr < NTRK && t->eng_req == ENGI_FM6) {
        fm6_own_ok &= (uint8_t)~(1u << tr);
        if ((t->p[P_E7] >= 0 && t->p[P_E7] < (int32_t)FM6_NDEFAULT) || fm6_xslot(t->p[P_E7]) >= 0)
            fm6_load_slot(tr, (uint32_t)t->p[P_E7]);
        else
            fm6_adopt(tr);
        fm6_env_look(tr, FM6_LOOK_NEW);              /* (a default sound: the AMP ENV knobs on the numbers of its patch) */
    }
}

/* power-on: every track the init voice (what a project stores for the tracks that never played FM6) */
static void fm6_init(void)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t tr;
    fm6_unpack(FM6_INIT, v);
    for (tr = 0; tr < NTRK; tr++) {
        fm6_set_patch(tr, v);
        fm6_slot[tr] = 0xFFu;
    }
}

/* main loop: SLOT turned (a knob, the editor, MIDI, motion) -> that default patch or bank voice; from OWN the own
 * patch is kept aside (fm6_own), and turning back to OWN brings it back. A bank slot without a voice (the editor, a
 * MIDI CC) is refused: SLOT goes back to what it was, nothing loads */
static void fm6_poll(void)
{
    uint32_t tr, bit;
    for (tr = 0; tr < NTRK; tr++) {
        int32_t s = trk[tr].p[P_E7];
        bit = 1u << tr;
        if (trk[tr].eng_req != ENGI_FM6) {
            fm6_dok &= (uint8_t)~bit;
            continue;
        }
        fm6_env_look(tr, FM6_LOOK_FOLLOW);           /* (the AMP ENV knobs follow an edit of the patch or the ALG macro) */
        if (s == fm6_slot[tr])
            continue;
        if (s < 0 || (s >= (int32_t)FM6_NDEFAULT && fm6_bank_slot(s) < 0 && fm6_xslot(s) < 0)) {   /* OWN */
            if (fm6_own_ok & bit) {
                uint8_t v[FP_SIZE + 1u];
                fm6_unpack(fm6_own[tr], v);
                fm6_set_patch(tr, v);
            }
            fm6_own_ok &= (uint8_t)~bit;
            fm6_slot[tr] = FM6_OWN;
            if (s != FM6_OWN)
                trk[tr].p[P_E7] = FM6_OWN;
            continue;
        }
        if (fm6_slot[tr] == FM6_OWN && !(fm6_own_ok & bit) && fm6_slot_ok(s)) {
            fm6_pack(fm6_patch[tr], fm6_own[tr]);
            fm6_own_ok |= (uint8_t)bit;
        }
        if (fm6_load_slot(tr, (uint32_t)s))                  /* a bank slot without a voice: SLOT back */
            trk[tr].p[P_E7] = (int16_t)(fm6_slot[tr] <= FM6_OWN + FM6_NBANK + FM6_NXF ? fm6_slot[tr] : FM6_OWN);
    }
}

/* -------------------------------------------------------------- macros --- */
/* the AMP ENV knobs ek against the numbers patch p itself gives: their steps off the patch -> eoff, the knobs noted in env; 1 when any is off (flash, as fm6_env_apply: see there) */
__attribute__((noinline)) static uint32_t fm6_env_offsets(int16_t *env, const uint8_t *p, uint32_t alg, const int16_t *ek, int32_t *eoff)
{
    int32_t ed[4], k;
    uint32_t on = 0;
    fm6_env_derive(p, alg, ed);
    for (k = 0; k < 4; k++) {
        env[k] = (uint8_t)ek[k];
        eoff[k] = fm6_env_steps(clamp(ek[k], 0, 127) - ed[k]);
        on |= (uint32_t)(eoff[k] != 0);
    }
    return on;
}
/* one carrier's envelope moved by the knobs' steps eoff (ATTACK R1, DECAY R2 and R3, SUSTAIN L2 and L3 together never above the larger of the two (a decay never becomes a swell), RELEASE R4). Kept out of fm6_sync
 * (range Z, tools/ram_fns_z.py) and out of the RAM: it runs only when the patch or a knob changed, and the pool's tail rule (8,192 B) has no room for its bytes there */
__attribute__((noinline)) static void fm6_env_apply(uint8_t *op, const int32_t *eoff)
{
    static const uint8_t RI[4] = {0, 1, 1, 3};
    int32_t l2 = op[FP_L1 + 1], l3 = op[FP_L1 + 2], cap = l2 > l3 ? l2 : l3, j;
    for (j = 0; j < 4; j++)
        op[FP_R1 + j] = (uint8_t)clamp(op[FP_R1 + j] - eoff[RI[j]], 0, 99);
    if (eoff[2]) {
        int32_t n2 = clamp(l2 + eoff[2], 0, 99), n3 = clamp(l3 + eoff[2], 0, 99);
        op[FP_L1 + 1] = (uint8_t)(n2 > cap ? cap : n2);
        op[FP_L1 + 2] = (uint8_t)(n3 > cap ? cap : n3);
    }
}
/* the patch through E0..E6 (audio ISR; cheap when nothing changed) */
static void fm6_sync(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk), k, j, car, n = 0;
    const int16_t *e = &t->p[P_E0];
    int32_t meg, step, eoff[4];
    uint32_t mk, eon = 0;
    const int16_t *ek = &t->p[P_ATK];                           /* the AMP ENV knobs: P_ATK, P_DEC, P_SUS, P_REL follow each other */
    if (tr >= NLIVE)
        return;
    mk = fm6_morph ? fm6_morph(tr, 0) : 0u;
    if (fm6_eff[tr].ok && fm6_eff[tr].gen == fm6_pgen[tr] && fm6_eff[tr].mk == mk) {
        for (k = 0; k < 7u && fm6_eff[tr].e[k] == e[k]; k++)
            ;
        if (k == 7u && fm6_eff[tr].env[0] == ek[0] && fm6_eff[tr].env[1] == ek[1] && fm6_eff[tr].env[2] == ek[2] && fm6_eff[tr].env[3] == ek[3])
            return;
    }
    fm6_eff[tr].gen = fm6_pgen[tr];
    memcpy(fm6_eff[tr].p, fm6_patch[tr], FP_SIZE);
    fm6_eff[tr].mk = mk;
    eon = fm6_env_offsets(fm6_eff[tr].env, fm6_eff[tr].p, e[0] >= 1 && e[0] <= 32 ? (uint32_t)e[0] - 1u : fm6_eff[tr].p[FP_ALG] & 31u, ek, eoff);   /* (before the morph: the knobs never move with it) */
    if (mk)
        fm6_morph(tr, fm6_eff[tr].p);
    for (k = 0; k < 7u; k++)
        fm6_eff[tr].e[k] = e[k];
    {
        uint8_t *p = fm6_eff[tr].p;
        uint32_t alg = e[0] >= 1 && e[0] <= 32 ? (uint32_t)e[0] - 1u : p[FP_ALG] & 31u;
        fm6_eff[tr].alg = (uint8_t)alg;
        fm6_eff[tr].fb = (uint8_t)clamp(p[FP_FB] + e[1], 0, 7);
        car = fm6_carriers(alg);
        meg = clamp(e[4], -64, 63) * 40 / 64;               /* MEG: rate steps (+ slower) */
        step = clamp(e[6], 0, 127) * (12 * 13981) / 127;    /* DTUN: up to 12 cents a step (1 cent = 13981) */
        for (k = 0; k < 6u; k++) {
            uint8_t *op = p + (5u - k) * FP_OP;              /* OP1 first: carriers in their order */
            uint32_t ki = 5u - k;
            fm6_eff[tr].dt[ki] = 0;
            if ((car >> ki) & 1u) {                          /* carriers 0, +1, -1, +2, -2, +3 steps apart */
                static const int8_t SPREAD[6] = {0, 1, -1, 2, -2, 3};
                fm6_eff[tr].dt[ki] = SPREAD[n++] * step;
                if (eon)                                     /* the AMP ENV knobs: every carrier's envelope by the same steps (a higher knob is slower or higher) */
                    fm6_env_apply(op, eoff);
                continue;
            }
            if (!op[FP_MODE])
                op[FP_FC] = (uint8_t)clamp(op[FP_FC] + e[3], 0, 31);
            for (j = 0; j < 4u; j++)
                op[FP_R1 + j] = (uint8_t)clamp(op[FP_R1 + j] - meg, 0, 99);
            op[FP_KVS] = (uint8_t)clamp(op[FP_KVS] + e[5], 0, 7);
        }
        fm6_lfo_reset(&fm6_lfo[tr], p);
    }
    fm6_eff[tr].ok = 1;
}

/* --------------------------------------------------------------- voice --- */
static fm6_note_t *fm6_note_of(track_t *t, voice_t *v)
{
    uint32_t i;
    if (t < &trk[0] || t >= &trk[NLIVE])
        return 0;
    i = (uint32_t)(v - t->v);
    return i < (fm6_comb[t - trk] ? FM6_POLY_COMB : FM6_POLY) ? (fm6_note_t *)ENG_MEM(t - trk) + i : 0;
}

static void fm6_note_on(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk);
    const uint8_t *p;
    if (!n)
        return;
    fm6_sync(t);
    p = fm6_eff[tr].p;
    fm6_note_init(n, p, (int32_t)v->note + p[FP_TRNSP] - 24, v->mvel ? v->mvel : v->vel,
                  (!v->env && !v->env_out) || !n->live);    /* from silence: phases and gains from 0 */
    fm6_lfo_key(&fm6_lfo[tr]);
}

static void fm6_block(track_t *t)       /* once a block and part: the macros, the LFO */
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr >= NTRK)
        return;
    fm6_sync(t);
    fm6_lfo_v[tr] = fm6_lfo_sample(&fm6_lfo[tr]);
    fm6_lfo_d[tr] = fm6_lfo_delay(&fm6_lfo[tr]);
}

/* the SUB LAYER's follow (chain_sub.c; FM6 owns its amplitude, the operators' envelopes are inside its signal): voice v's level as the block just rendered left it, 0..1 as Q15. It is the loudest
 * carrier's gain_out (fm6_note_t, Q24: the operator's linear amplitude, which fm6_op_run multiplies the sine by) against 2^25, the gain of a carrier at full level (one carrier at full: VOICE_FS / 2
 * at the output, as fm6_render's comment has it). Read only; once a block, after fm6_render */
static __attribute__((noinline)) int32_t fm6_sub_follow(track_t *t, voice_t *v)
{
    const fm6_note_t *n = fm6_note_of(t, v);
    uint32_t car, k;
    int32_t g = 0;
    if (!n || !n->live)
        return 0;
    car = fm6_carriers(fm6_eff[t - trk].alg);
    for (k = 0; k < 6u; k++)
        if ((car >> k & 1u) && n->op[k].gain_out > g)
            g = n->op[k].gain_out;
    return g >= (1 << 25) ? 32767 : g >> 10;
}

/* every carrier has gone silent for good: the voice ends (voice.c, engine_t.done) */
static int fm6_done(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk);
    if (!n || !n->live)
        return 1;
    if (!fm6_note_done(n, fm6_eff[tr].p, fm6_eff[tr].alg))
        return 0;
    n->live = 0;
    return 1;
}

/* DUELL ARP TARGET (SPEC 2.3): the masked operators (bit k: the patch's operator k, OP6 = 0) a pitch offset of the arp's
 * pitch over the root's (Q24 log2, as fm6_note_logfreq: a fixed-frequency operator ignores it) and the arp's gate as a
 * level offset (log2 of again, ~ -10 octaves at 0); dt2 / ul filled, dt2 returned */
static __attribute__((noinline)) const int32_t *atg_fm6(const vmod_t *m, const int32_t *dt, int32_t *dt2, int32_t *ul)
{
    int32_t d = (int32_t)(((int64_t)m->adelta * ((1 << 24) / 12)) >> 4), g = m->again, lg;
    uint32_t k;
    if (g <= 32) {
        lg = -(10 << 24);
    } else {                                            /* log2(g / 32768): the octave, then the mantissa linearly */
        int32_t e = 0;
        uint32_t x = (uint32_t)g;
        while (x < 16384u) {
            x <<= 1;
            e++;
        }
        lg = -(e << 24) - (int32_t)(((32768u - x) << 10));   /* x in [16384, 32768): (x / 32768 - 1) * 2^24 */
    }
    for (k = 0; k < 6u; k++) {
        uint32_t on = (m->amask >> k) & 1u;
        dt2[k] = dt[k] + (on ? d : 0);
        ul[k] = on ? lg : 0;
    }
    return dt2;
}

static void fm6_render(track_t *t, voice_t *v, int32_t *out, uint32_t len, const vmod_t *m)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk), i;
    const uint8_t *p;
    int32_t bus[3 * FM6_N], lf, fb, lvl, k, a, da, dt2[6], ul[6];   /* bus: the block (first FM6_N) and fm6_core_render's two operator buses */
    if (!n || !n->live || len != FM6_N)
        return;
    p = fm6_eff[tr].p;
    if (!v->gate && n->down)
        fm6_note_key(n, p, 0);
    lf = fm6_note_logfreq(m->pitch16 + (p[FP_TRNSP] - 24) * 16, m->fine);
    fb = clamp(fm6_eff[tr].fb + ((m->shape - (64 << 8)) >> 11), 0, 7);
    lvl = clamp(t->p[P_E2], -64, 63) * 24 + clamp(m->cutoff >> 8, -150, 150) * 16;   /* microsteps */
    fm6_note_ol(n, p);                                  /* (DUELL MORPH: an OL that moved under the note) */
    if (m->amask) {                                     /* DUELL ARP TARGET (SPEC 2.3): operators on the arp's pitch */
        if (!fm6_note_compute(n, p, bus, fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg, fb,
                              atg_fm6(m, fm6_eff[tr].dt, dt2, ul), lvl << 16, ul))
            return;
    } else if (!fm6_note_compute(n, p, bus, fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg, fb, fm6_eff[tr].dt,
                                 lvl << 16, 0)) {
        return;                                         /* every carrier below the threshold */
    }
    /* the voice's amplitude ramp x VOICE_FS (one carrier at full: VOICE_FS / 2), six voices in unison ~ one */
    k = t->p[P_VOICE] == V_UNISON ? VOICE_FS * 2 / 5 : VOICE_FS;
    a = mulq15(m->amp0, k);
    da = (mulq15(m->amp1, k) - a) >> FM6_LG_N;
    for (i = 0; i < FM6_N; i++) {
        int32_t x = bus[i] - n->dc;
        n->dc += x >> 10;                                 /* a one-pole high-pass, ~7 Hz: FM puts sidebands at 0 Hz */
        a += da;
        out[i] += (int32_t)(((int64_t)x * a) >> 26);
    }
}

/* --------------------------------------------------------- the engine --- */
static const char *const N_FM6_ALG[] = {"PAT", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                        "14", "15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25",
                                        "26", "27", "28", "29", "30", "31", "32", 0};
static const char *const N_FM6_PATCH[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "OWN",
                                          "B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8", "B9", "B10", "B11", "B12",
                                          "B13", "B14", "B15", "B16", "B17", "B18", "B19", "B20", "B21", "B22", "B23",
                                          "B24", "B25", "B26", "B27", "B28", "B29", "B30", "B31", "B32", "F9", "F10", "F11", 0};
_Static_assert(NELEM(N_FM6_PATCH) == FM6_OWN + FM6_NBANK + FM6_NXF + 2u, "a SLOT name per value");

/* {ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN, SLOT}: the default patch F1..F8 as it is, DTUN on the pad */
static const preset_t FM6_PRESETS[] = {
    {"TINE EP", {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 0}, 0, 0, FX(0, 45, 25, 35), PAT(6)},
    {"BELL", {0, 0, 0, 0, 0, 0, 0, 1}, {0, 0, 127, 0}, 0, 0, FX(0, 10, 30, 70), PAT(7)},
    {"FM BASS", {0, 0, 0, 0, 0, 0, 0, 2}, {0, 0, 127, 0}, 0, 1, FX(0, 0, 10, 10), PAT(2)},
    {"BRASS", {0, 0, 0, 0, 0, 0, 0, 3}, {0, 0, 127, 0}, 0, 0, FX(0, 25, 20, 40), PAT(4)},
    {"PAD", {0, 0, 0, 0, 0, 0, 30, 4}, {0, 0, 127, 0}, 0, 0, FX(0, 60, 30, 70), PAT(5)},
    {"MARIMBA", {0, 0, 0, 0, 0, 0, 0, 5}, {0, 0, 127, 0}, 0, 0, FX(0, 0, 25, 40), PAT(3)},
    {"ORGAN", {0, 0, 0, 0, 0, 0, 0, 6}, {0, 0, 127, 0}, 0, 0, FX(10, 40, 0, 30), PAT(6)},
    {"PLUCK", {0, 0, 0, 0, 0, 0, 0, 7}, {0, 0, 127, 0}, 0, 0, FX(0, 20, 35, 30), PAT(13)},
};

/* 0.2.18 (page-order audit, finding 1): the cards show SLOT first (it loads a whole patch and so replaces what the cards after it hold), then ALG FB MLVL / MRAT MEG VMOD DTUN.
 * Card position -> E index; the stored ids E1..E8 (P_E0..P_E0+7) do not move, nor do patches, multis, projects, the matrix's E1..E8 or MIDI LEARN */
static const uint8_t FM6_UIORD[8] = {7, 0, 1, 2, 3, 4, 5, 6};
static const engine_t ENG_FM6 = {
    .name = "FM6",
    .page_title = {"PATCH", "MACRO"},   /* (EDIT 1: SLOT ALG FB MLVL; EDIT 2: MRAT MEG VMOD DTUN) */
    .edit = {
        {"ALG", F_INT, 0, 32, 0, N_FM6_ALG, 0},
        {"FB", F_INT, -7, 7, 0, 0, 0},
        {"MLVL", F_BIPCT, -64, 63, 0, 0, 0},
        {"MRAT", F_INT, -16, 16, 0, 0, 0},
        {"MEG", F_BIPCT, -64, 63, 0, 0, 0},
        {"VMOD", F_INT, -7, 7, 0, 0, 0},
        {"DTUN", F_PCT, 0, 127, 0, 0, 0},
        {"SLOT", F_INT, 0, FM6_OWN + FM6_NBANK + FM6_NXF, 0, N_FM6_PATCH, 0},
    },
    .presets = FM6_PRESETS,
    .npresets = NELEM(FM6_PRESETS),
    .note_on = fm6_note_on,
    .render = fm6_render,
    .knob = {P_E2, P_E3, P_E4, P_E7},
    .poly = FM6_POLY,
    .block = fm6_block,
    .ownenv = 1,
    .uiord = FM6_UIORD,
    .done = fm6_done,
    .mem = sizeof(fm6_note_t) * FM6_POLY,
    .atgt = ATG_FM6,             /* ARP TARGET: OP1..OP6 (SPEC 2.3) */
    .ufilt = 1,                 /* no filter of its own: the multimode filter (DUELL 0.2.9; voice.c uf_run: CUT RES MODE SLOPE, P_FREEA..D) */
};

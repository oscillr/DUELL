/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define PROJ_MAGIC 0x46554E42u
#define PROJ_PHYS 2u
#define PROJ_REV 9u
#define PROJ_MB_N 7u
#define PROJ_BV_MAX 204u
#define PROJ_DR 2u
#define PROJ_NAME_LEN 12u
#define PROJ_RC 4u
typedef struct {
    int16_t p[P_COUNT];
    int16_t x[NX];
    uint8_t engine, preset;
    step_t step[NSTEP];
} proj_trk_t;
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel;
    uint8_t parts;
    uint8_t phys;
    uint8_t bm;
    proj_trk_t t[NTRK];
    uint8_t xe_n[NSHOWN];
    xb_edit_t xe[NSHOWN][XB_MAX];
    uint8_t mb[NSHOWN][PROJ_MB_N];
    uint8_t bvn[NSHOWN];
    uint8_t bv[NSHOWN][PROJ_BV_MAX];
    motion_store_t motion;
    uint8_t fm6[NTRK][FM6_PACKED];
    char name[PROJ_NAME_LEN];
    uint32_t sum;
} project_t;
#define PROJ_STORE_SIZE 3840u
#define PROJ_NAME_OFF (PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN)
static uint8_t cv_was[NTRK];
#define PROJ_NTRK NTRK
#define PROJ_FM6_OFF (PROJ_NAME_OFF - PROJ_NTRK * FM6_PACKED)
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_SIZE]; } project_store_t;
_Static_assert(G_COUNT == 27u, "FUN11 globals: 27");
_Static_assert(sizeof(project_store_t) == 3840u, "FUN11 size");

static uint32_t proj_hash(const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q) && motion_valid(&q->motion); }

static int proj_engines_ok(const project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (q->t[t].engine >= NENGINES)
            return 0;
    return 1;
}
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st);
static int proj_import(project_t *q, const void *b, int n)
{
    return n == (int)PROJ_STORE_SIZE && proj_unpack(q, b, PROJ_STORE_SIZE) && proj_engines_ok(q);
}

static uint32_t proj_name_get(char *d, const uint8_t *s)
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

_Static_assert(68u + PROJ_NTRK * (P_COUNT + 2u + NSTEP * 9u + 1u + 255u + 1u + PROJ_BV_MAX) + sizeof(motion_store_t) <= PROJ_FM6_OFF &&
               NX <= 255u && PROJ_NTRK == NSHOWN && P_COUNT <= 127u && PROJ_FM6_OFF + PROJ_NTRK * FM6_PACKED + PROJ_NAME_LEN + 4u == PROJ_STORE_SIZE,
               "FUN11: the parts' values, extension slots, edit lists, steps and motion fit before the FM6 patches (else a save fails)");
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i; uint32_t magic = PROJ_MAGIC, size = PROJ_STORE_SIZE, sum;
    motion_store_t mo;
    for (t = 0; t < PROJ_NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++)
            if (q->fm6[t][i] > 127u) return 0;
    if (!motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    memset(&mo, 0, sizeof mo);
    mo.on = (uint8_t)(q->motion.on & ((1u << PROJ_NTRK) - 1u));
    for (i = 0; i < q->motion.count && i < MOTION_MAX; i++)
        if (MOTION_TRK(&q->motion.event[i]) < PROJ_NTRK)
            mo.event[mo.count++] = q->motion.event[i];
    memset(out, 0, sizeof *out); memcpy(b, &magic, 4); memcpy(b + 4, &size, 4);
    memcpy(b + 8, q->g, sizeof q->g); b[62] = (uint8_t)(q->sel < PROJ_NTRK ? q->sel : 0u); b[63] = q->parts; b[64] = q->phys; b[65] = q->bm & (1u | PROJ_DR | PROJ_RC);
    b[66] = P_COUNT;
    b[67] = PROJ_REV;
    for (t = 0; t < PROJ_NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) {
            if (q->t[t].p[i] < -64 || q->t[t].p[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].p[i] + 64);
        }
        b[pos++] = NX;
        for (i = 0; i < NX; i++) {
            if (q->t[t].x[i] < -64 || q->t[t].x[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].x[i] + 64);
        }
        if (q->bvn[t] > PROJ_BV_MAX) return 0;
        b[pos++] = q->bvn[t];
        memcpy(b + pos, q->bv[t], q->bvn[t]);
        pos += q->bvn[t];
        b[pos++] = q->t[t].engine; b[pos++] = q->t[t].preset;
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = step_ratchet(s) - 1u;
            uint32_t nd = (uint32_t)step_nudge(s) & 15u;
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_NUDGE)) || s->probability > 101u)
                return 0;
            for (uint32_t j = 0; j < 4u; j++)
                b[pos++] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | (nd >> j & 1u) << 7);
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5);
            b[pos++] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7);
            b[pos++] = 0; b[pos++] = 0;
            b[pos++] = (uint8_t)(s->probability | (r >> 1) << 7);
        }
    }
    if (pos + sizeof mo > PROJ_FM6_OFF) return 0;
    memcpy(b + pos, &mo, sizeof mo);
    memcpy(b + PROJ_FM6_OFF, q->fm6, PROJ_NTRK * sizeof q->fm6[0]);
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st)
{
    uint32_t pos = 68u, t, i, magic, size, sum, onx;
#ifndef PROJ_HOST
    cv_part_t old[PROJ_NTRK];
#endif
    memcpy(&magic, b, 4); memcpy(&size, b + 4, 4); memcpy(&sum, b + st - 4u, 4);
    if (st != PROJ_STORE_SIZE || magic != PROJ_MAGIC || size != st || sum != proj_hash(b, st - 4u) ||
        b[66] != P_COUNT || (b[67] != PROJ_REV && b[67] != 8u) || b[63] != NPART || b[64] != PROJ_PHYS)
        return 0;
    memset(q, 0, sizeof *q); q->magic = PROJ_MAGIC; q->size = sizeof *q;
    memcpy(q->g, b + 8, sizeof q->g); q->sel = b[62]; q->parts = b[63]; q->phys = b[64]; q->bm = b[65] & (1u | PROJ_DR | PROJ_RC);
    if (q->sel >= PROJ_NTRK)
        q->sel = 0;
    for (t = 0; t < PROJ_NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) { if (b[pos] > 191u) return 0; q->t[t].p[i] = (int16_t)b[pos++] - 64; }
        {
            uint32_t nx = b[pos++], nb;
            onx = nx;
            for (i = 0; i < nx; i++) if (b[pos + i] > 191u) return 0;
            for (i = 0; i < NX; i++) q->t[t].x[i] = (int16_t)(i < nx ? b[pos + i] : xb_def(i)) - 64;
            pos += nx;
            nb = b[pos++];
            if (nb > PROJ_BV_MAX || (t >= NSHOWN && nb)) return 0;
            q->bvn[t] = (uint8_t)nb;
            memcpy(q->bv[t], b + pos, nb);
            pos += nb;
        }
        q->t[t].engine = b[pos++]; q->t[t].preset = b[pos++];
        if (q->t[t].engine >= NENGINES) return 0;
        if (voice_old(q->t[t].p[P_VOICE]))
            q->t[t].p[P_VOICE] = V_MONO, q->t[t].x[X_UNI] = UNI_5X;
        if (onx <= X_SUBCLEAN && q->t[t].engine == ENGI_ANALOG)
            q->t[t].p[P_E5] = ENG_ANALOG.edit[5].def;
#ifndef PROJ_HOST
        cv_was[t] = b[67] == 8u ? (uint8_t)(q->t[t].engine + 1u) : 0u;
        q->t[t].preset = cv_preset(q->t[t].engine, q->t[t].preset);
        if (b[67] == 8u && !cv_dense(&q->t[t].engine, q->t[t].p, q->t[t].x, q->bv[t], &q->bvn[t], &old[t])) return 0;
        if (q->t[t].engine == ENGI_TRIO) return 0;
#endif
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i]; uint32_t meta, nd = 0;
            for (uint32_t j = 0; j < 4u; j++) {
                nd |= (uint32_t)(b[pos] >> 7) << j;
                s->note[j] = b[pos++] & 127u;
            }
            meta = b[pos++];
            s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
            s->vel = b[pos] & 127u; meta |= (b[pos++] & 128u) << 1;
            pos += 2u;
            s->probability = b[pos] & 127u; meta |= (b[pos++] & 128u) << 2;
            if ((meta & 255u) > 127u || s->n > 4u || s->time > ST_REST || s->probability > 101u) return 0;
            step_set_ratchet(s, (meta >> 8) + 1u);
            step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
        }
    }
    memcpy(&q->motion, b + pos, sizeof q->motion);
#ifndef PROJ_HOST
    if (b[67] == 8u && q->motion.count <= MOTION_MAX)
        cv_locks(&q->motion, old);
#endif
    if (q->motion.count <= MOTION_MAX)
        motion_sanitize(&q->motion);
    if (!motion_valid(&q->motion) || (q->motion.on >> PROJ_NTRK)) return 0;
    for (i = 0; i < q->motion.count; i++)
        if (MOTION_TRK(&q->motion.event[i]) >= PROJ_NTRK) return 0;
    for (t = 0; t < PROJ_NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++)
            q->fm6[t][i] = b[PROJ_FM6_OFF + t * FM6_PACKED + i] & 0x7Fu;
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(q->name, n, proj_name_get(n, b + PROJ_NAME_OFF));
    }
    q->sum = proj_sum(q);
    return 1;
}

#ifndef PROJ_HOST
static project_t proj_scratch_mem
    SCRATCH_BSS;
#if FM1_BIG_SCREEN
static void fm1bs_take(void);
static project_t *proj_scratch_take(void) { fm1bs_take(); return &proj_scratch_mem; }
#define proj_scratch (*proj_scratch_take())
#else
#define proj_scratch proj_scratch_mem
#endif
static char proj_name[PROJ_NAME_LEN + 1u]
    __attribute__((section(".pool")));
#define PROJ_NO_SLOT 0xFFu
static uint8_t proj_cur = PROJ_NO_SLOT;
typedef union __attribute__((may_alias)) {
    project_store_t s;
    uint8_t raw[3840];
} proj_wire_t;
_Static_assert(sizeof(proj_wire_t) == sizeof wire_raw, "the work buffer (core.h)");
#define proj_wire_u (*(proj_wire_t *)(void *)wire_raw)
#define proj_wire (proj_wire_u.s)
static uint8_t proj_keep_play;
static uint8_t proj_morph_skip;

static void proj_steps(step_t *s)
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > 4u) s[i].n = 4;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < 4u; j++) s[i].note[j] &= 127u;
    }
}

static void proj_bound(project_t *q)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        proj_steps(q->t[t].step);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i];
            s->flags &= 3u | SF_RATCH | SF_NUDGE;
            s->vel &= 127u;
            if (s->probability > 101u) s->probability = 0;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(q->t[t].engine % NENGINES, i);
            q->t[t].p[i] = (int16_t)param_fit(d, q->t[t].p[i]);
        }
        for (i = 0; i < NX; i++)
            q->t[t].x[i] = (int16_t)(q->t[t].x[i] < -64 ? -64 : q->t[t].x[i] > 127 ? 127 : q->t[t].x[i]);
    }
    q->sum = proj_sum(q);
}

_Static_assert(PROJ_BV_MAX == MBV_MAX, "project.c PROJ_BV_MAX: morph.c MBV_MAX");
static void project_capture(project_t *p)
{
    uint32_t i;
    uint32_t f = motion_guard();
    memset(p, 0, sizeof *p);
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = song.g[i];
    p->sel = song.sel;
    p->parts = NPART;
    p->phys = PROJ_PHYS;
    p->bm = (song.chs ? 0u : 1u) | PROJ_DR | PROJ_RC;
    for (i = 0; i < NTRK; i++) {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[i].p[j] = motion_base_value(&trk[i], j);
        for (uint32_t j = 0; j < NX; j++) p->t[i].x[j] = (int16_t)(XV(&trk[i], j) < -64 ? -64 : XV(&trk[i], j) > 127 ? 127 : XV(&trk[i], j));
        p->t[i].engine = trk[i].eng_req;
        p->t[i].preset = trk[i].preset;
        memcpy(p->t[i].step, trk[i].step, sizeof trk[i].step);
        fm6_pack(fm6_patch[i], p->fm6[i]);
        if (i < NSHOWN) {
            int16_t ref[EXT_P_LEN];
            memset(ref, 0, sizeof ref);
            for (uint32_t j = 0; j < P_COUNT; j++) ref[j] = p->t[i].p[j];
            for (uint32_t j = 0; j < NX; j++) ref[XW_BASE + j] = p->t[i].x[j];
            p->bvn[i] = (uint8_t)morph_bv_make(i, ref, p->bv[i]);
            if (!morph_blk_peek(i, p->mb[i]))
                memset(p->mb[i], 0, PROJ_MB_N);
            p->xe_n[i] = (uint8_t)morph_edits(i, p->xe[i]);
        }
    }
    p->motion = motion;
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    p->sum = proj_sum(p);
}

#include "multi.c"

static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    int16_t fit[NTRK][P_COUNT];
    uint8_t fv[NTRK][FP_SIZE + 1u];
    int32_t fslot[NTRK];
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    if (p != input) memcpy(p, input, sizeof *p);
    if (!proj_keep_play)
        transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    panic_keep = 0;
    for (k = 0; k < NTRK; k++) {
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(e, i);
            fit[k][i] = (int16_t)param_fit(d, s->p[i]);
        }
        proj_steps(p->t[k].step);
        fm6_unpack(p->fm6[k], fv[k]);
        fslot[k] = e == ENGI_FM6 ? fm6_adopt_slot(fv[k], fit[k][P_E7]) : fit[k][P_E7];
    }
    fm1_irq_off();
    if (!proj_keep_play) {
        seq_stop();
        transport_req = 0;
    }
    motion = p->motion;
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            song.g[i] = (int16_t)(i == G_TUNE && (p->g[i] < TUNE_MIN || p->g[i] > TUNE_MAX) ? TUNE_DEF :
                                  i == G_SHPITCH && p->g[i] != SHP_DOWN ? SHP_UP :    
                                  clamp(p->g[i], GP[i].min, GP[i].max));
    song.chs = p->bm & 1u ? 0 : 1;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;
        t->eng_req = (uint8_t)e;
        t->user = 0;
        memcpy(t->p, fit[k], sizeof fit[k]);
        if (!(p->bm & PROJ_RC)) {
            t->p[P_FREEB] = (int16_t)res_new(t->p[P_FREEB], res_law1(t->p[P_FREED]));
            t->p[P_RES2] = (int16_t)res_new(t->p[P_RES2], res_law2(t->p[P_TWTYPE]));
        }
        for (i = 0; i < NX; i++)
            XV(t, i) = i == X_DRIFT && !(p->bm & PROJ_DR) ? 0 : s->x[i];
        t->preset = (uint8_t)(ds_count(e) ? s->preset % ds_count(e) : 0u);
        memcpy(t->step, s->step, sizeof t->step);
        fm6_set_patch(k, fv[k]);
        fm6_env_look(k, FM6_LOOK_KEEP);
        fm6_own_ok &= (uint8_t)~(1u << k);
        if (e == ENGI_FM6)
            t->p[P_E7] = (int16_t)fslot[k];
        fm6_slot[k] = (uint8_t)fslot[k];
        (void)mod_legacy_move(t);
        mod_preselect(t);
        mod_compact(t);
    }
    song.sel = (uint8_t)(p->sel < NTRK ? p->sel : 0u);
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = PROJ_NO_SLOT;
    pat_from_set(0);
    undo.trk = 0;
    undo_depth++;
    for (k = 0; k < NTRK; k++)
        pat_sig[k] = ~steps_sig(&trk[k]);
    undo_depth--;
    morph_ld_rc = !(p->bm & PROJ_RC);
    morph_ld_old = !(p->bm & PROJ_DR);
    if (!proj_morph_skip)
        for (k = 0; k < NSHOWN; k++)
            if (p->bvn[k])
                morph_load_part_v(k, p->bv[k]);
    morph_ld_old = morph_ld_rc = 0;
    sync_reload = 1;
    ui.force = 1;
    ui_message("LOADED");
    memset(snd_said, 0, sizeof snd_said);
    return 0;
}
#include "settings_persist.c"
#if FELUCCA_FLASH
static persist_lead_t persist_saved __attribute__((section(".pool")));
static uint32_t persist_saved_map;
static uint32_t persist_saved_fav __attribute__((section(".pool")));
static uint32_t persist_map_crc(const uint16_t *map) { return st_crc32(map, 2u * MAP_N); }
static void persist_note(const persist_t *p)
{
    memcpy(&persist_saved, p, sizeof persist_saved);
    persist_saved_fav = st_crc32(&p->favorites, sizeof p->favorites);
    persist_saved_map = persist_map_crc(p->map);
}
static void persist_base(persist_t *p)
{
    memset(p, 0, sizeof *p);
    memcpy(p, &persist_saved, sizeof persist_saved);
}
static int persist_is_saved(const persist_t *p)
{
    return !memcmp(p, &persist_saved, sizeof persist_saved) && st_crc32(&p->favorites, sizeof p->favorites) == persist_saved_fav && persist_map_crc(p->map) == persist_saved_map;
}
static uint8_t persist_pending;
static uint32_t persist_retry_ms;
#endif

#define VELO_CAL_MAX 128u
#if !FELUCCA_FLASH
static uint8_t velo_ram[VELO_CAL_MAX];
static int velo_ram_n = -1;
#endif
#if DUELL_VELO
int velo_cal_load(uint8_t *buf, uint32_t n)
#else
static int velo_cal_load(uint8_t *buf, uint32_t n)
#endif
{
    if (!buf || !n)
        return -1;
#if FELUCCA_FLASH
    return flash_ok ? st_load(OBJ_VELO, buf, n < VELO_CAL_MAX ? n : VELO_CAL_MAX) : -1;
#else
    if (velo_ram_n < 0 || (uint32_t)velo_ram_n > n)
        return -1;
    memcpy(buf, velo_ram, (uint32_t)velo_ram_n);
    return velo_ram_n;
#endif
}
#if DUELL_VELO
int velo_cal_save(const uint8_t *buf, uint32_t n)
#else
static int velo_cal_save(const uint8_t *buf, uint32_t n)
#endif
{
    if (!buf || !n || n > VELO_CAL_MAX)
        return -1;
#if FELUCCA_FLASH
    return flash_ok ? st_save(OBJ_VELO, buf, n) : -1;
#else
    memcpy(velo_ram, buf, n);
    velo_ram_n = (int)n;
    return 0;
#endif
}

#if FELUCCA_FLASH
static uint32_t flash_jedec;
#endif
static void persist_boot(void)
{
#if FELUCCA_FLASH
    persist_t p;
    uint32_t f = irq_save();
    flash_jedec = FL_FAR(fl_jedec_ram)();
    flash_ok = flash_jedec == 0x856014u
            || flash_jedec == 0xB36014u;
    irq_restore(f);
    if (!flash_ok) {
        settings_defaults(favorites.defaults[15]);
        return;
    }
    fl_plain_window_init();
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n))
            persist_note(&p);
        else {
            first_boot_pending = 1;
            settings.magic = 0;
            panel.magic = 0;
            settings_defaults(favorites.defaults[15]);
        }
    }
    multi_boot();
    up_boot();
#else
    settings_defaults(favorites.defaults[15]);
#endif
}

static int erase_busy(void);
static int autosave_quiet(void);
static void settings_poll(void)
{
#if FELUCCA_FLASH
    persist_t p;
    if (erase_busy())
        return;
    ps_poll();
    if (!persist_pending || !flash_ok || !autosave_quiet() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    persist_base(&p);
    settings_export(&p);
    if (persist_is_saved(&p)) {
        persist_pending = 0;
        return;
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_note(&p);
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if FELUCCA_FLASH
    persist_pending = 1;
#endif
    settings_poll();
}

#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;
    uint32_t t, last, poll;
    uint32_t writes;
    uint8_t wrote, err;
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        for (j = 0; j < NX; j++)
            h = as_mix(h, &XV(t, j), 2u);
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, t->step, sizeof t->step);
        h = as_mix(h, fm6_patch[i], sizeof fm6_patch[i]);
    }
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &(uint32_t){morph_sig()}, 4u);
    return as_mix(h, proj_name, sizeof proj_name);
}

#ifndef TAIL_QUIET
#define TAIL_QUIET() 1
#endif
static int autosave_quiet(void)
{
    uint32_t k, i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return TAIL_QUIET();
}

static void autosave_hold(void) { as.t = fm1_ms; }

static void autosave_poll(void)
{
#if FELUCCA_FLASH
    uint32_t sig;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || (ui_prefs & PREF_RESTORE_OFF) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    project_capture(&proj_scratch);
    proj_wire_gen++;
    as.err = !proj_pack(&proj_wire, &proj_scratch) || st_save(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

static void boot_unmute(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        trk[k].p[P_MUTE] = 0;
}

static int autosave_boot(int allowed)
{
    int rc = 0;
#if FELUCCA_FLASH
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n)) {
            proj_bound(&proj_scratch);
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                foot_mu_check();
                rc = 1;
                boot_unmute();
            }
        }
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    return rc;
}

#include "erase_data.c"
#if FELUCCA_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
#endif

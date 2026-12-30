/* SPDX-License-Identifier: GPL-3.0-only */
#define MU_NOBJ (MU_SLOTS / 2u)
#define MU_MAGIC 0x314C554Du
#define MU_VER 11u
#define MU_HDR 8u
#define MU_OBJ_MAX 3840u
#define MU_REC_MAX ((MU_OBJ_MAX - MU_HDR) / 2u)
#define MU_NAME_AT 8u
#define MU_G_AT 20u
#define MUF_DR 4u
#define MUF_RC 8u
#define MU_VER_OK(v) ((v) >= 8u && (v) <= MU_VER)
#define MU_NX(v) ((v) == 8u ? 28u : (v) == 9u ? 30u : 31u)
#define MU_STEP 7u
#define MU_PART_FIX (4u + 1u + 8u)
#define MU_VMAX 143u
_Static_assert(sizeof proj_wire_u.raw >= MU_OBJ_MAX && PROJ_NAME_LEN == 12u && NSHOWN == 2u, "multi object staging");
#if FELUCCA_FLASH
_Static_assert(MU_OBJ_MAX <= ST_PAYLOAD_MAX && OBJ_PATCH0 == OBJ_MULTI0 + MU_NOBJ, "a multi object is one storage object");
#endif
#define MU_GLOBAL(i) ((i) == G_BPM || (i) == G_SWING || ((i) >= G_DTIME && (i) <= G_CDEPTH) || (i) == G_RTYPE || \
                      (i) == G_RLOCUT || (i) == G_PINGSPREAD || (i) == G_DMDEP || (i) == G_DMRATE || \
                      (i) == G_DMODE || (i) == G_SHPITCH || (i) == G_SHMOD)
#define MU_G1(i) ((i) < G_COUNT && MU_GLOBAL(i))
#define MU_NG (MU_G1(0) + MU_G1(1) + MU_G1(2) + MU_G1(3) + MU_G1(4) + MU_G1(5) + MU_G1(6) + MU_G1(7) + MU_G1(8) + MU_G1(9) + MU_G1(10) + MU_G1(11) + MU_G1(12) + \
               MU_G1(13) + MU_G1(14) + MU_G1(15) + MU_G1(16) + MU_G1(17) + MU_G1(18) + MU_G1(19) + MU_G1(20) + MU_G1(21) + MU_G1(22) + MU_G1(23) + MU_G1(24) + \
               MU_G1(25) + MU_G1(26))
_Static_assert(G_COUNT == 27u, "MU_NG counts the globals 0..26");
_Static_assert(MU_G_AT + 2u * MU_NG + NSHOWN * (MU_PART_FIX + MBV_MAX + MU_VMAX + NSTEP * MU_STEP + UPF_PT) + 1u + 2u <= MU_REC_MAX,
               "a multi's sound with its End B and its steps always fit its record (only the automation can be cut)");
#define mu_buf (proj_wire_u.raw)
static char mu_names[MU_SLOTS][PROJ_NAME_LEN + 1u] __attribute__((section(".pool")));
static uint16_t mu_used;
#if !FELUCCA_FLASH
static uint8_t mu_ram[MU_NOBJ][MU_OBJ_MAX];
static uint16_t mu_ram_len[MU_NOBJ];
#endif
static int project_restore_runtime(const project_t *input);
#include "duell_multis.h"
static const uint8_t *dm_get(uint32_t d, uint32_t *len, uint8_t *buf)
{
    uint32_t i, pos = DM_BIT_AT[d];
    for (i = 0; i < DM_LEN[d]; i++)
        buf[i] = (uint8_t)hf_code(DM_BITS, &pos, DM_H_CNT, DM_H_SYM, DM_H_MAXL);
    *len = DM_LEN[d];
    return buf;
}
static uint32_t df_of(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < DF_N; i++)
        if (DF_SLOT[i] == k)
            return i;
    return DF_N;
}
_Static_assert(DF_TEST_MULTIS == DUELL_TEST_MODE, "duell_multis.h was generated with another DUELL_TEST_MODE: run tools/gen_duell_multis.py (tools/build.py) with the same switch");
_Static_assert(DF_N <= MU_SLOTS, "default multis: slots below MU_SLOTS");
static uint16_t mu_fact;

static uint32_t mu_rd16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static void mu_wr16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void mu_move(uint8_t *d, const uint8_t *s, uint32_t n)
{
    if (d < s)
        while (n--) *d++ = *s++;
    else
        while (n--) d[n] = s[n];
}
static void mu_label(char *b, uint32_t k)
{
    b[0] = 'M';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

static uint32_t mu_obj_read(uint32_t o)
{
    int n;
    uint32_t l0, l1, magic;
    proj_wire_gen++;
#if FELUCCA_FLASH
    n = flash_ok ? st_load(OBJ_MULTI0 + o, mu_buf, MU_OBJ_MAX) : -1;
#else
    n = mu_ram_len[o];
    memcpy(mu_buf, mu_ram[o], (uint32_t)n);
#endif
    if (n >= (int)MU_HDR) {
        memcpy(&magic, mu_buf, 4);
        l0 = mu_rd16(mu_buf + 4);
        l1 = mu_rd16(mu_buf + 6);
        if (magic == MU_MAGIC && l0 <= MU_REC_MAX && l1 <= MU_REC_MAX && MU_HDR + l0 + l1 == (uint32_t)n)
            return (uint32_t)n;
    }
    magic = MU_MAGIC;
    memcpy(mu_buf, &magic, 4);
    mu_wr16(mu_buf + 4, 0);
    mu_wr16(mu_buf + 6, 0);
    return MU_HDR;
}
static const uint8_t *mu_rec(uint32_t h, uint32_t *len)
{
    uint32_t l0 = mu_rd16(mu_buf + 4);
    *len = h ? mu_rd16(mu_buf + 6) : l0;
    return mu_buf + MU_HDR + (h ? l0 : 0u);
}
static int mu_obj_write(uint32_t o, uint32_t len)
{
#if FELUCCA_FLASH
    return flash_ok ? st_save(OBJ_MULTI0 + o, mu_buf, len) : -1;
#else
    memcpy(mu_ram[o], mu_buf, len);
    mu_ram_len[o] = (uint16_t)len;
    return 0;
#endif
}

static void mu_rest(uint8_t *q)
{
    step_t s;
    memset(&s, 0, sizeof s);
    step_clear(&s);
    ps_pack_step(&s, q);
}

__attribute__((unused)) static int mu_limits_ok(void)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (wl_most(e, WL_MULTI) > MU_VMAX)
            return 0;
    return 1;
}
static uint32_t mu_base_len(const project_t *p)
{
    uint32_t t, i, n = MU_G_AT + 2u * MU_NG + 1u + 2u;
    uint8_t rest[PS_STEP], q[PS_STEP];
    mu_rest(rest);
    for (t = 0; t < NSHOWN; t++) {
        n += MU_PART_FIX + MU_VMAX + (p->bvn[t] <= MBV_MAX ? p->bvn[t] : 0u) + (p->t[t].engine == ENGI_FM6 ? UPF_PT : 0u);
        for (i = 0; i < NSTEP; i++) {
            ps_pack_step(&p->t[t].step[i], q);
            if (memcmp(q, rest, PS_STEP))
                n += MU_STEP;
        }
    }
    return n;
}
static uint32_t mu_pack(uint8_t *b, const project_t *p, uint32_t *cut)
{
    uint32_t pos, t, i, n = 0, at;
    uint8_t rest[PS_STEP];
    char nm[PROJ_NAME_LEN + 1u];
    mu_rest(rest);
    (void)mu_base_len;
    *cut = 0;
    memset(b, 0, MU_G_AT);
    b[0] = MU_VER;
    b[1] = P_COUNT;
    b[2] = MU_NG;
    b[3] = (uint8_t)(p->sel < NSHOWN ? p->sel : 0u);
    b[4] = (uint8_t)(duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT);
    b[5] = (uint8_t)((morph.target == MT_BOTH) | (p->bm & 1u) << 1 | MUF_DR | MUF_RC);
    b[6] = (uint8_t)(morph.cfg & MC_SET);
    b[7] = (uint8_t)(p->motion.on & ((1u << NSHOWN) - 1u));
    memcpy(b + MU_NAME_AT, nm, proj_name_get(nm, (const uint8_t *)p->name));
    pos = MU_G_AT;
    for (i = 0; i < G_COUNT; i++)
        if (MU_GLOBAL(i)) {
            mu_wr16(b + pos, (uint16_t)p->g[i]);
            pos += 2u;
        }
    for (t = 0; t < NSHOWN; t++) {
        const proj_trk_t *s = &p->t[t];
        uint32_t fm = s->engine == ENGI_FM6, nb = p->bvn[t] <= MBV_MAX ? p->bvn[t] : 0u;
        uint8_t *map;
        b[pos++] = s->engine;
        b[pos++] = s->preset;
        b[pos++] = (uint8_t)morph_amount_of(t);
        b[pos++] = (uint8_t)fm;
        b[pos++] = (uint8_t)nb;
        memcpy(b + pos, p->bv[t], nb);
        pos += nb;
        {
            int16_t v[EXT_P_LEN], d[EXT_P_LEN];
            uint32_t c;
            pt_defs(s->engine, d);
            memset(v, 0, sizeof v);
            memcpy(v, s->p, sizeof s->p);
            memcpy(v + XW_BASE, s->x, sizeof s->x);
            memset(b + pos, 0, MU_VMAX);
            pos += wl_put(b + pos, s->engine, WL_MULTI, v, d, &c);
        }
        map = b + pos;
        memset(map, 0, 8);
        pos += 8u;
        for (i = 0; i < NSTEP; i++) {
            uint8_t q[PS_STEP];
            ps_pack_step(&s->step[i], q);
            if (memcmp(q, rest, PS_STEP)) {
                map[i >> 3] |= (uint8_t)(1u << (i & 7u));
                memcpy(b + pos, q, 6u);
                b[pos + 6u] = q[8];
                pos += MU_STEP;
            }
        }
        if (fm) {
            upf_pt_put(p->fm6[t], b + pos);
            pos += UPF_PT;
        }
    }
    at = pos++;
    for (i = 0; i < p->motion.count && i < MOTION_MAX; i++) {
        const motion_event_t *e = &p->motion.event[i];
        if (MOTION_TRK(e) >= NSHOWN)
            continue;
        if (pos + 3u + 2u > MU_REC_MAX) {
            *cut |= 1u;
            continue;
        }
        b[pos++] = e->place;
        b[pos++] = e->param;
        b[pos++] = (uint8_t)e->value;
        n++;
    }
    b[at] = (uint8_t)n;
    b[pos++] = mix_xf;
    b[pos++] = mix_split;
    return pos;
}

static int mu_unpack(project_t *q, uint8_t amt[NSHOWN], uint8_t set[6], const uint8_t *b, uint32_t len)
{
    cv_part_t old[NSHOWN];
    uint32_t pos, t, i, n, was = b[0] < 11u, nxs = MU_NX(b[0]), fix = MU_PART_FIX + (was ? P_COUNT + nxs : 1u);
    if (len < MU_G_AT || !MU_VER_OK(b[0]) || b[1] != P_COUNT || b[2] != MU_NG)
        return 0;
    if (b[3] >= NSHOWN || b[4] >= DM_N || (b[5] >> 5) || (b[6] & ~MC_SET) ||
        (b[7] >> NSHOWN) || MU_G_AT + 2u * MU_NG > len)
        return 0;
    pos = MU_G_AT;
    for (i = 0; i < G_COUNT; i++)
        if (MU_GLOBAL(i)) {
            q->g[i] = (int16_t)mu_rd16(b + pos);
            pos += 2u;
        }
    for (t = 0; t < NSHOWN; t++) {
        proj_trk_t *d = &q->t[t];
        uint32_t e, fl, nb;
        const uint8_t *map;
        if (pos + fix > len || (e = b[pos]) >= NENGINES || (b[pos + 3] & ~1u))
            return 0;
        d->engine = (uint8_t)e;
        d->preset = cv_preset(e, b[pos + 1]);
        amt[t] = b[pos + 2];
        fl = b[pos + 3];
        nb = b[pos + 4];
        pos += 5u;
        if (nb > MBV_MAX || pos + nb + fix - 5u > len || (!was && (e == ENGI_TRIO || (nb && morph_bv_size(b + pos, nb, e) != nb))))
            return 0;
        memset(q->bv[t], 0, sizeof q->bv[t]);
        memcpy(q->bv[t], b + pos, nb);
        q->bvn[t] = (uint8_t)nb;
        q->xe_n[t] = 0;
        memset(q->mb[t], 0, sizeof q->mb[t]);
        pos += nb;
        if (!was) {
            int16_t v[EXT_P_LEN];
            if (!(i = wl_size(b + pos, len - pos, e, WL_MULTI, &n)) || pos + i + 8u > len)
                return 0;
            pt_defs(e, v);
            wl_get(b + pos, e, WL_MULTI, v, 0);
            memcpy(d->p, v, sizeof d->p);
            memcpy(d->x, v + XW_BASE, sizeof d->x);
            pos += i;
        }
        for (i = 0; was && i < P_COUNT; i++) {
            if (b[pos] > 191u)
                return 0;
            d->p[i] = (int16_t)(b[pos++] - 64);
        }
        for (i = 0; was && i < NX; i++) {
            if (i < nxs && b[pos] > 191u)
                return 0;
            d->x[i] = (int16_t)((i < nxs ? b[pos++] : xb_def(i)) - 64);
        }
        if (voice_old(d->p[P_VOICE]))
            d->p[P_VOICE] = V_MONO, d->x[X_UNI] = UNI_5X;
        if (b[0] == 8u && e == ENGI_ANALOG)
            d->p[P_E5] = ENG_ANALOG.edit[5].def;
        if (was && !cv_dense(&d->engine, d->p, d->x, q->bv[t], &q->bvn[t], &old[t]))
            return 0;
        map = b + pos;
        pos += 8u;
        for (i = 0; i < NSTEP; i++) {
            uint8_t st[PS_STEP];
            memset(&d->step[i], 0, sizeof d->step[i]);
            if (!((map[i >> 3] >> (i & 7u)) & 1u)) {
                step_clear(&d->step[i]);
                continue;
            }
            if (pos + MU_STEP > len)
                return 0;
            memcpy(st, b + pos, 6u);
            st[6] = st[7] = 0;
            st[8] = b[pos + 6u];
            if (!ps_unpack_step(st, &d->step[i]))
                return 0;
            pos += MU_STEP;
        }
        if (fl & 1u) {
            i = was ? UPF_PK : UPF_PT;
            if (pos + i > len)
                return 0;
            (was ? upf_pk_get : upf_pt_get)(b + pos, q->fm6[t]);
            pos += i;
        } else {
            memcpy(q->fm6[t], FM6_INIT, FM6_PACKED);
        }
    }
    if (pos >= len || (n = b[pos++]) > MOTION_MAX || pos + 3u * n + 2u != len)
        return 0;
    memset(&q->motion, 0, sizeof q->motion);
    for (i = 0; i < n; i++, pos += 3u) {
        if ((b[pos] >> 6) >= NSHOWN)
            return 0;
        q->motion.event[i].place = b[pos];
        q->motion.event[i].param = b[pos + 1];
        q->motion.event[i].value = (int8_t)b[pos + 2];
    }
    q->motion.count = (uint8_t)n;
    q->motion.on = b[7];
    if (was)
        cv_locks(&q->motion, old);
    motion_sanitize(&q->motion);
    if (!motion_valid(&q->motion))
        return 0;
    q->sel = b[3];
    memset(q->name, 0, sizeof q->name);
    {
        char nm[PROJ_NAME_LEN + 1u];
        memcpy(q->name, nm, proj_name_get(nm, b + MU_NAME_AT));
    }
    set[3] = 0u;
    set[4] = b[pos] <= 100u ? b[pos] : 0u;
    set[5] = b[pos + 1u] <= 128u ? b[pos + 1u] : 0u;
    set[0] = b[4];
    set[1] = b[5] & 1u;
    set[2] = b[6];
    q->bm = (uint8_t)(((b[5] >> 1) & 1u) | (b[5] & MUF_DR ? PROJ_DR : 0u) | (b[5] & MUF_RC ? PROJ_RC : 0u));
    q->sum = proj_sum(q);
    return 1;
}

static void mu_note(uint32_t o)
{
    uint32_t h, len, k;
    for (h = 0; h < 2u; h++) {
        const uint8_t *r = mu_rec(h, &len);
        uint8_t amt[NSHOWN], set[6], db[DM_MAXLEN] __attribute__((aligned(4)));
        k = 2u * o + h;
        mu_names[k][0] = 0;
        mu_used &= (uint16_t)~(1u << k);
        mu_fact &= (uint16_t)~(1u << k);
        int ok = len && mu_unpack(&proj_scratch, amt, set, r, len);
        if (!ok && df_of(k) < DF_N) {
            r = dm_get(df_of(k), &len, db);
            mu_fact |= (uint16_t)(1u << k);
            ok = mu_unpack(&proj_scratch, amt, set, r, len);
        }
        if (ok) {
            mu_used |= (uint16_t)(1u << k);
            proj_name_get(mu_names[k], r + MU_NAME_AT);
        }
    }
}
static void multi_boot(void)
{
    uint32_t o;
    mu_used = 0;
    mu_fact = 0;
    for (o = 0; o < MU_NOBJ; o++) {
        mu_obj_read(o);
        mu_note(o);
    }
}
static void multi_ram_reset(void)
{
    uint32_t o;
#if !FELUCCA_FLASH
    memset(mu_ram_len, 0, sizeof mu_ram_len);
#endif
    memset(mu_names, 0, sizeof mu_names);
    mu_used = 0;
    mu_fact = 0;
    for (o = 0; o < MU_NOBJ; o++) {
        mu_obj_read(o);
        mu_note(o);
    }
}

static int project_used(uint32_t slot) { return (mu_used >> (slot % MU_SLOTS)) & 1u; }
static int project_default(uint32_t slot) { return (mu_fact >> (slot % MU_SLOTS)) & 1u; }
static int project_info(uint32_t slot, char *b)
{
    str_cpy(b, project_used(slot) ? mu_names[slot % MU_SLOTS] : "", PROJ_NAME_LEN + 1u);
    return project_used(slot);
}
static int project_name(uint32_t slot, char *b) { return project_info(slot, b); }
static uint32_t project_cur_slot(void) { return proj_cur; }
static void project_cur_name(char *b) { str_cpy(b, proj_name, PROJ_NAME_LEN + 1u); }

static void foot_mu_check(void)
{
    uint32_t pi;
    foot_mu = 0;
    for (pi = 0; pi < NSHOWN; pi++)
        if (snd_differs(&trk[pi], 0u))
            foot_mu |= (uint8_t)(1u << pi);
}

static void mu_say(const char *what, uint32_t k)
{
    char b[4];
    mu_label(b, k);
    ui_say(what, b);
}

static uint32_t mu_put_rec(uint32_t h, int fill, uint32_t *cut, const uint8_t *raw, uint32_t rawlen);
static uint32_t mu_put(uint32_t h, int fill, uint32_t *cut)
{
    return mu_put_rec(h, fill, cut, 0, 0);
}
static uint32_t mu_put_rec(uint32_t h, int fill, uint32_t *cut, const uint8_t *raw, uint32_t rawlen)
{
    uint32_t l0 = mu_rd16(mu_buf + 4), l1 = mu_rd16(mu_buf + 6), n;
    *cut = 0;
    if (h == 0u) {
        mu_move(mu_buf + MU_OBJ_MAX - l1, mu_buf + MU_HDR + l0, l1);
        n = raw ? rawlen : fill ? mu_pack(mu_buf + MU_HDR, &proj_scratch, cut) : 0u;
        if (raw)
            memcpy(mu_buf + MU_HDR, raw, rawlen);
        mu_move(mu_buf + MU_HDR + n, mu_buf + MU_OBJ_MAX - l1, l1);
        l0 = n;
    } else {
        l1 = raw ? rawlen : fill ? mu_pack(mu_buf + MU_HDR + l0, &proj_scratch, cut) : 0u;
        if (raw)
            memcpy(mu_buf + MU_HDR + l0, raw, rawlen);
    }
    mu_wr16(mu_buf + 4, l0);
    mu_wr16(mu_buf + 6, l1);
    return MU_HDR + l0 + l1;
}

static int project_save_as(uint32_t slot, const char *name)
{
    uint32_t k = slot % MU_SLOTS, o = k / 2u, len, cut, pi;
    project_t *p = &proj_scratch;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    for (pi = 0; pi < NSHOWN; pi++)
        (void)morph_ready(pi);
    project_capture(p);
    if (name) {
        memset(p->name, 0, sizeof p->name);
        memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    }
    mu_obj_read(o);
    len = mu_put(k & 1u, 1, &cut);
    if (mu_obj_write(o, len)) {
        mu_obj_read(o);
        mu_note(o);
        ui_message("SAVE ERROR");
        return 2;
    }
    proj_name_get(proj_name, (const uint8_t *)p->name);
    mu_note(o);
    proj_cur = (uint8_t)k;
    pat_from_set(k + 1u);
    if (cut & 2u)
        ui_message("B EDITS CUT");
    else if (cut)
        ui_message("PARAMETER LOCKS CUT");
    else
        mu_say("SAVED ", k);
    return 0;
}
static int project_save(uint32_t slot) { return project_save_as(slot, 0); }

static int project_erase(uint32_t slot)
{
    uint32_t k = slot % MU_SLOTS, o = k / 2u, len, cut;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    if (project_default(k)) {
        ui_message("ALREADY DEFAULT");
        return 1;
    }
    if (!project_used(k)) {
        ui_message("EMPTY");
        return 1;
    }
    mu_obj_read(o);
    len = mu_put(k & 1u, 0, &cut);
    if (mu_obj_write(o, len)) {
        mu_obj_read(o);
        mu_note(o);
        ui_message("SAVE ERROR");
        return 2;
    }
    mu_note(o);
    if (proj_cur == k)
        proj_cur = PROJ_NO_SLOT;
    mu_say("ERASED ", k);
    return 0;
}

static int project_rename(uint32_t slot, const char *name)
{
    uint32_t k = slot % MU_SLOTS, o = k / 2u, len, n;
    uint8_t *r;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    if (!project_used(k)) {
        ui_message("EMPTY SLOT");
        return 1;
    }
    len = mu_obj_read(o);
    if (project_default(k)) {
        uint32_t cut;
        uint8_t db[DM_MAXLEN] __attribute__((aligned(4)));
        const uint8_t *d = dm_get(df_of(k), &n, db);
        len = mu_put_rec(k & 1u, 1, &cut, d, n);
    }
    r = (uint8_t *)mu_rec(k & 1u, &n);
    memset(r + MU_NAME_AT, 0, PROJ_NAME_LEN);
    {
        char nm[PROJ_NAME_LEN + 1u];
        uint32_t i;
        for (i = 0; i < PROJ_NAME_LEN && name[i]; i++)
            nm[i] = name[i];
        nm[i] = 0;
        memcpy(r + MU_NAME_AT, nm, proj_name_get(nm, (const uint8_t *)nm));
    }
    if (mu_obj_write(o, len)) {
        mu_obj_read(o);
        mu_note(o);
        ui_message("SAVE ERROR");
        return 2;
    }
    mu_note(o);
    if (proj_cur == k)
        str_cpy(proj_name, mu_names[k], sizeof proj_name);
    ui_message("RENAMED");
    return 0;
}

static void project_load(uint32_t slot)
{
    uint32_t k = slot % MU_SLOTS, len, pi;
    uint8_t amt[NSHOWN], set[6], db[DM_MAXLEN] __attribute__((aligned(4)));
    const uint8_t *r;
    int rc, shipped = 0;
    mu_obj_read(k / 2u);
    r = mu_rec(k & 1u, &len);
    if (!len && df_of(k) < DF_N) {
        shipped = 1;
        r = dm_get(df_of(k), &len, db);
    }
    if (!len) {
        ui_message("EMPTY SLOT");
        return;
    }
    project_capture(&proj_scratch);
    if (!mu_unpack(&proj_scratch, amt, set, r, len)) {
        ui_message("DAMAGED");
        return;
    }
    proj_bound(&proj_scratch);
    {
        int32_t hold[NSHOWN];
        for (pi = 0; pi < NSHOWN; pi++)
            hold[pi] = trk[pi].p[P_AHOLD];
        proj_keep_play = 1;
        proj_morph_skip = 1;
        rc = project_restore_runtime(&proj_scratch);
        if (!rc)
            for (pi = 0; pi < NSHOWN; pi++)
                hold_keep(&trk[pi], hold[pi]);
    }
    proj_keep_play = 0;
    proj_morph_skip = 0;
    if (rc) {
        ui_message("DAMAGED");
        return;
    }
    if (ui_prefs2 & (PREF_MODE_RECALL >> 16)) {
        mix_xf = set[4];
        mix_split = set[5];
        duell_mode_req = set[0];
    }
    morph.target = (shipped || set[1]) ? MT_BOTH : MT_SELECTED;
    morph.cfg = set[2];
    morph_ld_rc = !(proj_scratch.bm & PROJ_RC);
    morph_ld_old = !(proj_scratch.bm & PROJ_DR);
    for (pi = 0; pi < NSHOWN; pi++)
        if (proj_scratch.bvn[pi]) {
            morph_load_part_v(pi, proj_scratch.bv[pi]);
            mph[pi].amount = (uint8_t)(amt[pi] > 100u ? 100u : amt[pi]);
        } else
            morph_load_part(pi, 0, amt[pi], 0, 0);
    morph_ld_old = morph_ld_rc = 0;
    proj_cur = (uint8_t)k;
    foot_mu_check();
    pat_from_set(k + 1u);
    perf_fade_begin(1);
    mac_neutral(3u);
    mu_say(pc_multi ? MSG_TITLE "LOADED " : "LOADED ", k);
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static int32_t accel(uint32_t role, int32_t s, int32_t range);
static void confirm_open(uint32_t kind, uint32_t trk);

#define EV_VEL 0xFBu
#define EV_NUDGE 0xFCu
#define EV_CHANCE 0xFDu
#define EV_RATCH 0xFEu
enum { EVK_TOP, EVK_REC, EVK_CHANCE, EVK_RATCH, EVK_ADD, EVK_NUDGE, EVK_QNT, EVK_VEL };
#define EVC(k, a) ((uint16_t)((uint32_t)(k) << 8 | (a)))
#define EV_ROWS (3u + MOTION_MAX + 4u * NSTEP)
static int ev_sid(uint32_t id) { return id >= EV_VEL && id <= EV_RATCH; }
static int ev_skd(uint32_t k) { return k == EVK_CHANCE || k == EVK_RATCH || k == EVK_NUDGE || k == EVK_VEL; }

static int ev_id_ok(const track_t *t, uint32_t id)
{
    const param_desc_t *d;
    if (ev_sid(id))
        return 1;
    if (id >= 256u || !motion_param(id) || !mod_lock_ok(t, id))
        return 0;
    d = lock_desc(t, id);
    return d && d->label && d->label[0] && d->label[0] != '-' && d->max > d->min;
}
static void ev_name(const track_t *t, uint32_t id, char *b)
{
    const char *pre = id >= P_ATK && id <= P_ED_SHP ? "AMP ENV " : (id >= P_LRATE && id <= P_LD_AMP) || (id >= P_LSYNC && id <= P_LPOL) ? "LFO 1 " :
                      (id >= P_E2ATK && id <= P_E2REL) || id == P_E2FLT || id == P_E2SHP ? "FILTER ENV " :
                      (id >= P_L2PIT && id <= P_L2SHP) || (id >= P_L2RATE && id <= P_L2FADE) || (id >= P_L2SYNC && id <= P_L2POL) ? "LFO 2 " : "";
    if (ev_sid(id)) {
        str_cpy(b, id == EV_CHANCE ? "CHANCE" : id == EV_RATCH ? "RATCHET" : id == EV_VEL ? "VEL" : "NUDGE", 32);
        return;
    }
    str_cpy(b, pre, 32);
    desc_said(lock_desc(t, id), b + str_len(b), 32 - str_len(b));
}

static void ev_dest_name(const track_t *t, uint32_t id, char *b, int card)
{
    uint32_t d = ev_sid(id) ? 0u : mod_lock_dst(id);
    const char *more;
    char tmp[32];
    if (!d) {
        ev_name(t, id, b);
        return;
    }
    if (card) {
        str_cpy(b, mod_dst_name(t, (int32_t)d), 32);
        return;
    }
    mod_dst_line(t, (int32_t)d, tmp, &more);
    str_cpy(b, tmp + 6, 32);
}

static int32_t ev_sval(const step_t *s, uint32_t k)
{
    return k == EVK_CHANCE ? (int32_t)step_chance(s) : k == EVK_RATCH ? (int32_t)step_ratchet(s) :
           k == EVK_VEL ? (s->vel ? s->vel : 96) : step_nudge(s);
}
static int32_t ev_sdefv(uint32_t k) { return k == EVK_CHANCE ? 100 : k == EVK_RATCH ? 1 : k == EVK_VEL ? 96 : 0; }
static int ev_sdef(const step_t *s, uint32_t k) { return ev_sval(s, k) == ev_sdefv(k); }
static void ev_sput(step_t *s, uint32_t k, int32_t v)
{
    if (k == EVK_CHANCE)
        step_set_chance(s, (uint32_t)v);
    else if (k == EVK_RATCH)
        step_set_ratchet(s, (uint32_t)v);
    else if (k == EVK_VEL)
        s->vel = (uint8_t)(v == 96 ? 0 : v);
    else
        step_set_nudge(s, v);
}
static uint32_t ev_skind(uint32_t id)
{
    return id == EV_CHANCE ? EVK_CHANCE : id == EV_RATCH ? EVK_RATCH : id == EV_VEL ? EVK_VEL : EVK_NUDGE;
}
static int32_t ev_sadd(uint32_t k) { return k == EVK_CHANCE ? 50 : k == EVK_RATCH ? 2 : 4; }
static int ev_vel_row(const step_t *s) { return s->time == ST_NOTE && s->n; }
static int ev_vel_plays(const step_t *s)
{
    return ev_vel_row(s) && !(s->flags & SF_ACCENT);
}
static int ev_nudge_plays(const track_t *t, const step_t *s)
{
    return !t->p[P_SQNT] && s->time == ST_NOTE && s->n && step_ratchet(s) == 1u;
}
static void ev_nudge_fmt(char *b, int32_t v)
{
    fmt_int(b + (v > 0), v);
    if (v > 0)
        b[0] = '+';
}
static uint32_t ev_nudged(const track_t *t)
{
    uint32_t s, n = 0, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    for (s = 0; s < len; s++)
        n += step_nudge(&t->step[s]) != 0;
    return n;
}

static int ev_id_free(const track_t *t, uint32_t step, uint32_t id)
{
    if (step >= NSTEP)
        return 1;
    if (ev_sid(id))
        return ev_sdef(&t->step[step], ev_skind(id));
    return motion_find(t, step, id) < 0;
}
static int32_t ev_id_pos(uint32_t id)
{
    uint32_t d, r;
    if (id == EV_CHANCE || id == EV_RATCH || id == EV_NUDGE || id == EV_VEL)
        return id == EV_CHANCE ? 0 : id == EV_RATCH ? 1 : id == EV_NUDGE ? 2 : 3;
    d = mod_lock_dst(id);
    if (!d)
        return -1;
    for (r = 0; r < MD_N; r++)
        if (MDST_ORDER[r] == d)
            return (int32_t)r + 4;
    return -1;
}
static uint32_t ev_id_at(int32_t v)
{
    uint32_t id;
    if (v < 4)
        return v == 0 ? EV_CHANCE : v == 1 ? EV_RATCH : v == 2 ? EV_NUDGE : EV_VEL;
    id = mod_lock_id(MDST_ORDER[v - 4]);
    return id ? id : 0xFFu;
}
static uint32_t ev_id_step(const track_t *t, uint32_t step, uint32_t id, int32_t dir)
{
    int32_t i = ev_id_pos(id);
    for (;;) {
        i += dir;
        if (i < 0 || i >= (int32_t)MD_N + 4)
            return id;
        if (ev_id_ok(t, ev_id_at(i)) && ev_id_free(t, step, ev_id_at(i)))
            return ev_id_at(i);
    }
}
static uint32_t ev_len(const track_t *t) { return (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP); }

static uint32_t ev_list(uint16_t *rw)
{
    const track_t *t = TSEL;
    uint8_t idx[MOTION_MAX];
    uint32_t m = motion_rows(song.sel, idx), len = ev_len(t), n = 0, j = 0, s, k;
    static const uint8_t SK[4] = {EVK_CHANCE, EVK_RATCH, EVK_NUDGE, EVK_VEL};
    rw[n++] = EVC(EVK_TOP, 0);
    rw[n++] = EVC(EVK_QNT, 0);
    for (s = 0; s < NSTEP; s++) {
        for (k = 0; s < len && k < 4u; k++)
            if ((k == 3u ? ui.ev_vel && ev_vel_row(&t->step[s]) : !ev_sdef(&t->step[s], SK[k])) ||
                ui.ev_keep == EVC(SK[k], s))
                rw[n++] = EVC(SK[k], s);
        for (; j < m && (motion.event[idx[j]].place & 63u) == s; j++)
            rw[n++] = EVC(EVK_REC, idx[j]);
    }
    rw[n++] = EVC(EVK_ADD, 0);
    return n;
}
static uint32_t ev_row(uint32_t n) { return ui.ev_row < n ? ui.ev_row : n - 1u; }
static uint32_t ev_cur(uint16_t *rw, uint32_t *np)
{
    uint32_t n = ev_list(rw);
    if (np)
        *np = n;
    return rw[ev_row(n)];
}
static uint32_t ev_step_of(uint32_t c)
{
    uint32_t k = c >> 8, a = c & 0xFFu;
    return k == EVK_REC ? motion.event[a].place & 63u : k == EVK_ADD ? ui.ev_step : k == EVK_QNT ? 0u : a;
}

static void ev_fix(void)
{
    const track_t *t = TSEL;
    if (ui.ev_step >= ev_len(t))
        ui.ev_step = (uint8_t)(ev_len(t) - 1u);
    if (!ev_id_ok(t, ui.ev_id)) {
        uint32_t id = lock_id(0);
        ui.ev_id = (uint8_t)(id != 0xFFu && ev_id_ok(t, id) ? id : ev_id_step(t, NSTEP, (uint32_t)-1, 1));
    }
}
static void ev_enter(void)
{
    ui.ev_step = (uint8_t)ui.cursor;
    ui.ev_id = 0xFFu;
    ui.ev_keep = 0;
    ui.ev_vel = 0;
    ev_fix();
}

static void ev_follow(uint32_t c)
{
    uint16_t rw[EV_ROWS];
    uint32_t n = ev_list(rw), r;
    for (r = 0; r < n && rw[r] != c; r++)
        ;
    if (r < n)
        ui.ev_row = (uint16_t)r;
}

static uint32_t ev_sig(void)
{
    const track_t *t = TSEL;
    uint16_t rw[EV_ROWS];
    uint32_t n = ev_list(rw), h = 2166136261u, i, c;
    for (i = 0; i < n; i++) {
        c = rw[i];
        if (c >> 8 == EVK_REC)
            c ^= (uint32_t)motion.event[c & 0xFFu].place << 24 | (uint32_t)motion.event[c & 0xFFu].param << 16 |
                 (uint32_t)(uint16_t)motion.event[c & 0xFFu].value << 8;
        else if (ev_skd(c >> 8))
            c ^= (uint32_t)ev_sval(&t->step[c & 0xFFu], c >> 8) << 16;
        h = (h ^ c) * 16777619u;
    }
    return (h ^ ev_row(n) * 2654435761u ^ ((uint32_t)ui.ev_step << 8 | ui.ev_id) * 104729u ^
            (uint32_t)motion_enabled(t) * 7919u ^ (uint32_t)t->p[P_SQNT] * 1299709u ^ ui.ev_vel * 15485863u) *
           16777619u;
}

static const char *ev_act_name(void)
{
    uint16_t rw[EV_ROWS];
    uint32_t c = ev_cur(rw, 0), k = c >> 8;
    if (k == EVK_TOP)
        return "CLEAR";
    if (k == EVK_ADD)
        return ui.ev_id != EV_VEL ? "ADD" : ui.ev_vel ? "HIDE" : "SHOW";
    if (k != EVK_REC)
        return "--";
    return (motion.event[c & 0xFFu].param & MOTION_LOCK) ? "AUTO" : "LOCK";
}
static int ev_act_ready(void)
{
    uint16_t rw[EV_ROWS];
    uint32_t c = ev_cur(rw, 0), k = c >> 8;
    if (k == EVK_TOP)
        return motion_count(TSEL) != 0u;
    if (k == EVK_ADD)
        return ev_sid(ui.ev_id) || (motion.count < MOTION_MAX && ev_id_ok(TSEL, ui.ev_id));
    return k == EVK_REC;
}

static void ev_step_knob(track_t *t, uint32_t slot, int32_t s, uint32_t c)
{
    uint32_t k = c >> 8, a = c & 0xFFu, len = ev_len(t), m = (uint32_t)(s > 0 ? s : -s);
    int32_t to = (int32_t)a, at = (int32_t)a, v = ev_sval(&t->step[a], k);
    if (slot == 1u) {
        if (k == EVK_VEL)
            return;
        while (m--) {
            do
                at += s > 0 ? 1 : -1;
            while (at >= 0 && at < (int32_t)len && !ev_sdef(&t->step[at], k));
            if (at < 0 || at >= (int32_t)len)
                break;
            to = at;
        }
        if (to == (int32_t)a)
            return;
        step_undo_take(t, 0x400u | slot | k << 4);
        ev_sput(&t->step[a], k, ev_sdefv(k));
        ev_sput(&t->step[to], k, v);
        if (ui.ev_keep == c)
            ui.ev_keep = EVC(k, to);
        c = EVC(k, to);
    } else if (slot == 3u) {
        v = k == EVK_CHANCE ? clamp(v + accel(EN_K1 + slot, s, 100), 0, 100) : k == EVK_RATCH ? clamp(v + s, 1, 4)
            : k == EVK_VEL ? clamp(v + accel(EN_K1 + slot, s, 126), 1, 127) : clamp(v + s, -8, 7);
        if (k == EVK_NUDGE && t->p[P_SQNT])
            ui_message("QUANTIZE IS ON");
        if (v == ev_sval(&t->step[a], k))
            return;
        step_undo_take(t, 0x400u | slot | k << 4);
        ev_sput(&t->step[a], k, v);
        ui.ev_keep = (uint16_t)c;
    } else {
        return;
    }
    motion_undo_done(t);
    ev_follow(c);
}

static void ev_knob(uint32_t slot, int32_t s)
{
    track_t *t = TSEL;
    uint16_t rw[EV_ROWS];
    uint32_t n, c = ev_cur(rw, &n), r = ev_row(n), k = c >> 8, i, step, id;
    const motion_event_t *e;
    const param_desc_t *d;
    if (slot == 0u) {
        uint32_t to = (uint32_t)clamp((int32_t)r + s, 0, (int32_t)n - 1);
        if (to != r) {
            ui.ev_keep = 0;
            ui.ev_row = (uint16_t)to;
            ev_follow(rw[to]);
        }
        return;
    }
    if (k == EVK_TOP) {
        if (slot == 3u) {
            if (!(mods_off & MODS_SEQ))
                motion_set_enabled(t, s > 0);
        }
        return;
    }
    if (k == EVK_QNT) {
        if (slot == 3u)
            t->p[P_SQNT] = s > 0;
        return;
    }
    if (k == EVK_ADD) {
        ev_fix();
        if (slot == 1u)
            ui.ev_step = (uint8_t)clamp((int32_t)ui.ev_step + s, 0, (int32_t)ev_len(t) - 1);
        else if (slot == 2u)
            for (i = (uint32_t)(s > 0 ? s : -s); i; i--)
                ui.ev_id = (uint8_t)ev_id_step(t, NSTEP, ui.ev_id, s > 0 ? 1 : -1);
        return;
    }
    if (k != EVK_REC) {
        ev_step_knob(t, slot, s, c);
        return;
    }
    i = c & 0xFFu;
    e = &motion.event[i];
    step = e->place & 63u;
    id = MOTION_TID(e);
    if (slot == 1u) {
        uint32_t top = ev_len(t) > step ? ev_len(t) : step + 1u, m = (uint32_t)(s > 0 ? s : -s);
        int32_t to = (int32_t)step, at = (int32_t)step;
        while (m--) {
            do
                at += s > 0 ? 1 : -1;
            while (at >= 0 && at < (int32_t)top && motion_find(t, (uint32_t)at, id) >= 0);
            if (at < 0 || at >= (int32_t)top)
                break;
            to = at;
        }
        if (to == (int32_t)step)
            return;
        motion_undo_take(t, 0x200u | slot | i << 4);
        (void)motion_move(t, i, (uint32_t)to, id, e->value);
    } else if (slot == 2u) {
        uint32_t to = id, m = (uint32_t)(s > 0 ? s : -s), nx;
        while (m--) {
            nx = ev_id_step(t, step, to, s > 0 ? 1 : -1);
            if (nx >= P_COUNT)
                break;
            to = nx;
        }
        if (to == id)
            return;
        motion_undo_take(t, 0x200u | slot | i << 4);
        (void)motion_move(t, i, step, to, motion_base_value(t, to));
        ui.ev_id = (uint8_t)to;
    } else {
        d = track_desc(t, id);
        s = accel(EN_K1 + slot, s, d->fmt == F_ENUM ? 0 : d->max - d->min);
        motion_undo_take(t, 0x200u | slot | i << 4);
        (void)motion_move(t, i, step, id, (int16_t)param_turn(d, e->value, s));
    }
    motion_undo_done(t);
    ev_follow(c);
}

static void ev_oct(void)
{
    track_t *t = TSEL;
    uint16_t rw[EV_ROWS];
    uint32_t c = ev_cur(rw, 0), k = c >> 8;
    int32_t at;
    if (k == EVK_TOP) {
        if (!motion_count(t))
            ui_message("NOTHING TO CLEAR");
        else
            confirm_open(CF_CLEAR_MOTION, song.sel);
        return;
    }
    if (k == EVK_ADD) {
        ev_fix();
        if (!ev_id_ok(t, ui.ev_id))
            return;
        if (ui.ev_id == EV_VEL) {
            ui.ev_vel ^= 1u;
            ui.ev_keep = 0;
            ev_follow(EVC(EVK_VEL, ui.ev_step));
            ui_message(ui.ev_vel ? "VEL SHOWN" : "VEL HIDDEN");
            return;
        }
        if (ev_sid(ui.ev_id)) {
            uint32_t sk = ev_skind(ui.ev_id);
            if (!ev_sdef(&t->step[ui.ev_step], sk)) {
                ev_follow(EVC(sk, ui.ev_step));
                ui_message("ALREADY LISTED");
                return;
            }
            step_undo_take(t, 0);
            ev_sput(&t->step[ui.ev_step], sk, ev_sadd(sk));
            motion_undo_done(t);
            ev_follow(EVC(sk, ui.ev_step));
            ui_message(sk == EVK_CHANCE ? "CHANCE ADDED" : sk == EVK_RATCH ? "RATCHET ADDED" :
                       t->p[P_SQNT] ? "QUANTIZE IS ON" : "NUDGE ADDED");
            return;
        }
        if ((at = motion_find(t, ui.ev_step, ui.ev_id)) >= 0) {
            ev_follow(EVC(EVK_REC, at));
            ui_message("ALREADY LISTED");
            return;
        }
        if (motion.count >= MOTION_MAX) {
            ui_message("PARAMETER LOCKS FULL");
            return;
        }
        motion_undo_take(t, 0);
        (void)motion_set_lock(t, ui.ev_step, ui.ev_id, motion_base_value(t, ui.ev_id));
        motion_undo_done(t);
        if ((at = motion_find(t, ui.ev_step, ui.ev_id)) >= 0)
            ev_follow(EVC(EVK_REC, at));
        ui_message("LOCK ADDED");
        return;
    }
    if (k == EVK_REC) {
        const motion_event_t e = motion.event[c & 0xFFu];
        uint32_t lock = !(e.param & MOTION_LOCK);
        motion_undo_take(t, 0);
        (void)motion_put(t, e.place & 63u, MOTION_TID(&e), e.value, lock ? MOTION_LOCK : 0u);
        motion_undo_done(t);
        ui_message(lock ? "NOW A LOCK" : "NOW AUTO");
    }
}

static void ev_delete(void)
{
    track_t *t = TSEL;
    uint16_t rw[EV_ROWS];
    uint32_t n, c = ev_cur(rw, &n), r = ev_row(n), k = c >> 8;
    const motion_event_t *e;
    if (k == EVK_TOP || k == EVK_QNT || k == EVK_ADD) {
        ui_message("NOTHING TO DELETE");
        return;
    }
    if (k == EVK_REC) {
        e = &motion.event[c & 0xFFu];
        motion_undo_take(t, 0);
        motion_delete_event(t, e->place & 63u, MOTION_TID(e));
    } else {
        step_undo_take(t, 0);
        ev_sput(&t->step[c & 0xFFu], k, ev_sdefv(k));
        if (ui.ev_keep == c)
            ui.ev_keep = 0;
    }
    motion_undo_done(t);
    ui.ev_row = (uint16_t)r;
    ui_message(k == EVK_VEL ? "VEL 96" : "DELETED");
}

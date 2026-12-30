/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define ED_HDR0 0x7D
#define ED_HDR1 0x46
#define ED_HDR2 0x4C
enum { ED_INFO = 1, ED_GET, ED_SET, ED_DUMP, ED_DESC, ED_STEP_GET, ED_STEP_SET, ED_PRESET, ED_PROJECT, ED_NAMES,
       ED_SMP_BEGIN, ED_SMP_WRITE, ED_SMP_END, ED_SMP_ERASE, ED_SMP_INFO,
       ED_UP_LIST, ED_UP_GET, ED_UP_PUT, ED_UP_STORE, ED_UP_LOAD, ED_UP_ERASE,
       ED_WATCH, ED_CHANGED, ED_RELOAD, ED_PING, ED_STEP_CHANGED,
       ED_TRACK, ED_TRACK_MIX, ED_TRACK_DUMP, ED_TRACK_STEP,
       ED_TRACK_PARAM, ED_TRACK_CHANGED, ED_SONG_RETIRED,
       ED_UI_STATE, ED_UI_SET, ED_UI_PALETTES, ED_FAV_GET, ED_FAV_SET,
       ED_MOTION = 64, ED_BACKUP_LIST, ED_BACKUP_GET, ED_BACKUP_PUT };

#if SMK_SCREEN && !defined(__APPLE__)
static uint8_t ed_out[800] SMK_POOL;
#else
static uint8_t ed_out[800] SCRATCH_BSS;
#endif
static uint32_t ed_n;

static void ed_begin(uint32_t cmd)
{
    ed_out[0] = 0xF0;
    ed_out[1] = ED_HDR0;
    ed_out[2] = ED_HDR1;
    ed_out[3] = ED_HDR2;
    ed_out[4] = (uint8_t)cmd;
    ed_n = 5;
}
static void ed_b(uint32_t v)
{
    if (ed_n < sizeof ed_out - 1u)
        ed_out[ed_n++] = (uint8_t)(v & 0x7Fu);
}
static void ed_v(int32_t v)
{
    uint32_t u = (uint32_t)(clamp(v, -8192, 8191) + 8192);
    ed_b(u);
    ed_b(u >> 7);
}
static void ed_str(const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; s && s[i] && i < max; i++)
        ed_b((uint8_t)s[i] & 0x7Fu);
    ed_b(0);
}
static void ed_send(void)
{
    ed_out[ed_n++] = 0xF7;
    ota_wire_send(ed_out, ed_n);
}
static int32_t ed_rv(const uint8_t *p) { return (int32_t)(p[0] | p[1] << 7) - 8192; }

static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)
{
    uint32_t n = 0;
    while (na && n < max) {
        uint32_t m = *a++, j;
        na--;
        uint32_t k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
#define ed_smp_buf st_buf

static uint32_t ed_eng(const track_t *t) { return t->eng_req % NENGINES; }

#define ED_PUSH_MAX 4u
#define ED_T(ms) ((ms) >> 2)
#define ED_NV (P_COUNT + G_COUNT + NX)
static const uint8_t ED_TIDS[3] = {P_LEVEL, P_PAN, P_MUTE};
#define ED_NT (NTRK * 3u)
#define ED_NO (P_COUNT + NX)
_Static_assert(NSHOWN == 2u, "editor.c: one other shown part (WATCH bit 2)");
static struct {
    uint8_t on, eng, preset, sel;
    uint8_t v4;
    uint8_t v5;
    uint32_t pos, last_ms, run_ms, resets;
    int16_t v[ED_NV];
    uint8_t t[ED_NV];
    uint32_t st[NSTEP];
    int16_t tv[ED_NT];
    uint16_t tt[ED_NT];
    uint32_t tpos;
    int16_t ov[ED_NO];
    uint8_t ot[ED_NO];
    uint32_t opos;
} ed_w;

static void ed_view(uint32_t k, int16_t *v) { morph_view_all(k, v); }
static int32_t ed_vw(uint32_t k, uint32_t wid) { return k < NSHOWN ? morph_view(k, wid) : trk[k].p[wid]; }
static uint32_t ed_other(void) { return song.sel == 0u ? 1u : 0u; }
static int16_t ed_cur(uint32_t i, const int16_t *sv)
{
    return i < P_COUNT ? sv[i] : i < P_COUNT + G_COUNT ? song.g[i - P_COUNT] : sv[XW_BASE + i - P_COUNT - G_COUNT];
}
static uint32_t ed_idx(uint32_t scope, uint32_t id) { return scope == 0 ? id : scope == 1 ? P_COUNT + id : P_COUNT + G_COUNT + id; }
static uint32_t ed_step_sig(const step_t *s)
{
    return ((uint32_t)s->note[0] | (uint32_t)s->note[1] << 7 | (uint32_t)s->note[2] << 14 | (uint32_t)s->note[3] << 21) ^
           ((uint32_t)s->n << 28) ^ ((uint32_t)s->time * 0x9E3779B1u) ^ ((uint32_t)s->flags * 0x85EBCA6Bu) ^
           ((uint32_t)s->vel * 0xC2B2AE35u) ^ ((uint32_t)s->probability * 0x165667B1u);
}
static void ed_shadow(void)
{
    uint32_t i;
    int16_t sv[EXT_P_LEN], ov[EXT_P_LEN];
    ed_view(song.sel, sv);
    ed_view(ed_other(), ov);
    for (i = 0; i < ED_NV; i++)
        ed_w.v[i] = ed_cur(i, sv);
    for (i = 0; i < ED_NO; i++)
        ed_w.ov[i] = ov[i < P_COUNT ? i : XW_BASE + i - P_COUNT];
    for (i = 0; i < NSTEP; i++)
        ed_w.st[i] = ed_step_sig(&seq_steps(TSEL)[i]);
    for (i = 0; i < ED_NT; i++)
        ed_w.tv[i] = (int16_t)ed_vw(i / 3u, ED_TIDS[i % 3u]);
    ed_w.eng = (uint8_t)ed_eng(TSEL);
    ed_w.preset = TSEL->preset;
    ed_w.sel = song.sel;
    sync_reload = 0;
}
typedef struct { int16_t p[P_COUNT], x[NX]; uint8_t eng, preset, due; } ed_load_t;
static void ed_load_before(ed_load_t *b)
{
    int16_t sv[EXT_P_LEN];
    ed_view(song.sel, sv);
    memcpy(b->p, sv, sizeof b->p);
    memcpy(b->x, sv + XW_BASE, sizeof b->x);
    b->eng = (uint8_t)ed_eng(TSEL);
    b->preset = TSEL->preset;
    b->due = sync_reload || b->eng != ed_w.eng || b->preset != ed_w.preset || song.sel != ed_w.sel;
}
static void ed_load_after(const ed_load_t *b)
{
    uint32_t i;
    int16_t sv[EXT_P_LEN];
    if (!ed_w.on || b->due)
        return;
    sync_reload = 0;
    ed_w.eng = (uint8_t)ed_eng(TSEL);
    ed_w.preset = TSEL->preset;
    ed_view(song.sel, sv);
    for (i = 0; i < P_COUNT; i++)
        if (sv[i] != b->p[i])
            ed_w.v[i] = sv[i];
    for (i = 0; i < NX; i++)
        if (sv[XW_BASE + i] != b->x[i])
            ed_w.v[ed_idx(2, i)] = sv[XW_BASE + i];
}
static int ed_room(void) { return so_w - so_r + 8u <= SXQ / 2u; }
static void ed_known_x(uint32_t k, uint32_t slot)
{
    if (k == song.sel)
        ed_w.v[ed_idx(2, slot)] = (int16_t)ed_vw(k, XW_BASE + slot);
    else if (k == ed_other())
        ed_w.ov[P_COUNT + slot] = (int16_t)ed_vw(k, XW_BASE + slot);
}
static void ed_known(uint32_t k, uint32_t id)
{
    uint32_t j;
    int16_t v = (int16_t)ed_vw(k, id);
    if (k == song.sel) {
        ed_w.v[id] = v;
        return;
    }
    if (k == ed_other())
        ed_w.ov[id] = v;
    for (j = 0; j < 3u; j++)
        if (ED_TIDS[j] == id)
            ed_w.tv[k * 3u + j] = v;
}

static void ed_morph_sync(uint32_t now);
static void ed_sync(void)
{
    uint32_t i, n = 0, now = fm1_ms;
    if (!ed_w.on || now - ed_w.run_ms < 5u)
        return;
    ed_w.run_ms = now;
    if (!usb.config || usb.resets != ed_w.resets || now - ed_w.last_ms > 3000u) {
        ed_w.on = 0;
        return;
    }
    if (sync_reload || ed_eng(TSEL) != ed_w.eng || TSEL->preset != ed_w.preset || song.sel != ed_w.sel) {
        if (!ed_room())
            return;
        ed_shadow();
        ed_begin(ED_RELOAD);
        ed_b(ed_eng(TSEL));
        ed_b(TSEL->preset);
        ed_b(song.sel);
        ed_send();
        return;
    }
    ed_morph_sync(now);
    for (i = 0; i < NSTEP && n < ED_PUSH_MAX; i++) {
        uint32_t h = ed_step_sig(&seq_steps(TSEL)[i]);
        if (h == ed_w.st[i])
            continue;
        if (!ed_room())
            return;
        ed_w.st[i] = h;
        ed_begin(ED_STEP_CHANGED);
        ed_b(i);
        ed_b(song.sel);
        ed_send();
        n++;
    }
    int16_t sv[EXT_P_LEN], ov[EXT_P_LEN];
    ed_view(song.sel, sv);
    ed_view(ed_other(), ov);
    for (i = 0; i < ED_NV && n < ED_PUSH_MAX; i++) {
        uint32_t k = (ed_w.pos + i) % ED_NV;
        int16_t v = ed_cur(k, sv);
        if (v == ed_w.v[k] || (uint8_t)(ED_T(now) - ed_w.t[k]) < 6u)
            continue;
        if (!ed_room())
            return;
        ed_w.v[k] = v;
        ed_w.t[k] = (uint8_t)ED_T(now);
        ed_begin(ED_CHANGED);
        ed_b(k < P_COUNT ? 0u : k < P_COUNT + G_COUNT ? 1u : 2u);
        ed_b(k < P_COUNT ? k : k < P_COUNT + G_COUNT ? k - P_COUNT : k - P_COUNT - G_COUNT);
        ed_v(v);
        ed_send();
        n++;
        ed_w.pos = k + 1u;
    }
    for (i = 0; ed_w.v5 && i < ED_NO && n < ED_PUSH_MAX; i++) {
        uint32_t k = (ed_w.opos + i) % ED_NO, o = ed_other();
        int16_t v = ov[k < P_COUNT ? k : XW_BASE + k - P_COUNT];
        if (v == ed_w.ov[k] || (uint8_t)(ED_T(now) - ed_w.ot[k]) < 6u)
            continue;
        if (!ed_room())
            return;
        ed_w.ov[k] = v;
        ed_w.ot[k] = (uint8_t)ED_T(now);
        if (k < P_COUNT)
            for (uint32_t j = 0; j < 3u; j++)
                if (ED_TIDS[j] == k)
                    ed_w.tv[o * 3u + j] = v;
        ed_begin(ED_TRACK_CHANGED);
        ed_b(o);
        ed_b(k < P_COUNT ? k : k - P_COUNT);
        ed_v(v);
        if (k >= P_COUNT)
            ed_b(2u);
        ed_send();
        n++;
        ed_w.opos = k + 1u;
    }
    for (i = 0; ed_w.v4 && i < ED_NT && n < ED_PUSH_MAX; i++) {
        uint32_t k = (ed_w.tpos + i) % ED_NT, tr = k / 3u, id = ED_TIDS[k % 3u];
        int16_t v = tr == ed_other() ? ov[id] : trk[tr].p[id];
        if (tr == song.sel || (ed_w.v5 && tr < NSHOWN) || v == ed_w.tv[k] || (uint16_t)(now - ed_w.tt[k]) < 20u)
            continue;
        if (!ed_room())
            return;
        ed_w.tv[k] = v;
        ed_w.tt[k] = (uint16_t)now;
        ed_begin(ED_TRACK_CHANGED);
        ed_b(tr);
        ed_b(id);
        ed_v(v);
        ed_send();
        n++;
        ed_w.tpos = k + 1u;
    }
}

static const param_desc_t *ed_tdesc(const track_t *t, uint32_t id) { return param_desc_of(t->eng_req % NENGINES, id); }
static const param_desc_t *ed_desc(uint32_t scope, uint32_t id, int16_t **vp)
{
    if (scope == 0 && id < P_COUNT) {
        *vp = &TSEL->p[id];
        return ed_tdesc(TSEL, id);
    }
    if (scope == 1 && id < G_COUNT) {
        *vp = &song.g[id];
        return &GP[id];
    }
    if (scope == 2 && id < NX) {
        *vp = &XV(TSEL, id);
        return xdesc(TSEL, id);
    }
    return 0;
}
static void ed_xput(track_t *t, uint32_t k, int32_t v)
{
    if (k == X_LINK)
        twin_link_set(t, (int)v);
    else
        XV(t, k) = (int16_t)v;
}
static void ed_store(track_t *t, uint32_t wid, int32_t v)
{
    if (wid >= XW_BASE)
        ed_xput(t, wid - XW_BASE, v);
    else if (wid == P_TWTYPE)
        twin_type_set(t, v);
    else
        t->p[wid] = (int16_t)v;
}
static int32_t ed_fit(track_t *t, uint32_t wid, int32_t v, const param_desc_t *d)
{
    if (wid == P_VOICE && voice_old(v)) {
        XV(t, X_UNI) = UNI_5X;
        return V_MONO;
    }
    return clamp(v, d->min, wid == XW_BASE + X_UNI ? UNI_4X : d->max);
}
static int ed_put(track_t *t, uint32_t wid, int32_t v, const param_desc_t *d)
{
    uint32_t k = TRK_IX(t), bm = k < NSHOWN ? morph_b_mode(k, wid) : 0u, tries;
    int32_t was = t->p[wid];
    if (bm == 1u) {
        if (v != morph_view(k, wid)) {
            if (morph_b_set(k, wid, v))
                ui_message("B FULL: 32 VALUES");
            else if (rec_on(t) && morph_b_say(3u, wid))
                ui_message("B: NOT RECORDED");
        }
        return 1;
    }
    ed_store(t, wid, v);
    for (tries = 0; k < NSHOWN && morph_view_on(k) && tries < 3u; tries++) {
        int32_t shown = morph_view(k, wid);
        if (shown == v)
            break;
        ed_store(t, wid, clamp(t->p[wid] + (v - shown), d->min, d->max));
    }
    if (bm == 2u && t->p[wid] != was && morph_b_say(2u, wid))
        ui_message("SAME ON A AND B");
    return 0;
}

static void ed_step_put(step_t *st, const uint8_t *a, uint32_t na)
{
    uint32_t i;
    st->n = (uint8_t)(a[0] > 4u ? 4u : a[0]);
    for (i = 0; i < 4u; i++)
        st->note[i] = a[1 + i] & 0x7Fu;
    st->time = (uint8_t)(a[5] > ST_REST ? ST_REST : a[5]);
    st->flags = (uint8_t)((a[6] & (SF_ACCENT | SF_SLIDE)) | (st->flags & (SF_RATCH | SF_NUDGE)));
    st->vel = a[7] & 0x7Fu;
    if (na >= 12u) step_set_chance(st, a[11] <= 100u ? a[11] : 100u);
    if (na >= 13u) step_set_ratchet(st, a[12]);
    if (na >= 14u) step_set_nudge(st, (int32_t)(a[13] & 15u) - 8);
    ui.force = 1;
}
static void ed_step_reply(const step_t *st)
{
    uint32_t i;
    ed_b(st->n);
    for (i = 0; i < 4u; i++)
        ed_b(st->note[i]);
    ed_b(st->time);
    ed_b(st->flags & (SF_ACCENT | SF_SLIDE));
    ed_b(st->vel);
    ed_b(0);
    ed_b(0);
    ed_b(0);
    ed_b(step_chance(st));
    ed_b(step_ratchet(st));
    ed_b((uint32_t)(step_nudge(st) + 8));
}

static int ed_flash_stop(void)
{
    uint32_t t0 = fm1_ms;
    if (!transport_busy())
        return 0;
    transport_req = 2;
    while (song.playing && fm1_ms - t0 < 100u)
        fm1_wdt_feed();
    return song.playing;
}

#include "editor_preferences.c"
#include "editor_backup.c"
#include "editor_wtab.c"
#include "editor_patchraw.c"
#include "editor_fm6.c"
#include "editor_menu.c"
#include "editor_learn.c"
#include "editor_map.c"
#include "editor_bypass.c"
#include "editor_morph.c"
#include "editor_erase.c"

static void ed_motion_reply(uint32_t k, uint32_t rc, uint32_t kinds, uint32_t full)
{
    track_t *t = &trk[k];
    uint32_t i, n = motion_count(t), cap = full ? MOTION_MAX : 64u, j;
    n = n < cap ? n : cap;
    ed_b(k); ed_b(rc); ed_b(motion_enabled(t));
    if (full) {
        ed_b(n); ed_b(n >> 7); ed_b(MOTION_MAX); ed_b(MOTION_MAX >> 7);
    } else {
        ed_b(n); ed_b(64u);
    }
    for (i = j = 0; i < motion.count && j < n; i++) {
        const motion_event_t *e = &motion.event[i];
        if (MOTION_TRK(e) != k) continue;
        ed_b(e->place & 63u); ed_b(MOTION_TID(e) & 0x7Fu); ed_v(e->value);
        j++;
    }
    for (i = j = 0; kinds && i < motion.count && j < n; i++)
        if (MOTION_TRK(&motion.event[i]) == k) {
            ed_b((motion.event[i].param & MOTION_LOCK) != 0u);
            j++;
        }
    for (i = j = 0; kinds && i < motion.count && j < n; i++)
        if (MOTION_TRK(&motion.event[i]) == k) {
            ed_b((MOTION_TID(&motion.event[i]) >> 7) & 1u);
            j++;
        }
}
static int ed_args_ok(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    switch (cmd) {
#if DUELL_LOADREAD
    case ED_PING:
        return n < 3u || n == 4u;
    case ED_INFO: case ED_DUMP: case ED_SMP_INFO:
#else
    case ED_INFO: case ED_DUMP: case ED_SMP_INFO: case ED_PING:
#endif
    case ED_UI_STATE: case ED_UI_PALETTES: case ED_LEARN_GET:
        return !n;
    case ED_GET: case ED_DESC: case ED_PRESET: case ED_PROJECT: case ED_UP_LIST:
    case ED_TRACK_PARAM:
        return n == 2u || (cmd == ED_TRACK_PARAM && (n == 3u || n == 4u || n == 5u));
    case ED_SET:
        return n == 4u;
    case ED_STEP_GET: case ED_NAMES: case ED_SMP_BEGIN: case ED_SMP_ERASE:
    case ED_UP_GET: case ED_UP_LOAD: case ED_UP_ERASE: case ED_WATCH: case ED_MENU_DESC:
        return n == 1u;
    case ED_TRACK_DUMP:
        return n == 1u || (n == 2u && a[1] == 1u);
    case ED_MENU_SET:
        return n == 3u;
    case ED_STEP_SET:
        return n == 9u || n == 12u || (n == 13u && a[12] <= 100u) ||
               ((n == 14u || (n == 15u && a[14] <= 15u)) && a[12] <= 100u && a[13] >= 1u && a[13] <= 4u);
    case ED_TRACK:
        return n <= 1u;
    case ED_TRACK_MIX:
        return n == 1u || n == 4u;
    case ED_TRACK_STEP:
        return n == 2u || n == 10u || n == 13u || (n == 14u && a[13] <= 100u) ||
               ((n == 15u || (n == 16u && a[15] <= 15u)) && a[13] <= 100u && a[14] >= 1u && a[14] <= 4u);
    case ED_MOTION:
        return (n == 1u || (n == 2u && (a[1] == 2u || a[1] == 7u || a[1] == 8u)) || (n == 3u && a[1] == 1u && a[2] <= 1u) ||
                (n == 6u && (a[1] == 3u || a[1] == 5u)) || (n == 4u && a[1] == 4u) || (n == 3u && a[1] == 6u) ||
                 (n == 7u && (a[1] == 9u || a[1] == 11u)) || (n == 5u && a[1] == 10u)) &&
               a[0] < NTRK;
    default:
        return 1;
    }
}

static void ed_handle(const uint8_t *f, uint32_t n)
{
    if (n < 4u)
        return;
    uint32_t cmd = f[3], i;
    const uint8_t *a = f + 4;
    uint32_t na = n - 4u;
    int16_t *vp;
    const param_desc_t *d;
    if (!ed_args_ok(cmd, a, na))
        return;
    if ((cmd >= ED_SMP_BEGIN && cmd <= ED_SMP_INFO) || (cmd >= ED_BACKUP_LIST && cmd <= ED_BACKUP_PUT) ||
        (cmd >= ED_FM6B_BEGIN && cmd <= ED_FM6B_END) || (cmd >= ED_WT_LIST && cmd <= ED_WT_PUT) || cmd == ED_PATCH_RAW)
        autosave_hold();
    ed_begin(cmd);
    if (ed_ui_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_backup_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_wt_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_patchraw_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_fm6_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_menu_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_learn_handle(cmd, a, na)) { ed_send(); return; }
    if (ed_map_handle(cmd, a, na)) { ed_send(); return; }
    if (cmd == ED_BYPASS) {
        if (ed_byp_handle(cmd, a, na)) ed_send();
        return;
    }
    if (cmd == ED_MORPH || cmd == ED_MORPH_ROLL) {
        if (ed_morph_handle(cmd, a, na)) ed_send();
        return;
    }
    if (ed_erase_handle(cmd, a, na)) { ed_send(); return; }
    switch (cmd) {
    case ED_MOTION: {
        track_t *t = &trk[a[0]]; uint32_t rc = 0;
        if (na > 1u && a[1] >= 7u) {
        } else if (na > 1u) {
            if (a[1] == 1u) motion_set_enabled(t, a[2]);
            else if (a[1] == 2u) { load_begin(t, UNDO_PAT); motion_clear(t); load_end(t); }
            else if (a[1] == 3u) rc = motion_set_event(t, a[2], a[3], (int16_t)ed_rv(a + 4));
            else if (a[1] == 4u && a[2] < NSTEP && motion_param(a[3])) motion_delete_event(t, a[2], a[3]);
            else if (a[1] == 5u) rc = motion_set_lock(t, a[2], a[3], (int16_t)ed_rv(a + 4));
            else if (a[1] == 6u && (a[2] < NSTEP || a[2] == 127u)) (void)motion_clear_locks(t, a[2]);
            else if (a[1] == 9u || a[1] == 11u) {
                uint32_t tid = a[3] | (uint32_t)(a[4] & 1u) << 7;
                rc = a[1] == 9u ? motion_set_event(t, a[2], tid, (int16_t)ed_rv(a + 5)) : motion_set_lock(t, a[2], tid, (int16_t)ed_rv(a + 5));
            } else if (a[1] == 10u && a[2] < NSTEP && motion_param(a[3] | (uint32_t)(a[4] & 1u) << 7)) motion_delete_event(t, a[2], a[3] | (uint32_t)(a[4] & 1u) << 7);
            else rc = 1;
            ui.force = 1;
        }
        ed_motion_reply(a[0], rc, na > 1u && a[1] >= 5u, na > 1u && a[1] == 8u);
        break;
    }
    case ED_INFO:
        ed_str(FELUCCA_VERSION, 32);
        ed_b(NENGINES);
        ed_b(P_COUNT);
        ed_b(G_COUNT);
        ed_b(NSTEP);
        ed_b(P_E0);
        for (i = 0; i < NENGINES; i++)
            ed_str(ENGINES[i]->name, PV_LEN);
        ed_b(NTRK);
        ed_b(0);
        ed_b(0x55); ed_b(1); ed_b(ed_ui_caps());
        ed_b(0x4d); ed_b(1); ed_b(64); ed_b(1);
        ed_b(0x42); ed_b(1); ed_b(63);
        ed_b(0x46); ed_b(1); ed_b(FM6_NDEFAULT); ed_b(0);
        ed_b(0x53); ed_b(1); ed_b(3);
        ed_b(0x50); ed_b(1); ed_b(3);
        ed_b(0x4E); ed_b(1); ed_b(ED_MENU_N);
        ed_b(0x52); ed_b(1); ed_b(4);
        ed_b(0x4C); ed_b(1); ed_b(3);
        ed_b(0x41); ed_b(1); ed_b(MOTION_MAX); ed_b(MOTION_MAX >> 7);
        ed_b(0x54); ed_b(1); ed_b(NUDGE_DIV);
        ed_b(0x56); ed_b(1); ed_b(FM6_NBANK);
        ed_b(0x43); ed_b(1); ed_b(ML_N);
        ed_b(0x58); ed_b(1); ed_b(UP_SLOTS & 127u); ed_b(UP_SLOTS >> 7);
        ed_b(0x5A); ed_b(1); ed_b(1);
        ed_b(0x59); ed_b(1); ed_b(NX);
        ed_b(0x5B); ed_b(1); ed_b(1);
        ed_b(0x5C); ed_b(1); ed_b(3);
        ed_b(0x4B); ed_b(1); ed_b(1);
        ed_b(0x4F); ed_b(1); ed_b(1);
        break;
    case ED_GET:
    case ED_SET:
        if (na < 2u || !(d = ed_desc(a[0], a[1], &vp)))
            return;
        if (cmd == ED_SET && na >= 4u) {
            if (a[0] == 1 && a[1] == G_ENGSEL) {
                ed_load_t b;
                ed_load_before(&b);
                set_engine((uint32_t)clamp(ed_rv(a + 2), 0, NENGINES - 1));
                ed_load_after(&b);
            } else if (a[0] == 2) {
                if (d->max > d->min)
                    (void)ed_put(TSEL, XW_BASE + a[1], ed_fit(TSEL, XW_BASE + a[1], ed_rv(a + 2), d), d);
            } else if (d->max > d->min) {
                int b = 0;
                if (a[0] == 0)
                    b = ed_put(TSEL, a[1], ed_fit(TSEL, a[1], ed_rv(a + 2), d), d);
                else
                    *vp = (int16_t)clamp(ed_rv(a + 2), d->min, d->max);
                if (a[0] == 0 && a[1] == P_DKSRC)
                    duck_set_part(song.sel);
                if (a[0] == 0)
                    chords_wake(a[1], *vp);
                if (a[0] == 0 && !b) {
                    (void)motion_capture(TSEL, a[1], *vp);
                    load_extend(TSEL);
                    if (mod_is_src(a[1]) && !*vp)
                        mod_compact(TSEL);
                }
            }
            ui.force = 1;
            ed_w.v[ed_idx(a[0], a[1])] = a[0] == 1 ? *vp : (int16_t)ed_vw(song.sel, a[0] == 2 ? XW_BASE + a[1] : a[1]);
        }
        ed_b(a[0]);
        ed_b(a[1]);
        ed_v(a[0] == 1 ? *vp : ed_vw(song.sel, a[0] == 2 ? XW_BASE + a[1] : a[1]));
        break;
    case ED_DUMP: {
        int16_t sv[EXT_P_LEN];
        ed_view(song.sel, sv);
        for (i = 0; i < ED_NV; i++)
            ed_w.v[i] = ed_cur(i, sv);
        ed_b(ed_eng(TSEL));
        ed_b(TSEL->preset);
        for (i = 0; i < P_COUNT; i++)
            ed_v(motion_base_value(TSEL, i) != TSEL->p[i] ? motion_base_value(TSEL, i) : sv[i]);
        for (i = 0; i < G_COUNT; i++)
            ed_v(song.g[i]);
        break;
    }
    case ED_DESC:
        if (na < 2u || !(d = ed_desc(a[0], a[1], &vp)))
            return;
        ed_b(a[0]);
        ed_b(a[1]);
        ed_b(d->fmt);
        ed_v(d->min);
        ed_v(d->max);
        ed_v(d->def);
        ed_str(d->label, PV_LEN);
        ed_str(d->unit, PV_LEN);
        if (d->fmt == F_ENUM && d->names)
            for (i = 0; i <= (uint32_t)(d->max - d->min) && i < 64u; i++)
                ed_str(d->names[d->min + (int32_t)i], PV_LEN);
        break;
    case ED_STEP_GET:
    case ED_STEP_SET: {
        step_t *st;
        if (na < 1u || a[0] >= NSTEP)
            return;
        st = &TSEL->step[a[0]];
        if (cmd == ED_STEP_SET && na >= 9u) {
            ed_step_put(st, a + 1, na - 1u);
        }
        ed_w.st[a[0]] = ed_step_sig(&seq_steps(TSEL)[a[0]]);
        ed_b(a[0]);
        ed_step_reply(&seq_steps(TSEL)[a[0]]);
        break;
    }
    case ED_PRESET: {
        ed_load_t b;
        if (na < 2u || a[0] >= NENGINES)
            return;
        ed_load_before(&b);
        {
            if (a[0] != TSEL->eng_req)
                set_engine(a[0]);
            apply_preset(a[1]);
        }
        ed_load_after(&b);
        ui.force = 1;
        ed_b(ed_eng(TSEL));
        ed_b(TSEL->preset);
        break;
    }
    case ED_PROJECT:
        if (na < 2u || a[0] > 2u || a[1] >= 16u)
            return;
        if (a[0] == 1u) {
            if (ed_flash_stop() || project_save(a[1]))
                return;
        }
        else if (a[0] == 0u)
            project_load(a[1]);
        ed_b(a[0]);
        ed_b(a[1]);
        ed_b(project_used(a[1]));
        break;
    case ED_NAMES:
        if (na < 1u || a[0] >= NENGINES)
            return;
        ed_b(a[0]);
        ed_b(ds_count(a[0]));
        for (i = 0; i < ds_count(a[0]); i++)
            ed_str(ds_name(a[0], i), 12);
        for (i = 0; i < 2u; i++)
            ed_str(ENGINES[a[0]]->page_title[i], PV_LEN);
        break;
    case ED_SMP_BEGIN:
    case ED_SMP_ERASE:
    case ED_SMP_END:
        if (na < 1u || a[0] >= 3u)
            return;
        ed_b(a[0]);
        ed_b(cmd == ED_SMP_ERASE ? 0u : 6u);
        break;
    case ED_SMP_WRITE:
        if (na < 5u || a[0] >= 3u)
            return;
        for (i = 0; i < 4u; i++)
            ed_b(a[i]);
        ed_b(6u);
        break;
    case ED_SMP_INFO:
        ed_b(0u);
        ed_b(0u);
        break;
    case ED_UP_LIST: {
        uint32_t s0, cnt;
        if (na < 2u)
            return;
        s0 = a[0];
        cnt = a[1] > 16u ? 16u : a[1];
        if (s0 >= UP_SLOTS)
            cnt = 0;
        else if (s0 + cnt > UP_SLOTS)
            cnt = UP_SLOTS - s0;
        ed_b(s0);
        ed_b(cnt);
        ed_b(UP_SLOTS > 127u ? 127u : UP_SLOTS);
        for (i = s0; i < s0 + cnt; i++) {
            char nm[13] = {0};
            sl_name(i, nm);
            ed_b(1);
            ed_b(sl_engine(i));
            ed_str(nm, 12);
        }
        for (i = s0; i < s0 + cnt; i++)
            ed_b(sl_cat(i));
        for (i = s0; i < s0 + cnt; i++)
            ed_b((uint32_t)up_used(i));
        break;
    }
    case ED_UP_GET: {
        int16_t v[EXT_P_LEN];
        char nm[13] = {0};
        const up_rec_t *r;
        uint32_t u;
        if (na < 1u || a[0] >= UP_SLOTS)
            return;
        u = (uint32_t)up_used(a[0]);
        r = up_rec(a[0]);
        sl_values(a[0], v);
        sl_name(a[0], nm);
        ed_b(a[0]);
        ed_b(1);
        ed_b(sl_engine(a[0]));
        ed_str(nm, 12);
        for (i = 0; i < P_COUNT; i++)
            ed_v(v[i]);
        for (i = 0; i < 16u; i++) {
            ed_b(u ? r->note[i] & 0x7Fu : 0u);
            ed_b(u ? r->flags[i] & 0x7Fu : 0u);
        }
        ed_b(0);
        ed_b(sl_cat(a[0]));
        ed_b(u);
        ed_b(NX);
        for (i = 0; i < NX; i++)
            ed_v(v[XW_BASE + i]);
        break;
    }
    case ED_UP_PUT: {
        static up_rec_t r;
        uint32_t slot = 0, rc;
        if (na < 1u)
            return;
        rc = (uint32_t)up_parse(a, na, &r, &slot);
        if (!rc && ed_flash_stop())
            rc = 2;
        if (!rc) {
            int16_t v[EXT_P_LEN];
            up_values(&r, v);
            for (i = 0; i < P_COUNT; i++)
                up_set_value(&r, i, v[i]);
            rc = up_put(slot, &r) ? 2u : 0u;
        }
        ed_b(a[0]);
        ed_b(rc);
        break;
    }
    case ED_UP_STORE: {
        char nm[13] = {0};
        uint32_t n0, rc = 1;
        if (na < 1u)
            return;
        for (n0 = 0; 1u + n0 < na && a[1 + n0] && n0 < 13u; n0++)
            ;
        if (a[0] < UP_SLOTS && (!n0 || up_name_ok(a + 1, n0)) &&
            (1u + n0 == na || (2u + n0 == na && !a[1u + n0]))) {
            for (i = 0; i < n0; i++)
                nm[i] = (char)a[1 + i];
            int r;
            r = ed_flash_stop() ? 2 : up_store(a[0], nm);
            rc = r ? 2u : 0u;
            if (!r)
                up_adopt(song.sel % NTRK, a[0]);
        }
        ed_b(a[0]);
        ed_b(rc);
        break;
    }
    case ED_UP_LOAD:
        if (na < 1u)
            return;
        ed_b(a[0]);
        if (a[0] < UP_SLOTS)
            sl_load(a[0]);
        ed_b(a[0] < UP_SLOTS ? 0u : 1u);
        break;
    case ED_UP_ERASE:
        if (na < 1u)
            return;
        ed_b(a[0]);
        ed_b(a[0] >= UP_SLOTS ? 1u : !up_used(a[0]) ? 0u : ed_flash_stop() || sl_restore(a[0]) ? 2u : 0u);
        break;
    case ED_WATCH: {
        uint32_t keep, v4was = ed_w.v4, v5was = ed_w.v5;
        if (na < 1u)
            return;
        keep = ed_w.on && ed_w.resets == usb.resets && (a[0] & 1u);
        ed_w.on = a[0] & 1u;
        ed_w.v4 = (uint8_t)(ed_w.on && (a[0] & 2u));
        ed_w.v5 = (uint8_t)(ed_w.on && (a[0] & 4u));
        ed_w.resets = usb.resets;
        if (ed_w.on && !keep)
            ed_shadow();
        else if (keep && ((ed_w.v4 && !v4was) || (ed_w.v5 && !v5was))) {
            int16_t ov[EXT_P_LEN];
            ed_view(ed_other(), ov);
            for (i = 0; i < ED_NT; i++)
                ed_w.tv[i] = (int16_t)ed_vw(i / 3u, ED_TIDS[i % 3u]);
            for (i = 0; i < ED_NO; i++)
                ed_w.ov[i] = ov[i < P_COUNT ? i : XW_BASE + i - P_COUNT];
        }
        ed_b(ed_w.on | ed_w.v4 << 1 | ed_w.v5 << 2);
        break;
    }
    case ED_PING:
        ed_b(0);
#if DUELL_LOADREAD
        {
            uint32_t v[22], i, j;
            if (na == 4u) {
                uint16_t *q = a[1] < 8u ? &BD_DLY[a[1] >> 2][a[1] & 3u] : a[1] < 10u ? &BD_DMOD[a[1] - 8u] : a[1] < 12u ? &BD_DEV[a[1] - 10u] : a[1] < 15u ? &BD_TWX[a[1] - 12u] : a[1] < 25u ? &BD_ENG[a[1] - 15u].c : a[1] < 31u ? &bd_rv[a[1] - 25u] : 0;
                if (a[0] == 4u && a[1] == 31u) {
                    bd_pool_lim_now = a[2] | (uint32_t)a[3] << 7;
                    ed_b(a[2]);
                    ed_b(a[3]);
                    break;
                }
                if (a[0] == 4u && q)
                    *q = (uint16_t)(a[2] | a[3] << 7);
                ed_b(q ? *q & 127u : 0u);
                ed_b(q ? *q >> 7 : 0u);
                break;
            }
            if (na == 2u) {
                const uint8_t *b = (const uint8_t *)scope_buf + ((lrt_i + a[1]) & 31u) * 16u;
                if (a[0] == 3u)
                    lrt_go = 0;
                for (i = 0; i < 16u; i++) {
                    ed_b(b[i] & 127u);
                    ed_b(b[i] >> 7);
                }
                ed_b(lrt_go == 255u);
                break;
            }
            if (na)
                lr_open = a[0] & 1u;
            v[0] = cpu_sum, v[1] = cpu_n, v[2] = cpu_pk, v[3] = cpu_miss, v[4] = shed_count, v[5] = guard_count;
            v[6] = vp_sounding(&trk[0]), v[7] = vp_sounding(&trk[1]), v[8] = trk_nvoice(&trk[0]), v[9] = trk_nvoice(&trk[1]), v[10] = trk_nkeys_both();
            v[11] = bd_pool_buf[bd_pool_i].pool, v[12] = bd_pool_buf[bd_pool_i].c[0], v[13] = bd_pool_buf[bd_pool_i].c[1];
            v[14] = tc.up | (uint32_t)bd_one_now << 2;
            v[15] = shed_held, v[17] = tcs.silent;
            v[16] = tcs.pauses, v[18] = tcs.noanswer | tc.park << 16, v[19] = tcs.refused;
            v[20] = lr_under, v[21] = lr_marg;
            lr_marg = 0x7FFFFFFFu;
            cpu_pk = 0;
            for (i = 0; i < 22u; i++)
                for (j = 0; j < 5u; j++)
                    ed_b((v[i] >> (7u * j)) & 127u);
        }
#endif
        break;
    case ED_TRACK:
        if (na >= 1u && a[0] < NSHOWN && a[0] != song.sel) {
            track_select(a[0]);
            if (ed_w.on)
                ed_shadow();
        }
        ed_b(song.sel);
        ed_b(NTRK);
        for (i = 0; i < NTRK; i++) {
            ed_b(ed_eng(&trk[i]));
            ed_b(trk[i].preset);
            ed_v(ed_vw(i, P_LEVEL));
            ed_b(trk[i].p[P_MUTE] != 0);
            ed_b((song.rec >> i) & 1u);
        }
        break;
    case ED_TRACK_MIX: {
        track_t *t;
        int16_t *lv;
        if (na < 1u || a[0] >= NTRK)
            return;
        t = &trk[a[0]];
        lv = &t->p[P_LEVEL];
        if (na >= 4u) {
            *lv = (int16_t)clamp(ed_rv(a + 1), 0, 127);
            t->p[P_MUTE] = (int16_t)(a[3] ? 1 : 0);
            ed_known(a[0], P_LEVEL);
            ed_known(a[0], P_MUTE);
            ui.force = 1;
        }
        ed_b(a[0]);
        ed_v(*lv);
        ed_b(t->p[P_MUTE] != 0);
        break;
    }
    case ED_TRACK_DUMP: {
        int16_t tv[EXT_P_LEN];
        if (na < 1u || a[0] >= NTRK)
            return;
        ed_view(a[0], tv);
        ed_b(a[0]);
        ed_b(ed_eng(&trk[a[0]]));
        ed_b(trk[a[0]].preset);
        for (i = 0; i < P_COUNT; i++)
            ed_v(na >= 2u || motion_base_value(&trk[a[0]], i) != trk[a[0]].p[i] ? motion_base_value(&trk[a[0]], i) : tv[i]);
        break;
    }
    case ED_TRACK_STEP: {
        step_t *st;
        if (na < 2u || a[0] >= NTRK || a[1] >= NSTEP)
            return;
        st = &trk[a[0]].step[a[1]];
        if (na >= 10u)
            ed_step_put(st, a + 2, na - 2u);
        if (a[0] == song.sel)
            ed_w.st[a[1]] = ed_step_sig(&seq_steps(&trk[a[0]])[a[1]]);
        ed_b(a[0]);
        ed_b(a[1]);
        ed_step_reply(&seq_steps(&trk[a[0]])[a[1]]);
        break;
    }
    case ED_TRACK_PARAM: {
        track_t *t;
        uint32_t sc = (na & 1u) ? a[na - 1u] : 0u;
        uint32_t raw = sc & 4u, wid;
        sc &= ~4u;
        if (na < 2u || a[0] >= NTRK || (sc != 0u && sc != 2u) || a[1] >= (sc == 2u ? NX : P_COUNT))
            return;
        t = &trk[a[0]];
        d = sc == 2u ? xdesc(t, a[1]) : ed_tdesc(t, a[1]);
        vp = sc == 2u ? &XV(t, a[1]) : &t->p[a[1]];
        wid = sc == 2u ? XW_BASE + a[1] : a[1];
        if (na >= 4u) {
            int b = 0;
            if (d->max > d->min) {
                if (raw)
                    ed_store(t, wid, ed_fit(t, wid, ed_rv(a + 2), d));
                else
                    b = ed_put(t, wid, ed_fit(t, wid, ed_rv(a + 2), d), d);
            }
            if (sc == 2u)
                ed_known_x(a[0], a[1]);
            else {
                if (!b)
                    (void)motion_capture(t, a[1], t->p[a[1]]);
                ed_known(a[0], a[1]);
            }
#if !DUELL_LOADREAD
            ui.force = 1;
#endif
        }
        ed_b(a[0]);
        ed_b(a[1]);
        ed_v(raw ? *vp : ed_vw(a[0], wid));
        if (na & 1u)
            ed_b(a[na - 1u]);
        break;
    }
    default:
        return;
    }
    ed_send();
}

static void ed_service(void)
{
    const uint8_t *p;
    uint32_t n;
    ed_sync();
    if (!ota_frame_get(&p, &n) || n < 4u || p[0] != ED_HDR0 || p[1] != ED_HDR1 || p[2] != ED_HDR2)
        return;
    ed_w.last_ms = fm1_ms;
    if (p[3] >= ED_SMP_BEGIN) {
        ed_handle(p, n);
        ota_frame_done();
        return;
    }
    {
        static uint8_t f[64];
        uint32_t k = n > sizeof f ? sizeof f : n, i;
        for (i = 0; i < k; i++)
            f[i] = p[i];
        ota_frame_done();
        ed_handle(f, k);
    }
}

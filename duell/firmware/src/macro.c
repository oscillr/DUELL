/* SPDX-License-Identifier: GPL-3.0-only */
enum { MAC_MORPH, MAC_TIMBRE, MAC_ENVELOPE, MAC_FILTER, MAC_CHARACTER, MAC_MOTION, MAC_SPACE, MAC_KILL, MAC_N,
       MAC_DEPTH = MAC_N };
#define MAC_NPART 5u
static const char *const MAC_NAME[MAC_N + 1u] = {"MORPH", "TIMBRE", "ENV MACRO", "FILTER MACRO", "CHARACTER", "MOTION", "SPACE", "KILL", "DEPTH"};
static volatile int8_t mac_v[NLIVE][MAC_NPART];

#define MAC_SHP 0xFFu
enum { MC_ALWAYS, MC_LINK_OFF, MC_SYNC1_OFF, MC_SYNC2_OFF, MC_DENSITY, MC_AN_PLAIN };
typedef struct { uint8_t id; int8_t share; uint8_t when; } mac_tgt_t;
static const mac_tgt_t MAC_ENV_T[] = {
    {P_REL, 100, MC_ALWAYS}, {P_ATK, 60, MC_ALWAYS}, {P_DEC, 40, MC_ALWAYS}, {P_E2ATK, 60, MC_ALWAYS}, {P_E2REL, 100, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_FILT_T[] = {
    {P_FREEA, 100, MC_ALWAYS}, {P_CUT2, 100, MC_LINK_OFF}, {P_E2FLT, -30, MC_ALWAYS}, {P_KTRK, 30, MC_ALWAYS}, {XW_BASE + X_KTRK2, 30, MC_ALWAYS},
    {P_FREEB, -15, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_CHAR_T[] = {
    {P_DIST, 100, MC_ALWAYS}, {P_DRV2, 60, MC_ALWAYS}, {P_FREEB, 20, MC_ALWAYS}, {P_RES2, 20, MC_ALWAYS}, {P_FREEA, -10, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_MOT_T[] = {
    {XW_BASE + X_LFO1LVL, 100, MC_ALWAYS}, {XW_BASE + X_LFO2LVL, 60, MC_ALWAYS}, {P_LRATE, 100, MC_SYNC1_OFF}, {P_L2RATE, 100, MC_SYNC2_OFF}, {0, 0, 0}};
#define ME(k) (P_E0 + (k))
static const mac_tgt_t MAC_TIM_ANALOG[] = {{MAC_SHP, 100, MC_ALWAYS}, {ME(2), 100, MC_AN_PLAIN}, {ME(6), 40, MC_ALWAYS}, {ME(1), 20, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_PHASE[] = {{ME(2), 100, MC_ALWAYS}, {ME(3), -50, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_LOFI[] = {{ME(7), 100, MC_ALWAYS}, {MAC_SHP, 50, MC_ALWAYS}, {ME(3), 20, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_VOICE[] = {{MAC_SHP, 100, MC_ALWAYS}, {ME(5), -50, MC_ALWAYS}, {ME(6), 30, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_TRIO[] = {{MAC_SHP, 100, MC_ALWAYS}, {ME(3), 30, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_WHEEL[] = {{ME(3), 100, MC_ALWAYS}, {ME(2), -50, MC_ALWAYS}, {ME(5), 25, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_PHYS[] = {{MAC_SHP, 100, MC_ALWAYS}, {ME(2), 60, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_NOISE[] = {{MAC_SHP, 100, MC_ALWAYS}, {ME(5), 40, MC_DENSITY}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_FM6[] = {{ME(2), 100, MC_ALWAYS}, {ME(1), 25, MC_ALWAYS}, {ME(4), -30, MC_ALWAYS}, {0, 0, 0}};
static const mac_tgt_t MAC_TIM_WAVE[] = {{MAC_SHP, 100, MC_ALWAYS}, {ME(2), 40, MC_ALWAYS}, {0, 0, 0}};
#undef ME
static const mac_tgt_t *mac_timbre(uint32_t e)
{
    const engine_t *g = ENGINES[eng_idx(e)];
    return g == &ENG_ANALOG ? MAC_TIM_ANALOG : g == &ENG_PHASE ? MAC_TIM_PHASE : g == &ENG_LOFI ? MAC_TIM_LOFI : g == &ENG_FORMANT ? MAC_TIM_VOICE
         : g == &ENG_TRIO ? MAC_TIM_TRIO : g == &ENG_WHEEL ? MAC_TIM_WHEEL : g == &ENG_PHYS ? MAC_TIM_PHYS : g == &ENG_NOISE ? MAC_TIM_NOISE
         : g == &ENG_FM6 ? MAC_TIM_FM6 : g == &ENG_WAVE ? MAC_TIM_WAVE : 0;
}
static const mac_tgt_t *mac_tab(uint32_t m, const track_t *t)
{
    switch (m) {
    case MAC_TIMBRE: return mac_timbre(t->eng_req);
    case MAC_ENVELOPE: return MAC_ENV_T;
    case MAC_FILTER: return MAC_FILT_T;
    case MAC_CHARACTER: return MAC_CHAR_T;
    case MAC_MOTION: return MAC_MOT_T;
    }
    return 0;
}
static int mac_when(uint32_t w, const track_t *t)
{
    switch (w) {
    case MC_LINK_OFF: return !XV(t, X_LINK);
    case MC_SYNC1_OFF: return !t->p[P_LSYNC];
    case MC_SYNC2_OFF: return !t->p[P_L2SYNC];
    case MC_DENSITY: return t->p[P_E0] == NZ_LFSR || t->p[P_E0] == NZ_META;
    case MC_AN_PLAIN: return t->p[P_E0] != 4 && t->p[P_E0] != 5 && t->p[P_E0] < 7;
    }
    return 1;
}
static int mac_any(void)
{
    uint32_t pi, m;
    for (pi = 0; pi < NLIVE; pi++)
        for (m = 0; m < MAC_NPART; m++)
            if (mac_v[pi][m])
                return 1;
    return 0;
}
static void mac_build(uint32_t pi)
{
    const track_t *t = &trk[pi];
    mac_set_t *ms = &mac_set[pi][(mac_cur[pi] & 1u) ^ 1u];
    uint32_t m, k, j;
    ms->n = 0;
    ms->shp = 0;
    ms->eng = (uint8_t)eng_idx(t->eng_req);
    for (m = 0; m < MAC_NPART; m++) {
        int32_t v = mac_v[pi][m];
        const mac_tgt_t *g = v ? mac_tab(MAC_TIMBRE + m, t) : 0;
        for (k = 0; g && g[k].share; k++) {
            int32_t a = v * g[k].share, o;
            uint32_t id = g[k].id;
            if (!mac_when(g[k].when, t))
                continue;
            if (id == MAC_SHP) {
                ms->shp += a * (128 * 256) / 10000;
                continue;
            }
            {
                const param_desc_t *d = mod_pd(t, id);
                if (d->max <= d->min || d->fmt == F_ENUM)
                    continue;
                o = a * (d->max - d->min) / 10000;
            }
            for (j = 0; j < ms->n && ms->id[j] != id; j++)
                ;
            if (j == ms->n) {
                if (j >= MAC_NT)
                    continue;
                ms->id[j] = (uint8_t)id;
                ms->off[j] = 0;
                ms->n++;
            }
            ms->off[j] = (int16_t)clamp(ms->off[j] + o, -32000, 32000);
        }
    }
    mac_cur[pi] = (uint8_t)((mac_cur[pi] & 1u) ^ 1u);
    mac_live[pi] = (uint8_t)(ms->n || ms->shp);
}
static void mac_poll(void)
{
    static uint32_t at;
    uint32_t pi;
    if (!mac_any() && !(mac_live[0] | mac_live[1]))
        return;
    if (fm1_ms == at)
        return;
    at = fm1_ms;
    for (pi = 0; pi < NLIVE; pi++)
        mac_build(pi);
}
static int32_t mac_from_cc(uint32_t v) { return v >= 64u ? ((int32_t)v - 64) * 100 / 63 : ((int32_t)v - 64) * 100 / 64; }

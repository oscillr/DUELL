/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define DAC_TICKS 544u
#define CPU_AVG (4096u / HALF_FRAMES)
#define OUT_SHIFT 7

static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));

#define DBG_MAGIC 0x44424731u
struct felucca_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage, page, home;
    uint32_t prev_stage, prev_page, prev_home, prev_rst, prev_frames;
    uint32_t erase_max_us, erase_last_us, prog_max_us, erases;
} felucca_dbg __attribute__((section(".noinit")));
static volatile uint32_t audio_halves, audio_max_us;
static volatile uint32_t t5_nested_ticks;
static uint32_t audio_cpu_rem;

#ifdef FELUCCA_METER_EST
static uint32_t meter_est_us(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NLIVE; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active != 0;
    return CPU_BUDGET_US * (16u + 10u * n) / 100u;
}
#endif

#ifndef MDAC_SHIFT
#define MDAC_SHIFT 9
#endif
static volatile uint8_t duck_on;
#if FELUCCA_UAC
static uint32_t duck_u;
static __attribute__((noinline)) void duck_usb(int32_t *o, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        if (duck_on)
            duck_u = duck_u + 32768u / HALF_FRAMES < 32768u ? duck_u + 32768u / HALF_FRAMES : 32768u;
        else
            duck_u = duck_u > 32768u / HALF_FRAMES ? duck_u - 32768u / HALF_FRAMES : 0u;
        o[2u * i] = (int32_t)((int64_t)o[2u * i] * (int32_t)(32768u - duck_u) >> 15);
        o[2u * i + 1u] = (int32_t)((int64_t)o[2u * i + 1u] * (int32_t)(32768u - duck_u) >> 15);
    }
}
#endif
static inline int32_t mdac_sat(int32_t v)
{
    int32_t s = v >> 31;
    return (v >> (15 + OUT_SHIFT)) != s ? s ^ ((1 << (15 + OUT_SHIFT)) - 1) : v;
}
static int32_t mdac_g = -1;
static inline int32_t mdac_apply(int32_t v, int32_t k, uint32_t s)
{
    return mdac_sat((v * k) >> (23u - s - OUT_SHIFT));
}
static __attribute__((noinline)) void master_dac(int32_t *out, uint32_t n)
{
    uint32_t i, s, q = song.master_q12, p = master_g16;
    int32_t t = (int32_t)((p >> 4) == q ? p << 8 : q << 12), g = mdac_g < 0 ? t : mdac_g;
    for (i = 0; i < n && g != t; i++) {
        int32_t d = t - g, k;
        g += d > 0 ? (d + ((1 << MDAC_SHIFT) - 1)) >> MDAC_SHIFT : d >> MDAC_SHIFT;
        s = g < (1 << 21) ? 6u : 9u;
        k = g >> s;
        out[2u * i] = mdac_apply(out[2u * i], k, s);
        out[2u * i + 1u] = mdac_apply(out[2u * i + 1u], k, s);
    }
    s = g < (1 << 21) ? 6u : 9u;
    for (; i < n; i++) {
        out[2u * i] = mdac_apply(out[2u * i], g >> s, s);
        out[2u * i + 1u] = mdac_apply(out[2u * i + 1u], g >> s, s);
    }
    mdac_g = g;
}

static void audio_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    mix_block(out, n);
#if FELUCCA_UAC
    if (duck_on || duck_u)
        duck_usb(out, n);
    uac_tap(out, n);
#endif
    master_dac(out, n);
    if (!scope_mix && !DUELL_LOADREAD)
        for (i = 1; i < n; i += 2u)
            scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)(out[2u * i] >> OUT_SHIFT);
    click_render(out, n, OUT_SHIFT);
#if DUELL_TWOCORE
    TSG_END();
#endif
}

#if FELUCCA_UAC
#define DUCK_HALVES (UA_N / HALF_FRAMES)
#else
#define DUCK_HALVES 2u
#endif
#define DUCK_STEP (32768u / HALF_FRAMES)
static volatile uint8_t duck_zero;
static uint32_t duck_g = 32768u;
static __attribute__((noinline)) void duck_half(int32_t *o)
{
    uint32_t i, g0 = duck_g;
    for (i = 0; i < 2u * HALF_FRAMES; i += 2u) {
        if (duck_on)
            duck_g = duck_g > DUCK_STEP ? duck_g - DUCK_STEP : 0u;
        else
            duck_g = duck_g + DUCK_STEP < 32768u ? duck_g + DUCK_STEP : 32768u;
        o[i] = (int32_t)((int64_t)o[i] * duck_g >> 15);
        o[i + 1u] = (int32_t)((int64_t)o[i + 1u] * duck_g >> 15);
    }
    if (!duck_on)
        duck_zero = 0;
    else if (!g0 && duck_zero < DUCK_HALVES)
        duck_zero++;
}
#ifndef AUDIO_DUCK_IDLE
#define AUDIO_DUCK_IDLE() ((void)0)
#endif
#define DUCK_WAIT_TICKS (30000u * FM1_TICKS_PER_US)
static void audio_duck(void)
{
    uint32_t t0 = fm1_ticks();
    duck_on = 1;
    while (duck_zero < DUCK_HALVES && audio_halves && fm1_ticks() - t0 < DUCK_WAIT_TICKS)
        AUDIO_DUCK_IDLE();
}
static void audio_unduck(void) { duck_on = 0; }

#define TAIL_LOOK_MS 20u
#define TAIL_HOLD_MS 2000u
#define TAIL_MAX_MS 20000u
#define TAIL_LSB 8
static uint32_t tail_look, tail_loud, tail_voice;
static __attribute__((noinline)) void tail_watch(void)
{
    uint32_t i, k;
    if (fm1_ms - tail_look < TAIL_LOOK_MS)
        return;
    tail_look = fm1_ms;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active) {
                tail_voice = tail_loud = fm1_ms;
                return;
            }
    for (i = 0; i < 2u * HALF_WORDS; i++)
        if ((uint32_t)(abuf[i] + (TAIL_LSB << (OUT_SHIFT + 1))) > 2u * (TAIL_LSB << (OUT_SHIFT + 1))) {
            tail_loud = fm1_ms;
            return;
        }
#if FELUCCA_UAC
    for (i = 0; uac.feed && i < UA_N; i++) {
        uint32_t w = ua_ring[i];
        if ((uint32_t)((int16_t)w + TAIL_LSB) > 2u * TAIL_LSB || (uint32_t)((int16_t)(w >> 16) + TAIL_LSB) > 2u * TAIL_LSB) {
            tail_loud = fm1_ms;
            return;
        }
    }
#endif
}
#define TAIL_QUIET() (fm1_ms - tail_loud >= TAIL_HOLD_MS || fm1_ms - tail_voice >= TAIL_MAX_MS)

#define SHED_HELD 1u
#define SHED_FAST 2u
#define SHED_FAST_N 2u
static volatile uint8_t shed_req;
static uint32_t shed_lag;
static uint32_t shed_seen;
#define SHED_FULL_TICKS ((HALF_FRAMES * 1000000u / FS) * FM1_TICKS_PER_US)
#define SHED_LAG_TICKS (SHED_FULL_TICKS / 4u)
#define SHED_HELD_LAG_TICKS (SHED_FULL_TICKS / 2u)
static uint32_t shed_count;
#if DUELL_BENCH
static uint32_t shed_pct = 85u;
#endif
#if DUELL_BENCH || DUELL_LOADREAD
static uint32_t shed_held;
#define SHED_HELD_INC() (shed_held++)
#else
#define SHED_HELD_INC() ((void)0)
#endif

#if defined(BENCH_NOLIMIT)
#define BENCH_NOSHED_ON 1
#else
#define BENCH_NOSHED_ON 0
#endif
static uint32_t shed_check(uint32_t all);
static __attribute__((noinline)) uint32_t shed_check(uint32_t all)
{
    uint32_t lag, held;
    lag = shed_lag + all > SHED_FULL_TICKS ? shed_lag + all - SHED_FULL_TICKS : 0u;
    held = lag > SHED_HELD_LAG_TICKS && lag > shed_lag && (shed_seen == shed_count + vage || lag > SHED_FULL_TICKS * 5u / 8u);
    shed_seen = shed_count + vage;
    shed_lag = lag;
#if !defined(BENCH_NOLIMIT)
    if (lag > SHED_LAG_TICKS && !LR_OPEN)
        shed_req |= held ? SHED_FAST | SHED_HELD : SHED_FAST;
    ovl_step(lag > SHED_LAG_TICKS && !LR_OPEN, song.cpu_q8);
#else
    (void)held;
#endif
#if DUELL_LOADREAD
    return all / FM1_TICKS_PER_US;
#else
    return (all - t5_nested_ticks) / FM1_TICKS_PER_US;
#endif
}

static uint32_t shed_released(uint32_t n)
{
    uint32_t p, i, k;
    for (k = 0; k < n; k++) {
        voice_t *best = 0;
        for (p = 0; p < NPART; p++)
            for (i = 0; i < NVOICE; i++) {
                voice_t *v = &trk[p].v[i];
                if (v->active && !v->gate && v->stage != 4u && !VS_FROZEN(&trk[p], i) && (!best || v->age < best->age))
                    best = v;
            }
        if (!best)
            break;
        voice_kill(best);
        shed_count++;
    }
    return k;
}

#define GUARD_TICKS (SHED_FULL_TICKS + SHED_LAG_TICKS)    
#define GUARD_N 2u
static uint32_t guard_q;
static uint32_t guard_count;
static void guard_block(uint32_t t0, uint32_t tb, uint32_t k)
{
    const uint32_t te = fm1_ticks(), left = HALF_FRAMES / CTL - 1u - k;
    if (k)
        guard_q += (te - tb) - (guard_q >> 3);
#if !defined(BENCH_NOLIMIT)
    if (left && !LR_OPEN && (te - t0) + left * (guard_q >> 3) > GUARD_TICKS && shed_released(GUARD_N))
        guard_count++;
#else
    (void)left;
#endif
}

static uint32_t shed_tail(void)
{
    uint32_t p, i;
    voice_t *best = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && !v->gate && v->stage != 4u && !VS_FROZEN(&trk[p], i) && (!best || v->env < best->env))
                best = v;
        }
    if (best) {
        voice_kill(best);
        shed_count++;
    }
    return best != 0;
}
static void shed_voice(void)
{
    uint32_t p, i;
    voice_t *best = 0;
    if (shed_tail())
        return;
    for (p = 0; p < NPART; p++) {
        const track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t), low = mode == V_POLY ? lowest_held(t) : 0u;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && v->gate && v->stage != 4u && !VS_FROZEN(&trk[p], i) &&
                ((mode == V_POLY && i != low) || (mode != V_POLY && i > 0u))) {
                if (!best || v->age < best->age)
                    best = v;
            }
        }
    }
    if (best) {
        voice_kill(best);
        shed_count++;
        SHED_HELD_INC();
    }
}

void fm1_alnk0_irq(void)
{
    uint8_t p;
    uint32_t t0;
    felucca_dbg.in_audio = 1;
    p = fm1_audio_pending();
#if DUELL_BENCH
    if (bench_tl_on && (p & FM1_AUDIO_HALF))
        bench_half();
#endif
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us, late;
        int32_t *o = &abuf[half * HALF_WORDS];
        fm1_audio_ack_half();
        if (shed_req) {
            uint32_t r = shed_req;
            shed_req = 0;
            if (r & SHED_FAST) {
                const uint32_t want = shed_lag > SHED_HELD_LAG_TICKS ? 2u * SHED_FAST_N : SHED_FAST_N;
                if (shed_released(want) < (shed_lag > SHED_HELD_LAG_TICKS ? want : 1u) && (r & SHED_HELD))
                    shed_voice();
            }
        }
#if FELUCCA_UAC
        uac_render_start();
#endif
#if DUELL_TWOCORE
        tc_half_begin(t0);
#endif
#if DUELL_BENCH
        bench_t0d = t0 - bench_t0p, bench_t0p = t0;
        if (bench_t0d > (HALF_FRAMES * DAC_TICKS * 3u) / 2u && bench_t0d < 0x40000000u) {
            if (duck_on || duck_g < 32768u)
                bench_skips_duck++;
            else {
                bench_skips++;
                if (bench_t0d / FM1_TICKS_PER_US > bench_skip_us)
                    bench_skip_us = bench_t0d / FM1_TICKS_PER_US;
            }
        }
        bench_nfp = bench_nf, bench_nf = bench_noff;
#endif
#if defined(BENCH_WX) && (BENCH_WX & 2)
        fm1_irq_off();
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL) {
            const uint32_t tb = fm1_ticks();
#if DUELL_BENCH
            bench_bt[b / CTL] = tb;
#endif
#ifdef FM1_INPUT_LAT
            kb_out_tick = t0 + (HALF_FRAMES + b) * DAC_TICKS;
#endif
            audio_block(o + 2u * b, CTL);
#if DUELL_TWOCORE
            guard_block(tcr.h0, tb, b / CTL);
#else
            guard_block(t0, tb, b / CTL);
#endif
#if DUELL_LOADREAD && DUELL_TWOCORE
            {
                int32_t m = (int32_t)(tcr.h0 + (HALF_FRAMES + b) * DAC_TICKS - fm1_ticks());
                if (m < 0)
                    lr_under++;
                if (m < (int32_t)lr_marg)
                    lr_marg = (uint32_t)m;
            }
#endif
        }
#if DUELL_BENCH
        bench_bt[HALF_FRAMES / CTL] = fm1_ticks();
#endif
#if defined(BENCH_WX) && (BENCH_WX & 2)
        fm1_irq_on();
#endif
        if (duck_on || duck_g < 32768u)
            duck_half(o);
        audio_halves++;
        us = shed_check(fm1_ticks() - t0);
#ifdef FELUCCA_METER_EST
        us = meter_est_us();
#endif
        if (us > audio_max_us)
            audio_max_us = us;
#if DUELL_LOADREAD && DUELL_TWOCORE
        lrt_half(us, shed_lag > SHED_FULL_TICKS * 2u / 5u);
#endif
        cpu_sum += us;
        cpu_n++;
        if (us > cpu_pk)
            cpu_pk = us;
        {
            uint32_t load = song.cpu_q8 * (CPU_AVG - 1u) + (us * 256u) / (HALF_FRAMES * 1000000u / FS) + audio_cpu_rem;
            song.cpu_q8 = load / CPU_AVG;
            audio_cpu_rem = load % CPU_AVG;
        }
        late = fm1_audio_free_half() != half;
        cpu_miss += (us > CPU_BUDGET_US) | late;
        if (late) {
            felucca_dbg.late++;
#if DUELL_TWOCORE
            tcr.over = 1;
#endif
#if DUELL_BENCH
            bench_late(us);
#endif
        }
        felucca_dbg.halves++;
        felucca_dbg.last_us = us;
        if (us > felucca_dbg.max_us)
            felucca_dbg.max_us = us;
        felucca_dbg.cpu_q8 = song.cpu_q8;
    }
    felucca_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}

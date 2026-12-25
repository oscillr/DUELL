/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI clock contributions by ChanceTheMaker and keremimo (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static struct {
    uint32_t pos, rendered, last_ms, start_ms, rem, interval_ms;
    uint32_t pulse_samples, interp_q8, tempo_ms;
    uint8_t mode, have_pulse, tempo_valid, tempo_n;
    uint8_t seen;
    uint8_t stopped;
    uint8_t lock;
    uint8_t det_n[3];
    uint32_t det_t0[3], det_last[3];
} midi_clock;

#define AUTO_LOCK_N 3u
#define AUTO_LOCK_MS 250u
#define AUTO_MIN_MS 8u
#define AUTO_MAX_MS 80u
#define AUTO_DROP_MS 1000u

static uint32_t clock_src(void)
{
    uint32_t m = (uint32_t)song.g[G_CLOCK];
    return m == CLK_AUTO ? midi_clock.lock : m < CLK_AUTO ? m : 0u;
}

static uint32_t clock_state(void)
{
    if (!clock_src())
        return 0;
    if (song.g[G_CLOCK] == CLK_AUTO)
        return 1;
    return midi_clock.seen && (int32_t)(fm1_ms - midi_clock.last_ms) < 1000 ? 1u : 2u;
}

static __attribute__((noinline)) void clock_rescale(uint32_t old_beat, uint32_t new_beat)
{
    uint32_t i, ratio = (new_beat << 12) / old_beat;
    for (i = 0; i < NTRK; i++) {
        if (trk[i].seq_pos < (uint32_t)FS * 2u)
            trk[i].seq_pos = (uint32_t)(((uint64_t)trk[i].seq_pos * ratio + 2048u) >> 12);
        if (trk[i].seq_off)
            trk[i].seq_off = (uint32_t)(((uint64_t)trk[i].seq_off * ratio + 2048u) >> 12);
        if (trk[i].nd_late)
            trk[i].nd_late = (uint32_t)(((uint64_t)(trk[i].nd_late - 1u) * ratio + 2048u) >> 12) + 1u;
        if (trk[i].nd_early)
            trk[i].nd_early = (uint32_t)(((uint64_t)(trk[i].nd_early - 1u) * ratio + 2048u) >> 12) + 1u;
    }
    if (clk_pos < (uint32_t)FS * 2u)
        clk_pos = (uint32_t)(((uint64_t)clk_pos * ratio + 2048u) >> 12);
}

static __attribute__((noinline)) void midi_clock_transport(uint32_t status, uint32_t ms)
{
    if (status == 0xFAu) {
        midi_clock.pos = midi_clock.rendered = midi_clock.rem = 0;
        midi_clock.have_pulse = midi_clock.tempo_valid = 0;
        midi_clock.interval_ms = 0;
        midi_clock.start_ms = ms;
        midi_clock.stopped = 0;
        seq_start();
    } else if (status == 0xFBu) {
        midi_clock.pos = midi_clock.rendered;
        midi_clock.rem = 0;
        midi_clock.have_pulse = midi_clock.tempo_valid = 0;
        midi_clock.interval_ms = 0;
        midi_clock.start_ms = ms;
        midi_clock.stopped = 0;
        if (!song.playing)
            motion_begin();
        song.playing = 1;
    } else if (status == 0xFCu) {
        midi_clock.stopped = 1;
        seq_stop();
    }
}

static __attribute__((noinline)) void midi_clock_pulse(uint32_t ms)
{
    uint32_t q;
    if (ext_ss_off)
        midi_clock.stopped = 0;
    if (!midi_clock.tempo_valid) {
        midi_clock.tempo_valid = 1;
        midi_clock.tempo_ms = ms;
        midi_clock.tempo_n = 0;
    } else if (++midi_clock.tempo_n == 6u) {
        uint32_t dt = ms - midi_clock.tempo_ms;
        midi_clock.tempo_ms = ms;
        midi_clock.tempo_n = 0;
        if (dt >= 62u && dt <= 375u) {
            uint32_t old_beat = beat_samples(), new_beat = (uint32_t)FS * dt / 250u;
            if (song.playing && new_beat != old_beat)
                clock_rescale(old_beat, new_beat);
            midi_beat_samples = new_beat;
            song.g[G_BPM] = (int16_t)clamp((int32_t)((15000u + dt / 2u) / dt), 40, 240);
        }
    }
    midi_clock.seen = 1;
    if (song.playing || !midi_clock.stopped) {
        if (midi_clock.have_pulse) {
            uint32_t interval = ms - midi_clock.last_ms;
            if (interval >= 8u && interval <= 80u)
                midi_clock.interval_ms = interval;
            q = beat_samples() + midi_clock.rem;
            midi_clock.pos += q / 24u;
            midi_clock.rem = q % 24u;
        }
        midi_clock.have_pulse = 1;
    }
    midi_clock.pulse_samples = beat_samples() / 24u;
    if (!midi_clock.interval_ms)
        midi_clock.interval_ms = beat_samples() * 1000u / ((uint32_t)FS * 24u);
    midi_clock.interp_q8 = midi_clock.pulse_samples * 256u / midi_clock.interval_ms;
    midi_clock.last_ms = ms;
}

static uint32_t midi_clock_advance(uint32_t now)
{
    uint32_t target, elapsed, offset, n, extra = 0;
    if (!midi_clock.have_pulse)
        return 0;
    elapsed = now - midi_clock.last_ms;
    if (elapsed > midi_clock.interval_ms) {
        if (song.g[G_CLOCK] == CLK_AUTO && elapsed < AUTO_DROP_MS)
            extra = (elapsed - midi_clock.interval_ms) * (uint32_t)FS / 1000u;
        elapsed = midi_clock.interval_ms;
    }
    offset = elapsed * midi_clock.interp_q8 >> 8;
    if (offset >= midi_clock.pulse_samples)
        offset = midi_clock.pulse_samples - 1u;
    offset += extra;
    target = midi_clock.pos + offset;
    n = (int32_t)(target - midi_clock.rendered) > 0 ? target - midi_clock.rendered : 0u;
    if (n > (uint32_t)FS / 8u)
        n = (uint32_t)FS / 8u;
    midi_clock.rendered += n;
    return n;
}

static __attribute__((noinline)) void clock_lock(uint32_t src, uint32_t ms)
{
    midi_clock.lock = (uint8_t)src;
    midi_clock.pos = midi_clock.rendered = midi_clock.rem = 0;
    midi_clock.have_pulse = midi_clock.tempo_valid = midi_clock.tempo_n = 0;
    midi_clock.interval_ms = 0;
    midi_clock.start_ms = midi_clock.last_ms = ms;
    midi_clock.stopped = midi_clock.seen = 0;
    memset(midi_clock.det_n, 0, sizeof midi_clock.det_n);
    midi_beat_samples = 0;
    if (cin_left) {
        cin_left = 0;
        cin_flush = 0;
        memset(cin_n, 0, sizeof cin_n);
    }
}

static __attribute__((noinline)) void clock_unlock(void)
{
    uint32_t old_beat = beat_samples(), new_beat;
    midi_clock.lock = 0;
    midi_beat_samples = 0;
    new_beat = beat_samples();
    if (song.playing && new_beat != old_beat)
        clock_rescale(old_beat, new_beat);
    midi_clock.pos = midi_clock.rendered = midi_clock.rem = 0;
    midi_clock.have_pulse = midi_clock.tempo_valid = midi_clock.tempo_n = 0;
    midi_clock.interval_ms = 0;
    midi_clock.stopped = midi_clock.seen = 0;
    memset(midi_clock.det_n, 0, sizeof midi_clock.det_n);
}

static __attribute__((noinline)) void clock_auto(uint32_t src, uint32_t status, uint32_t ms)
{
    uint32_t d;
    if (src > 2u)
        return;
    if (midi_clock.lock) {
        if (src != midi_clock.lock)
            return;
        if (status == 0xF8u) {
            uint32_t gap = midi_clock.have_pulse && (int32_t)(ms - midi_clock.last_ms) > (int32_t)AUTO_MAX_MS;
            midi_clock_pulse(ms);
            if (gap)
                midi_clock.pos = midi_clock.rendered;
        } else
            midi_clock_transport(status, ms);
        return;
    }
    if (status == 0xFAu || status == 0xFBu) {
        clock_lock(src, ms);
        midi_clock_transport(status, ms);
        return;
    }
    if (status != 0xF8u)
        return;
    d = ms - midi_clock.det_last[src];
    if (midi_clock.det_n[src] && d >= AUTO_MIN_MS && d <= AUTO_MAX_MS)
        midi_clock.det_n[src]++;
    else {
        midi_clock.det_n[src] = 1;
        midi_clock.det_t0[src] = ms;
    }
    midi_clock.det_last[src] = ms;
    if (midi_clock.det_n[src] >= AUTO_LOCK_N && ms - midi_clock.det_t0[src] <= AUTO_LOCK_MS) {
        clock_lock(src, ms);
        midi_clock_pulse(ms);
    }
}

static __attribute__((noinline)) void clock_choice(uint32_t mode)
{
    uint32_t was = midi_clock.mode == CLK_AUTO ? midi_clock.lock : midi_clock.mode < CLK_AUTO ? midi_clock.mode : 0u, now;
    if (mode == CLK_AUTO)
        now = was && midi_clock.seen && (int32_t)(fm1_ms - midi_clock.last_ms) < (int32_t)AUTO_DROP_MS ? was : 0u;
    else
        now = mode < CLK_AUTO ? mode : 0u;
    if (now != was) {
        seq_stop();
        memset(&midi_clock, 0, sizeof midi_clock);
        midi_beat_samples = 0;
    }
    midi_clock.mode = (uint8_t)mode;
    midi_clock.lock = (uint8_t)(mode == CLK_AUTO ? now : 0u);
    memset(midi_clock.det_n, 0, sizeof midi_clock.det_n);
}

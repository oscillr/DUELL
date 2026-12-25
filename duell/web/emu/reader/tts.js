// SPDX-License-Identifier: MIT

export const SPEAK_MAX = 1000;
export function clean(text) {
    return String(text).replace(/[\u0000-\u001f\u007f-\u009f]+/g, ' ').slice(0, SPEAK_MAX);
}

export async function createTTS(baseUrl = new URL('./', import.meta.url).href) {
    const base = new URL(baseUrl, location.href).href.replace(/\/?$/, '/');
    const worker = new Worker(new URL('tts_worker.js', base));
    const sampleRate = await new Promise((resolve, reject) => {
        worker.onmessage = (e) => e.data.type === 'ready' ? resolve(e.data.sampleRate) : reject(new Error(e.data.message));
        worker.onerror = (e) => reject(new Error(e.message || 'tts worker failed to load'));
        worker.postMessage({ type: 'init', base });
    });

    let ctx = null;
    let queue = [];
    let current = null;
    let nextId = 1;

    function unlock() {
        if (!ctx) {
            const AC = window.AudioContext || window.webkitAudioContext;
            ctx = new AC();
            const s = ctx.createBufferSource();
            s.buffer = ctx.createBuffer(1, 1, ctx.sampleRate);
            s.connect(ctx.destination);
            s.start();
            ctx.onstatechange = pump;
        }
        if (ctx.state !== 'running') ctx.resume().then(pump, () => {});
    }

    function finish(item) { if (item.done) { item.done(); item.done = null; } }

    function pump() {
        if (current || !queue.length || !ctx || ctx.state !== 'running') return;
        const item = queue[0];
        if (!item.pcm) return;
        queue.shift();
        if (!item.pcm.length) { finish(item); pump(); return; }
        const buf = ctx.createBuffer(1, item.pcm.length, sampleRate);
        const f = buf.getChannelData(0);
        for (let i = 0; i < f.length; i++) f[i] = item.pcm[i] / 32768;
        const src = ctx.createBufferSource();
        const gain = ctx.createGain();
        src.buffer = buf;
        gain.gain.value = item.volume;
        src.connect(gain).connect(ctx.destination);
        src.onended = () => {
            if (current && current.src === src) { current = null; finish(item); pump(); }
        };
        current = { item, src, gain };
        src.start();
    }

    function stop() {
        for (const item of queue) finish(item);
        queue = [];
        if (current) {
            const { item, src, gain } = current;
            current = null;
            src.onended = null;
            const t = ctx.currentTime;
            gain.gain.setTargetAtTime(0, t, 0.005);
            src.stop(t + 0.03);
            finish(item);
        }
    }

    worker.onmessage = (e) => {
        const m = e.data;
        if (m.type !== 'pcm') return;
        const item = queue.find((q) => q.id === m.id);
        if (!item) return;
        item.pcm = m.pcm;
        pump();
    };

    function speak(text, { rate = 230, pitch = 50, interrupt = true, volume = 1 } = {}) {
        text = clean(text);
        if (interrupt) stop();
        unlock();
        return new Promise((done) => {
            const id = nextId++;
            queue.push({ id, pcm: null, volume, done });
            worker.postMessage({ type: 'speak', id, text, rate, pitch });
        });
    }

    return {
        speak,
        stop,
        unlock,
        sampleRate,
        get speaking() { return !!current || queue.length > 0; },
    };
}

// SPDX-License-Identifier: GPL-3.0-only
export async function sysexGranted(nav = globalThis.navigator) {
  try { return (await nav.permissions.query({ name: "midi", sysex: true })).state === "granted"; } catch { return false; }
}
export const HINT = "Press Connect once: the browser asks to allow MIDI with SysEx. After that this page connects by itself.";
const isUnit = (p) => /felucca|duell|lrry/i.test(p?.name || "");
export function watchUnit(access, { wanted, go, delay = 600, timer = setTimeout, clear = clearTimeout }) {
  const before = access.onstatechange;
  let tm = null;
  access.onstatechange = (e) => {
    before?.(e);
    if (e?.port?.state !== "connected" || !isUnit(e.port) || !wanted()) return;
    clear(tm);
    tm = timer(() => { if (wanted()) go(); }, delay);
  };
}

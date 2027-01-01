// SPDX-License-Identifier: GPL-3.0-only
import { whoAnswers, Updater } from "../fm1ota.js";
import { SMART, detectUnit } from "../installer_state.js";
export async function sysexGranted(nav = globalThis.navigator) {
  try { return (await nav.permissions.query({ name: "midi", sysex: true })).state === "granted"; } catch { return false; }
}
export const HINT = "Press Connect once: the browser asks to allow MIDI with SysEx. After that this page connects by itself.";
// The unit that runs DUELL, found by its answer to INFO and not by the name of its ports. No DUELL: { unit } says
// what was found instead (detectUnit).
export async function findUnit(access) {
  let other = null;
  const version = (d) => {
    if (d[1] !== 0x7D || d[2] !== 0x46 || d[3] !== 0x4C || d[4] !== 1) return null;
    const z = d.indexOf(0, 5);
    return z < 0 ? null : String.fromCharCode(...d.slice(5, z));
  };
  const r = await whoAnswers(access, [0xF0, 0x7D, 0x46, 0x4C, 1, 0xF7], (d) => { const v = version(d); return v && { v }; },
    { tries: 1, ms: 1500, accept: ({ v }) => { if (detectUnit(v).kind === "duell") return true; other ||= v; return false; } });
  if (r) return { input: r.input, output: r.output, unit: detectUnit(r.value.v) };
  const dev = await new Updater(access).find();
  dev?.link.close();
  return { unit: detectUnit(other, dev?.id.model) };
}
// what the editor and the backup page say when the connected unit does not run DUELL; null: nothing is connected (each page has its own words)
export const notDuell = ({ kind, unit }) => kind === "other" ? SMART.detected.notDuell(unit) : kind === "update" ? SMART.detected.unfinished(unit) : null;
export function watchUnit(access, { wanted, go, delay = 600, timer = setTimeout, clear = clearTimeout }) {
  const before = access.onstatechange;
  let tm = null;
  const here = new Set([...(access.inputs?.values() ?? []), ...(access.outputs?.values() ?? [])].filter((p) => p.state !== "disconnected").map((p) => p.id));
  access.onstatechange = (e) => {
    before?.(e);
    const p = e?.port;
    if (!p) return;
    if (p.state !== "connected") { here.delete(p.id); return; }
    if (here.has(p.id)) return;
    here.add(p.id);
    if (!wanted()) return;
    clear(tm);
    tm = timer(() => { if (wanted()) go(); }, delay);
  };
}

// SPDX-License-Identifier: GPL-3.0-only
import { parseInfo, readArchive, captureBackup, listUnit, planRestore, runRestore, verifyRestore } from "./duellbackup.js";

export const BANK_GROUPS = ["patches", "multis", "patterns"];
export function readBankList(list) {
  if (!Array.isArray(list)) return [];
  return list.filter((b) => b && typeof b.name === "string" && /^[ -~]{1,32}$/.test(b.name) && typeof b.file === "string" && /^[A-Za-z0-9][\w.-]*\.json$/.test(b.file))
    .map((b) => ({ name: b.name, file: b.file }));
}
export async function bankList(base) {
  try { const r = await fetch(base + "banks.json", { cache: "no-store" }); return r.ok ? readBankList(await r.json()) : []; } catch { return []; }
}
export async function fetchBank(base, bank) {
  const r = await fetch(base + bank.file, { cache: "no-store" });
  if (!r.ok) throw new Error(`The ${bank.name} file could not be read.`);
  return readArchive(await r.text());
}
export async function loadBank(request, archive, name, { safety = true, onStatus = () => {}, onProgress = () => {} } = {}) {
  let before = null;
  try {
    const info = parseInfo(await request([1, []], { timeout: 2000 }));
    const plan = planRestore(archive, await listUnit(request, info.caps), info.caps, new Set(BANK_GROUPS));
    if (plan.excluded.length) return { ok: false, safety: null, text: `${name} was not loaded: ${plan.excluded[0].reason}.` };
    if (safety) { onStatus("Saving a safety backup of the unit first .."); before = await captureBackup(request, info); }
    onStatus(`Loading ${name} ..`);
    const r = await runRestore(request, plan, onProgress);
    if (r.failed) return { ok: false, safety: before, text: `${name} is only partly on the unit (${r.failed.message}). Load it again.` };
    onStatus("Checking what was written ..");
    const v = await verifyRestore(request, plan);
    return v.differ.length ? { ok: false, safety: before, text: `${name} was written, but the check found a difference. Load it again.` }
                           : { ok: true, safety: before, text: `${name} is on the unit.` };
  } catch (e) { return { ok: false, safety: before, text: `${name} was not loaded (${e.message}).` }; }
}

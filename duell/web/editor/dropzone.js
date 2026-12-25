// SPDX-License-Identifier: GPL-3.0-only
export const SLOT_TYPE = "application/x-duell-slot";

export const dragTypes = (e) => [...(e.dataTransfer?.types || [])];
export const hasFiles = (e) => dragTypes(e).includes("Files");
export const hasSlot = (e) => dragTypes(e).includes(SLOT_TYPE);
export const slotOf = (e) => { const v = e.dataTransfer?.getData(SLOT_TYPE); return v === "" || v == null ? null : +v; };
export const filesOf = (e) => [...(e.dataTransfer?.files || [])];
export async function readBytes(file) { return new Uint8Array(await file.arrayBuffer()); }

export function dropZone(el, { accept = hasFiles, onDrop, onState = () => {} }) {
  let depth = 0;
  const on = (e) => { depth++; if (accept(e)) { el.classList.add("dropping"); onState(true); } };
  const over = (e) => { if (accept(e)) { e.preventDefault(); e.dataTransfer.dropEffect = hasSlot(e) && !hasFiles(e) ? "copy" : "copy"; } };
  const off = () => { depth = Math.max(0, depth - 1); if (!depth) { el.classList.remove("dropping"); onState(false); } };
  const reset = () => { depth = 0; el.classList.remove("dropping"); onState(false); };
  const drop = (e) => { if (!accept(e)) return; e.preventDefault(); e.stopPropagation(); onDrop(e); };
  el.addEventListener("dragenter", on); el.addEventListener("dragover", over); el.addEventListener("dragleave", off); el.addEventListener("drop", reset, true); el.addEventListener("drop", drop);
  el.addEventListener("dragend", reset, true);
  return () => { el.removeEventListener("dragenter", on); el.removeEventListener("dragover", over); el.removeEventListener("dragleave", off); el.removeEventListener("drop", reset, true); el.removeEventListener("drop", drop); el.removeEventListener("dragend", reset, true); };
}
export function guardPage(say) {
  const stop = (e) => { if (hasFiles(e)) e.preventDefault(); };
  window.addEventListener("dragover", stop);
  window.addEventListener("drop", (e) => { if (hasFiles(e) && !e.defaultPrevented) { e.preventDefault(); say?.("Drop a patch file, a DX7 .syx file or a WAV on the PATCHES or WAVETABLES tab, or on a part to load it there.", "warn"); } });
  let depth = 0;
  window.addEventListener("dragenter", (e) => { if (hasFiles(e) && depth++ === 0) document.body.classList.add("dragfiles"); });
  const leave = () => { depth = Math.max(0, depth - 1); if (!depth) document.body.classList.remove("dragfiles"); };
  window.addEventListener("dragleave", leave);
  window.addEventListener("drop", () => { depth = 0; document.body.classList.remove("dragfiles"); }, true);
  window.addEventListener("dragend", () => { depth = 0; document.body.classList.remove("dragfiles"); });
}

export function saveText(app, name, text, type = "application/json") {
  (app.downloads ||= []).push({ name, text });
  try {
    const url = URL.createObjectURL(new Blob([text], { type })), a = document.createElement("a");
    a.href = url; a.download = name; a.style.display = "none"; document.body.append(a); a.click();
    setTimeout(() => { a.remove(); URL.revokeObjectURL(url); }, 2000);
  } catch {   }
}

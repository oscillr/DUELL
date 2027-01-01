// SPDX-License-Identifier: GPL-3.0-only
export const ACTIONS = ["backup", "install", "return"];

export const BANNERS = {
  backup:  { kind: "backup",  text: "BACKING UP: do not unplug or close this page until it says DONE. Nothing is written to the FM-1." },
  install: { kind: "install", text: "INSTALLING DUELL: do not unplug or close this page until it says DONE." },
  return:  { kind: "return",  text: "RETURNING TO THE OFFICIAL FIRMWARE: do not unplug or close this page until it says DONE." },
};
const NAMES = { backup: "the backup", install: "the DUELL install", return: "the return to the official firmware" };

export const ERASE = {
  status: "Erasing your data ...",
  done: "Done. Your saved data was erased. The unit starts as new.",
  lockNote: "Locked: the install is running.",
};
export function eraseOutcome(rc, err = null) {
  if (rc === 0) return { erased: true, bad: false, text: ERASE.done };
  const why = rc === 3 ? "The unit was playing." : rc === 1 ? "The unit refused the request." : rc === 4 ? "The unit could not write its memory." :
    err ? "The unit could not be reached." : "The unit did not confirm.";
  return { erased: false, bad: true,
    text: `The install itself succeeded, but your saved data was NOT erased (${why}) and is still on the unit. ` +
          "To start from scratch, use MENU > SYSTEM > ERASE DATA on the unit." };
}

export const SMART = {
  detected: { duell: (v) => `Detected: DUELL ${v} running`,
    other: (u) => `${u} found. It runs another firmware and is ready for DUELL.`,
    update: (u) => `${u} found in update mode. Press Install to finish the update.`,
    missing: "No FM-1 or SMK-37 found. Check the cable, close other programs that use MIDI, and check again.",
    notDuell: (u) => `${u} found, but it does not run DUELL. Install DUELL first.`,
    unfinished: (u) => `${u} found in update mode. Finish the update on the install page.`,
    none: "Not checked yet. Connect the FM-1 and press \"Check the unit\"." },
  checking: "Checking the unit ...",
};
export function detectUnit(info, model = null) {
  const m = typeof info === "string" ? /^(?:FELUCCA )?DUELL (\d+\.\d+(?:\.\d+)?(?:-test\d+)?)(?!\S)/.exec(info.trim()) : null;
  if (m) return { kind: "duell", version: m[1] };
  if (!info && !model) return { kind: "missing" };
  const unit = /^(ota-)?(SMK-37|MKE-P37)/i.test(model || "") ? "SMK-37" : "FM-1";
  return { kind: /^ota-/i.test(model || "") ? "update" : "other", unit };
}
// "Choose your sounds": "duell" (DUELL's own), "keep" (the user's own) or a library's name. Until the user picks, a unit that runs
// DUELL keeps its sounds; ranDuell: it ran DUELL before its update stopped half way.
export const KEEP = { value: "keep", name: "Keep my own sounds", text: "Updates DUELL. Your patches, multis, patterns and settings stay." };
export function soundsDecision({ detected = null, touched = false, current = "duell", ranDuell = false } = {}) {
  const kind = detected ? detected.kind : null, isDuell = kind === "duell" || (kind === "update" && ranDuell);
  const choice = touched ? current : isDuell ? "keep" : "duell";
  const erase = choice !== "keep" && (choice === "duell" || !isDuell);
  const line = !detected ? SMART.detected.none : kind === "duell" ? SMART.detected.duell(detected.version)
    : kind === "missing" ? SMART.detected.missing : SMART.detected[kind](detected.unit);
  const note = choice === "keep" ? "Nothing you saved is erased."
    : erase ? "Erases your patches, multis, patterns and settings." : "Replaces your patches, multis and patterns. Your settings stay.";
  return { choice, erase, line, note };
}

export function uiState(s) {
  const busy = s.busy || null;
  const wants = {
    backup: s.ready,
    install: s.ready && s.hasImage,
    return: s.ready && s.hasStock,
  };
  const buttons = {};
  for (const a of ACTIONS) {
    let note = "";
    if (busy && busy !== a) note = `Locked: ${NAMES[busy]} is running. Wait until it says DONE.`;
    else if (busy === a) note = "Running. Do not unplug.";
    buttons[a] = { enabled: !busy && !!wants[a], note };
  }
  return {
    banner: busy ? BANNERS[busy] : null,
    buttons,
    bars: { backup: busy === "backup", install: busy === "install", return: busy === "return" },
    inputsLocked: !!busy,
    sounds: { disabled: !!busy, note: busy ? ERASE.lockNote : "" },
    confirmUnload: !!busy,
  };
}

export const SWITCH_OFF_ON = "Switch the unit off and on once.";
export const TEXT = {
  writing: { install: "Writing DUELL. Do not unplug", return: "Writing official firmware. Do not unplug" },
  done: {
    install: "Done. Switch the unit off and on once.",
    return: "Done. The official firmware is back. Switch the unit off and on.",
  },
};

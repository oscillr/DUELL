// SPDX-License-Identifier: GPL-3.0-only
import { h } from "./ui_util.js";
import { valueText, isEnum, enumOrder, isBipolar, bipolarZero } from "./layout.js";

export function valueFromText(d, text) {
  const n = parseFloat(String(text).replace(",", ".").replace(/[^\d.+-]/g, ""));
  if (!Number.isFinite(n) || d.names) return null;
  let best = null, bd = Infinity, numeric = 0;
  for (let v = d.min; v <= d.max; v++) {
    const t = valueText(d, v), s = d.texts ? String(t.val).replace(/^x| (Hz|kHz|dB)$/g, "") : String(t.val), m = /^[+-]?\d+(\.\d+)?$/.test(s.trim()) ? parseFloat(s) : NaN;
    if (!Number.isFinite(m)) continue;
    numeric++;
    const e = Math.abs(m - n); if (e < bd) { bd = e; best = v; }
  }
  if (numeric >= (d.max - d.min + 1) * 0.5) return best;
  return Math.min(d.max, Math.max(d.min, Math.round(n)));
}

export class Cell {
  constructor(src, opt = {}) {
    this.src = src; this.desc = null; this.opt = opt;
    this.el = h("div", { class: "cell" + (opt.bare ? " bare" : "") });
  }
  build(d) {
    this.desc = d; this.extra = null;
    const km = this.opt.knob && !this.opt.bare ? h("span", { class: "km", text: String(this.opt.knob), title: `Knob ${this.opt.knob} of the unit's page` }) : null;
    const label = h("span", { class: "lab", ondblclick: () => !this.disabled && this.src.set(d.def) }, km, this.opt.bare ? "" : d.label);
    this.labEl = label;
    this.valEl = h("span", { class: "val", tabindex: "0", role: "button", onclick: () => this.typeValue(), onkeydown: (e) => { if (e.key === "Enter") this.typeValue(); } }); this.unitEl = h("span", { class: "unit" });
    const right = h("span", { class: "right" }, this.valEl, this.unitEl);
    const top = h("div", { class: "top" }, label, right);
    this.input = null; this.btns = null; this.groupEls = null;
    let ctl;
    if (isEnum(d) && !this.src.groups && d.names.length <= 3 && enumOrder(d).reduce((n, v) => n + d.names[v - d.min].length, 0) <= 12) {
      this.btns = enumOrder(d).map((v) => h("button", { class: "seg", type: "button", text: d.names[v - d.min], onclick: () => this.src.set(v) }));
      ctl = h("div", { class: "segs", role: "group", "aria-label": d.label }, this.btns);
      this.btnVals = enumOrder(d);
    } else if (isEnum(d)) {
      const opt = (v) => h("option", { value: v, text: this.src.optLabel ? this.src.optLabel(v) : d.names[v - d.min] });
      const vals = enumOrder(d);
      if (this.src.groups) {
        const seen = new Set(), kids = [];
        this.groupEls = [];
        for (const [head, vs] of this.src.groups) {
          const os = vs.filter((v) => vals.includes(v)).map((v) => { seen.add(v); return opt(v); });
          if (!head) kids.push(...os);
          else { const g = h("optgroup", { label: head }, os); this.groupEls.push(g); kids.push(g); }
        }
        kids.push(...vals.filter((v) => !seen.has(v)).map(opt));
        this.input = h("select", { "aria-label": d.label, onchange: (e) => this.src.set(+e.target.value) }, kids);
      } else this.input = h("select", { "aria-label": d.label, onchange: (e) => this.src.set(+e.target.value) }, vals.map(opt));
      ctl = this.input;
    } else {
      this.input = h("input", { type: "range", min: d.min, max: d.max, step: 1, "aria-label": d.label, oninput: (e) => this.src.set(+e.target.value) });
      this.fill = h("div", { class: "fill" });
      this.bipolar = isBipolar(d);
      ctl = h("div", { class: "slider" + (this.bipolar ? " bipolar" : "") }, h("div", { class: "track" }, this.fill), this.input);
    }
    this.isEnum = isEnum(d);
    this.el.replaceChildren(top, ctl);
  }
  typeValue() {
    const d = this.desc; if (!d || this.disabled || this.isEnum || this.editing) return;
    const was = this.src.value(), shown = this.valEl.textContent;
    const inp = h("input", { type: "text", class: "valin", inputmode: "decimal", "aria-label": `${d.label}: type a value`, value: shown.replace(/[^\d.,+-]/g, "") || String(was) });
    this.editing = true; this.valEl.textContent = ""; this.valEl.append(inp); inp.focus(); inp.select();
    let done = false;
    const end = (commit) => {
      if (done) return; done = true; this.editing = false;
      if (commit) { const v = valueFromText(d, inp.value); if (v != null && v !== was) this.src.set(v); }
      inp.remove(); this.refresh();
    };
    inp.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); end(true); } else if (e.key === "Escape") { e.preventDefault(); end(false); } e.stopPropagation(); });
    inp.addEventListener("blur", () => end(true));
  }
  refresh() {
    const d = this.src.desc();
    if (d !== this.desc) this.build(d);
    const v = this.src.value(), t = valueText(d, v), why = this.src.inert();
    const sel = this.input?.tagName === "SELECT" ? this.input : null;
    if (this.src.optLabel && sel) {
      t.val = this.src.optLabel(v);
      for (const o of sel.options) o.textContent = this.src.optLabel(+o.value);
    }
    if (this.src.optDisabled && sel) for (const o of sel.options) o.disabled = +o.value !== v && !!this.src.optDisabled(+o.value);
    if (this.src.optHidden && sel) for (const o of sel.options) { const hd = +o.value !== v && !!this.src.optHidden(+o.value); o.hidden = hd; o.disabled = hd || o.disabled; }
    if (this.groupEls) for (const g of this.groupEls) g.hidden = ![...g.children].some((o) => !o.hidden);
    if (!this.editing) { this.valEl.textContent = this.isEnum ? "" : t.val; this.unitEl.textContent = this.isEnum ? "" : t.unit; }
    if (this.input && document.activeElement !== this.input) this.input.value = v;
    if (this.fill) {
      const span = d.max - d.min || 1, z = this.bipolar ? bipolarZero(d) : d.min, a = Math.min(v, z), b = Math.max(v, z);
      this.fill.style.left = `${(a - d.min) / span * 100}%`;
      this.fill.style.width = `${(b - a) / span * 100}%`;
    }
    if (sel && !enumOrder(d).includes(v)) {
      if (!this.extra) { this.extra = h("option", { value: v, text: t.val }); sel.append(this.extra); }
      this.extra.value = v; this.extra.textContent = t.val; sel.value = v;
    }
    this.btns?.forEach((b, i) => { b.classList.toggle("on", this.btnVals[i] === v); b.setAttribute("aria-pressed", this.btnVals[i] === v); });
    const soft = !!this.opt.soft;
    this.disabled = !!why && !soft;
    this.el.classList.toggle("gone", this.disabled);
    this.el.hidden = this.disabled;
    this.why = this.disabled ? (this.src.whyText ? this.src.whyText(why) : why) : "";
    const tip = this.src.tip?.(d) || "";
    this.el.title = this.disabled ? "" : why ? `${d.label}: this destination does nothing now (${this.src.whyText ? this.src.whyText(why) : why})` : `${d.label}${tip ? ": " + tip : ""}\nDouble-click the name: back to the default value.`;
    if (this.input) this.input.disabled = this.disabled;
    this.btns?.forEach((b) => { b.disabled = this.disabled; });
  }
}

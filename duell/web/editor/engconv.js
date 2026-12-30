import { L, ID, X, XW_BASE, NMSLOT, mxRef, AN } from "./layout.js";
import { storeDefault } from "./patchrecord.js";

const RETIRED = [5, 115, 116, 117, 118];
const OLD = { ANALOG: 0, TRIO: 6 }, P_E0 = ID.P_E0 ?? L.P_E0;
const W = { SAW: 0, SQR: 1, TRI: 2, SIN: 3, PLS: AN.PULSE, FOLD: AN.FOLD, ST: 6, PS: AN.PULSE_SAW, NOI: AN.NOISE };
const AO = { SAW: 0, SQR: 1, TRI: 2, SIN: 3, PWM: 4, SYNC: 5, SUB: 6, FOLD: 7 };
const TRIO_SET = [
  ["SAW", "SAW", "SAW", 0, 43, 43, 43], ["PLS", "PLS", "PLS", 0, 43, 43, 43], ["PLS", "PLS", "TRI", 0, 43, 43, 54], ["SAW", "SAW", "TRI", 0, 43, 43, 54],
  ["TRI", "TRI", "TRI", 0, 50, 50, 50], ["ST", "ST", "TRI", 0, 54, 54, 43], ["PS", "PS", "TRI", 0, 54, 54, 43], ["PLS", "PLS", "NOI", 0, 58, 0, 43],
  ["NOI", "SAW", "SAW", 0, 93, 0, 0], ["SAW", "SAW", "SAW", 1, 39, 78, 0], ["PLS", "PLS", "SAW", 1, 39, 78, 0], ["SAW", "SAW", "TRI", 1, 31, 58, 43],
  ["TRI", "TRI", "TRI", 2, 93, 0, 0], ["TRI", "TRI", "TRI", 2, 66, 0, 47], ["TRI", "SAW", "TRI", 3, 66, 58, 0], ["TRI", "PLS", "TRI", 3, 66, 58, 0],
];
const SUB_CURVE = [0, 388, 1176, 2250, 3566, 5096, 6822, 8730, 10809, 13051, 15447, 17992, 20680, 23505, 26464, 29553, 32768, 32768];
const t = Math.trunc, clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const div = (a, n, d) => { a *= n; return t((a < 0 ? a - t(d / 2) : a + t(d / 2)) / d); };
function noise(o, v) {
  const m = o[2] < 64 ? o[2] : 127 - o[2]; let f = 100, best = 0, bd = Infinity;
  if (o[6]) f = o[0] === AO.SQR || o[0] === AO.PWM ? 40 + t(m * 28 / 63) + t((t(m * 105 / 63) - 37) * o[6] / 127) : 78 + t(m * 10 / 63) + t((20 + t(m * 45 / 63)) * o[6] / 127);
  v = t(v * Math.max(4, f) / 50);
  for (let l = 0; l < 128; l++) {
    const x = l + (l >> 6), i = x >> 3, d = Math.abs(SUB_CURVE[i] + (((SUB_CURVE[i + 1] - SUB_CURVE[i]) * (x & 7)) >> 3) - v * 100);
    if (d < bd) { bd = d; best = l; }
  }
  return best;
}
function route(trio, o, d, a) {
  const M = L.MD, k = d - M.E1; let x = a;
  if (k < 0 || k > 7) return [d, a];
  if (trio) { d = [1, 2, 3, 7].includes(k) ? d : 0; if (k === 3) x = div(x, 50, 127); }
  else if (k === 1) { const s = o[0] === AO.SYNC; d = s ? M.SHP : M.E1 + 3; x = s ? x * 2 : x; }
  else if (k === 2) { d = M.OSCMIX; x = div(x, o[0] === AO.SQR || o[0] === AO.PWM ? 2 : o[0] === AO.SUB ? 3 : 4, 4); }
  else if (k === 3) { const v = clamp(o[3] + div(x, 127, 64), 0, 127); d = M.NLEVEL; x = x ? div(noise(o, v) - noise(o, o[3]), 64, 127) : 0; }
  else if (k === 4) { d = M.E1 + 7; x = div(x, 1, 2); }
  else if (k === 6) d = M.ODRIVE;
  else if (k !== 5) d = 0;
  return [d, clamp(x, -64, 63)];
}
export function currentSound(r) {
  if (r.old) { r = { ...r, values: r.values.slice() }; for (const i of RETIRED) r.values[i] = storeDefault(r.engine, i); }
  if (!r.old || (r.engine !== OLD.ANALOG && r.engine !== OLD.TRIO)) return { engine: r.engine, values: r.values, xv: r.xv };
  const trio = r.engine === OLD.TRIO, p = r.values.slice(), x = r.xv.slice(), o = p.slice(P_E0, P_E0 + 8), w = o[0], e = (k, v) => { p[P_E0 + k] = v; };
  if (trio) {
    const s = TRIO_SET[w & 15];
    [0, 1, 2].forEach((i) => { x[X.X_OW1 + i] = W[s[i]]; }); x[X.X_OSYNC] = s[3];
    e(0, s[4]); e(4, s[5]); e(6, s[6]); e(5, storeDefault(OLD.ANALOG, P_E0 + 5)); x[X.X_ODRV] = 0;
  } else {
    const [w1, w2] = [["SAW", "SAW"], ["SQR", "SQR"], ["TRI", "TRI"], ["SIN", "SIN"], ["PLS", "PLS"], ["SAW", "SAW"], ["SAW", "SQR"], ["FOLD", "FOLD"]][w & 7], m = clamp(o[2], 0, 127);
    const half = w === AO.SQR || w === AO.PWM;
    x[X.X_OW1] = W[w1]; x[X.X_OW2] = W[w2]; x[X.X_OW3] = W.SAW; x[X.X_OSYNC] = w === AO.SYNC ? AN.SYNC : 0;
    e(0, half ? (128 - m) >> 1 : 127 - m); e(4, half || w === AO.SUB ? (m + 1) >> 1 : m); e(6, 0);
    e(1, w === AO.SYNC ? (o[1] * 3) >> 4 : w === AO.SUB ? -12 : 0); e(2, storeDefault(OLD.ANALOG, P_E0 + 2));
    e(3, w === AO.SYNC ? (((o[1] * 3) & 15) * 100 + 8) >> 4 : o[1]); e(7, 64 + (o[4] >> 1));
    x[X.X_ODRV] = o[6]; x[X.X_NLVL] = noise(o, o[3]); x[X.X_NCOL] = 0;
  }
  const deaf = trio && [9, 11, 14].includes(w), pwm = !trio && w === AO.PWM, get = (i) => (i >= XW_BASE ? x[i - XW_BASE] : p[i]), put = (i, v) => { if (i >= XW_BASE) x[i - XW_BASE] = v; else p[i] = v; };
  const slots = [];
  for (let k = 0; k < 8; k++) {
    const at = mxRef(k), src = p[at]; let [d, a] = route(trio, o, p[at + 1], p[at + 2]);
    if (d === L.MD.SHP && pwm) a = div(a, 1, 4);
    if (d === L.MD.SHP && deaf) d = 0;
    if (d === 0) { if (!src) slots.push([0, 0, 0]); } else slots.push([src, d, a]);
  }
  for (let k = 0; k < NMSLOT && k < 8; k++) (slots[k] ?? [0, 0, 0]).forEach((v, i) => put(mxRef(k) + i, v));
  for (const i of [ID.P_ED_SHP, ID.P_LD_SHP, ID.P_E2SHP, ID.P_L2SHP]) if (i != null) put(i, pwm ? div(get(i), 1, 4) : deaf ? 0 : get(i));
  return { engine: OLD.ANALOG, values: p, xv: x };
}

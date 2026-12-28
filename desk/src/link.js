"use strict";
/* What the SMK-37 sends over USB (MIDI.md) turned into what the hands do: [name, a, b] for the program in the page.
 * Playing: the hands on channels 14 and 13. Controller mode (BT): the same on channels 1 and 10, where OCTAVE has moved
 * the keys and the knobs send positions. The notes of the music itself are left out: the page makes its own. */
class Link {
  constructor() { this.mode = 0; this.oct = 0; this.pos = Array(8).fill(64); this.held = new Map(); this.bend = 8192; }
  reset() { this.mode = 0; this.oct = 0; this.pos.fill(64); this.held.clear(); }
  static pad(note) { return note >= 44 ? note - 44 : note - 28; }                 /* 44..51 the top row, 36..43 the bottom one */
  read(m) {
    const st = m[0] & 0xf0, ch = (m[0] & 15) + 1, a = m[1], b = m[2], ctl = this.mode === 1, K = ctl ? 1 : 14, P = ctl ? 10 : 13;
    if (st === 0xb0 && ch === 14 && a === 3) { if (b > 1 || b === this.mode) return []; this.reset(); this.mode = b; return [["desk_all_off"]]; }
    if (st === 0x90 || st === 0x80) {
      const vel = st === 0x90 ? b : 0;
      if (ch === P && a >= 36 && a <= 51) return [["desk_pad", Link.pad(a), vel]];
      if (ch !== K) return [];
      const id = vel ? a - 48 - 12 * this.oct : this.held.get(a) ?? a - 48 - 12 * this.oct;      /* let go where it went down */
      if (vel) this.held.set(a, id); else this.held.delete(a);
      return id >= 0 && id < 37 ? [["desk_key", id, vel]] : [];
    }
    if (st === 0xa0 && ch === P && a >= 36 && a <= 51) return [["desk_press", Link.pad(a), b]];
    if (ch !== K) return [];
    if (st === 0xe0) return [["desk_bend", (a | b << 7) - 8192]];
    if (st !== 0xb0) return [];
    if (a === 1) return [["desk_mod", b]];
    if (a === 64) return [["desk_pedal", b >= 64 ? 1 : 0]];
    if (a >= 20 && a <= 27) {
      const i = a - 20; if (!ctl) return b === 64 ? [] : [["desk_knob", i, b - 64]];
      const d = b - this.pos[i] || (b === 127 ? 1 : b === 0 ? -1 : 0); this.pos[i] = b;
      return d ? [["desk_knob", i, Math.sign(d) * Math.max(1, Math.round(Math.abs(d) / (Math.abs(d) >= 3 ? 3 : 1)))]] : [];
    }
    if (a >= 28 && a <= 31) return [["desk_fader", a - 28, b]];
    if (a >= 102 && a <= 119) {
      const i = a - 102;
      if (ctl && b) this.oct = Math.max(-3, Math.min(3, this.oct + (i === 5) - (i === 4)));
      return i === 11 ? [] : [["web_smk_button", i, b ? 1 : 0]];                 /* (BT: the page has no use for it) */
    }
    return [];
  }
}
/* A keyboard without Coral37: an SMK-37 with the firmware it came with, or any other. It sends plain notes and
 * controllers, and nobody has published which ones its pads, knobs and faders use. So the player shows them once:
 * learn("pad" | "knob" | "fader"), then each one in turn. map: "9:36" (a note) or "0:c74" (a controller) to [kind, n, way] */
class Plain {
  constructor(map) { this.map = map || {}; this.asks = null; this.reset(); }
  reset() { this.oct = 0; this.held = new Map(); this.last = {}; this.pad = -1; }
  learn(kind, n) { for (const k in this.map) if (this.map[k][0] === kind) delete this.map[k]; this.asks = kind && { kind, n, got: 0 }; }
  /* a knob says where it stands (0 to 127), or how far it went: 1 and 127, or 65 and 63. The same number twice, not at an end, is a way */
  turn(k, m, v) {
    const was = this.last[k]; this.last[k] = v;
    if (v === was && v > 0 && v < 127) m[2] = v > 40 && v < 90 ? 64 : 1;
    if (m[2] === 64) return v - 64;
    if (m[2] === 1) return v < 64 ? v : v - 128;
    if (was === undefined) return 0;
    const d = v - was || (v === 127 ? 1 : v === 0 ? -1 : 0); return Math.sign(d) * Math.max(1, Math.round(Math.abs(d) / (Math.abs(d) >= 3 ? 3 : 1)));
  }
  read(m) {
    const st = m[0] & 0xf0, ch = m[0] & 15, a = m[1], b = m[2], note = st === 0x90 || st === 0x80, vel = st === 0x90 ? b : 0, q = this.asks;
    const k = ch + (note || st === 0xa0 ? ":" : ":c") + a;
    if (q) {
      if ((q.kind === "pad" ? st === 0x90 && b : st === 0xb0) && !this.map[k] && q.got < q.n) { this.map[k] = [q.kind, q.got++, 0]; if (q.kind === "knob") this.last[k] = b; }
      else if (this.map[k]?.[0] === "knob") this.turn(k, this.map[k], b);
      return [];
    }
    const t = this.map[k];
    if (note) {
      if (t?.[0] === "pad") { if (vel) this.pad = t[1]; return [["desk_pad", t[1], vel]]; }
      const h = ch * 128 + a;
      if (!vel) { const id = this.held.get(h); this.held.delete(h); return id === undefined ? [] : [["desk_key", id, 0]]; }
      const out = []; if (this.held.has(h)) out.push(["desk_key", this.held.get(h), 0]);
      /* outside the 37 keys: OCTAVE in the page follows, so that the pitch is right */
      for (; a > 84 + 12 * this.oct && this.oct < 3; this.oct++) out.push(["web_smk_button", 5, 1], ["web_smk_button", 5, 0]);
      for (; a < 48 + 12 * this.oct && this.oct > -3; this.oct--) out.push(["web_smk_button", 4, 1], ["web_smk_button", 4, 0]);
      const id = a - 48 - 12 * this.oct; if (id < 0 || id > 36) return out; this.held.set(h, id); out.push(["desk_key", id, vel]); return out;
    }
    if (st === 0xa0) return t?.[0] === "pad" ? [["desk_press", t[1], b]] : [];
    if (st === 0xd0) return this.pad >= 0 ? [["desk_press", this.pad, a]] : [];
    if (st === 0xe0) return [["desk_bend", (a | b << 7) - 8192]];
    if (st !== 0xb0) return [];
    if (t?.[0] === "knob") { const d = this.turn(k, t, b); return d ? [["desk_knob", t[1], d]] : []; }
    if (t?.[0] === "fader") return [["desk_fader", t[1], b]];
    return a === 1 ? [["desk_mod", b]] : a === 64 ? [["desk_pedal", b >= 64 ? 1 : 0]] : [];
  }
}
/* How late the sound comes: the player taps to a click. clicks and taps in ms; the middle of the differences, the first
 * four left out. null: too few or too uneven */
function lateness(clicks, taps, period) {
  const d = [];
  for (const t of taps) for (let i = 4; i < clicks.length; i++) { const x = t - clicks[i]; if (x >= -period * .2 && x < period * .8) d.push(x); }
  if (d.length < 6) return null;
  d.sort((a, b) => a - b);
  const at = (q) => d[Math.min(d.length - 1, Math.floor(q * d.length))];
  return at(.8) - at(.2) > 110 ? null : Math.max(0, Math.round(at(.5)));
}
if (typeof module !== "undefined") module.exports = { Link, Plain, lateness };

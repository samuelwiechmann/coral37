"use strict";
/* The keyboard shows what the page shows. The page draws; the keyboard puts its screen, its buttons' and its pads' lights
 * on, is silent, and says what the hands do (link.js). The messages are RemoteFM1's (F0 7D 52 46, a number, 7 bits in 8,
 * F7) with three of Coral37's own (firmware/src/cf_smkr.c): 70 begin or end, 71 the answer, 72 the lights.
 * One picture at a time: the next one goes when the keyboard has said that it drew the last (52). */
class Twin {
  constructor(now) { this.now = now || (() => performance.now()); this.out = null; this.on = false; this.last = null; this.lamp = ""; this.off(); }
  static wrap(cmd, body = []) {
    const o = [0xf0, 0x7d, 0x52, 0x46, cmd];
    for (let i = 0; i < body.length; i += 7) { let m = 0; const at = o.push(0) - 1; for (let k = 0; k < 7 && i + k < body.length; k++) { const v = body[i + k]; m |= (v >> 7) << k; o.push(v & 127); } o[at] = m; }
    o.push(0xf7); return o;
  }
  static open(d) {
    if (d[0] !== 0xf0 || d[1] !== 0x7d || d[2] !== 0x52 || d[3] !== 0x46) return null; const b = [];
    for (let i = 5; i < d.length - 1; i += 8) for (let k = 0; k < 7 && i + 1 + k < d.length - 1; k++) b.push(d[i + 1 + k] | (d[i] >> k & 1) << 7);
    return { cmd: d[4], body: b };
  }
  say(cmd, body) { try { this.out?.(Twin.wrap(cmd, body)); } catch { this.off(); } }
  off() { this.on = false; this.shown = null; this.busy = 0; this.was = false; this.asked = this.tries = 0; this.fresh = false; }
  begin(out) { this.off(); this.out = out; this.ask(); }
  ask() { this.on = false; this.tries++; this.asked = this.now(); this.say(0x70, [1, 4000 & 255, 4000 >> 8]); }
  end() { if (this.on) this.say(0x70, [0]); this.off(); this.out = null; }
  /* a message from the keyboard: null when it is not one of these; the faders' places when it begins */
  hear(d) {
    const m = Twin.open(d); if (!m) return null;
    if (m.cmd === 0x71 && m.body[0] === 1 && this.out) { this.on = this.was = this.fresh = true; this.shown = null; this.busy = 0; this.lamp = ""; return { faders: m.body.slice(1, 5) }; }
    if (m.cmd === 0x52 && this.on) {
      this.busy = 0; const st = m.body[2];
      const got = m.body[7] | m.body[8] << 8 | m.body[9] << 16 | m.body[10] << 24;
      if (st & 1 || got !== this.size) this.shown = null;          /* it did not understand, or a part was lost: all of it again */
      if (st & 2 && !this.fresh) this.ask();                       /* it had gone back to playing by itself */
      this.fresh = false; this.flush();
    }
    return {};
  }
  lights(leds, rgb) {
    const b = [0, 0, 0]; leds.forEach((v, i) => { if (v) b[i >> 3] |= 1 << (i & 7); }); for (const c of rgb) b.push(c >> 16 & 255, c >> 8 & 255, c & 255);
    const k = b.join(); if (!this.on || k === this.lamp) return; this.lamp = k; this.say(0x72, b);
  }
  frame(u) { this.last = u; this.flush(); }
  /* once a second, also while the page is in the background: a sign of life, and a look whether the keyboard still draws */
  beat() {
    if (!this.out || (!this.was && this.tries >= 3)) return; const t = this.now();
    if (!this.on) { if (t - this.asked > 2000) this.ask(); }
    else if (this.busy) { if (t - this.busy > 2500) this.ask(); }
    else this.put([]);
  }
  flush() { if (!this.on || this.busy || !this.last) return; const l = Twin.changes(this.last, this.shown); if (!l.length) return; this.shown = this.last; this.put(l); }
  put(list) {
    this.n = (this.n || 0) + 1 & 0xffff; this.busy = this.now() || 1; const msgs = []; let b = null;
    for (const r of list) { if (!b || b.length + r.length > 1024 || b[3] === 255) msgs.push(b = [this.n & 255, this.n >> 8, 0, 0]); for (const v of r) b.push(v); b[3]++; }
    if (!b) msgs.push(b = [this.n & 255, this.n >> 8, 0, 0]); b[2] = 1; this.size = msgs.reduce((s, m) => s + m.length, 0); for (const m of msgs) this.say(0x12, m);
  }
  /* what changed, in bands of 8 lines, each piece in the shortest of the four ways the keyboard reads */
  static changes(u, old) {
    const out = [];
    for (let y = 0; y < 240; y += 8) {
      const ch = []; for (let t = 0; t < 15; t++) { let d = !old; for (let j = y; j < y + 8 && !d; j++) for (let i = j * 240 + t * 16, e = i + 16; i < e; i++) if (u[i] !== old[i]) { d = true; break; } ch.push(d); }
      for (let t = 0; t < 15; t++) if (ch[t]) { let e = t; while (ch[e]) e++; out.push(...Twin.best(u, t, e - t, y)); t = e; }
    }
    return out;
  }
  static best(u, t, n, y) {
    const a = Twin.piece(u, t * 16, y, n * 16, 8); if (n === 1 || (a && a.length < 40)) return [a];
    const h = n >> 1, b = [...Twin.best(u, t, h, y), ...Twin.best(u, t + h, n - h, y)]; return a && a.length <= b.reduce((s, r) => s + r.length, 0) ? [a] : b;
  }
  static piece(u, x, y, w, h) {
    const pal = new Map(), runs = []; let c = -1, n = 0;
    for (let j = y; j < y + h; j++) for (let i = j * 240 + x, e = i + w; i < e; i++) { const v = u[i]; if (v === c && n < 256) n++; else { if (n) runs.push(n, c); c = v; n = 1; if (pal.size < 17 && !pal.has(v)) pal.set(v, pal.size); } }
    runs.push(n, c); const N = pal.size, head = (k) => [x, y, w, h, k], px = (o, v) => o.push(v & 255, v >> 8);
    if (N === 1) { const o = head(1); px(o, c); return o; }
    const bpp = N <= 2 ? 1 : N <= 4 ? 2 : 4, row = Math.ceil(w * bpp / 8), P = N <= 16 ? 6 + 2 * N + row * h : 1e9, R = 5 + runs.length / 2 * 3, W = 5 + 2 * w * h, m = Math.min(P, R, W);
    if (m > 1020) return null;
    if (m === R) { const o = head(3); for (let i = 0; i < runs.length; i += 2) { o.push(runs[i] - 1); px(o, runs[i + 1]); } return o; }
    if (m === P) { const o = head(2); o.push(N); for (const v of pal.keys()) px(o, v); for (let j = y; j < y + h; j++) { const l = new Array(row).fill(0); for (let i = 0; i < w; i++) l[i * bpp >> 3] |= pal.get(u[j * 240 + x + i]) << (8 - bpp - (i * bpp & 7)); o.push(...l); } return o; }
    const o = head(0); for (let j = y; j < y + h; j++) for (let i = 0; i < w; i++) px(o, u[j * 240 + x + i]); return o;
  }
}
if (typeof module !== "undefined") module.exports = { Twin };

/* The sound from the computer. Soft tones, a low-pass filter over everything and a limiter, so that nothing gets sharp or loud. */
"use strict";
class Synth {
  constructor() { this.ctx = null; this.on = false; this.v = new Map(); this.level = .7; }
  start() {
    if (this.ctx) { if (this.ctx.state === "suspended") this.ctx.resume().catch(() => {}); return; }
    const A = window.AudioContext || window.webkitAudioContext; if (!A) return;
    const c = this.ctx = new A({ latencyHint: "interactive" });
    this.out = c.createGain(); this.out.gain.value = this.level * .8;
    const soft = c.createBiquadFilter(); soft.type = "lowpass"; soft.frequency.value = 6200; soft.Q.value = .3;
    const lim = c.createDynamicsCompressor(); lim.threshold.value = -16; lim.knee.value = 14; lim.ratio.value = 7; lim.attack.value = .004; lim.release.value = .18;
    const rev = c.createConvolver(), len = c.sampleRate * 1.7 | 0, buf = c.createBuffer(2, len, c.sampleRate);
    for (let ch = 0; ch < 2; ch++) { const d = buf.getChannelData(ch); let lp = 0; for (let i = 0; i < len; i++) { lp += ((Math.random() * 2 - 1) - lp) * .22; d[i] = lp * Math.pow(1 - i / len, 2.6); } }
    rev.buffer = buf; this.wet = c.createGain(); this.wet.gain.value = .42;
    this.dry = c.createGain(); this.dry.connect(soft); this.wet.connect(rev); rev.connect(soft); soft.connect(lim); lim.connect(this.out); this.out.connect(c.destination);
    const nb = c.createBuffer(1, c.sampleRate, c.sampleRate), nd = nb.getChannelData(0); for (let i = 0; i < nd.length; i++) nd[i] = Math.random() * 2 - 1; this.noise = nb;
    if (c.state === "suspended") c.resume().catch(() => {});
  }
  ready() { return this.on && this.ctx && this.ctx.state === "running"; }
  volume(x) { this.level = x; if (this.ctx) this.out.gain.setTargetAtTime(x * .8, this.ctx.currentTime, .03); }
  feed(m) {
    if (!this.on || !this.ctx) return;
    const st = m[0] & 0xf0, ch = (m[0] & 15) + 1;
    if (st === 0x90 && m[2]) { if (ch === 1 || ch === 2) this.note(ch, m[1], m[2]); else if (ch === 10) this.drum(m[1], m[2]); }
    else if ((st === 0x80 || st === 0x90) && ch < 3) this.end(ch * 128 + m[1]);
  }
  note(ch, n, vel) {
    const c = this.ctx, t = c.currentTime, id = ch * 128 + n; this.end(id, .02);
    if (this.v.size > 20) this.end(this.v.keys().next().value, .05);
    const f = 440 * Math.pow(2, (n - 69) / 12), g = c.createGain(), lp = c.createBiquadFilter(), v = Math.pow(vel / 127, 1.3), os = [];
    lp.type = "lowpass"; lp.Q.value = .2;
    const add = (type, ratio, gain, det) => { const o = c.createOscillator(), x = c.createGain(); o.type = type; o.frequency.value = f * ratio; o.detune.value = det || 0; x.gain.value = gain; o.connect(x); x.connect(lp); o.start(t); os.push(o); return x; };
    if (ch === 2) { add("sine", 1, .75); add("triangle", 1, .32); add("sine", 2, .12); lp.frequency.value = 620; }
    else { add("triangle", 1, .42, -4); add("sine", 1, .4, 4); const b = add("sine", 2, .13); b.gain.setTargetAtTime(.03, t, .5); const h = add("sine", 4, .05 * v); h.gain.setTargetAtTime(0, t, .12); lp.frequency.setValueAtTime(1300 + 2500 * v, t); lp.frequency.setTargetAtTime(950 + 800 * v, t, .7); }
    const peak = (ch === 2 ? .34 : .2) * (.3 + .7 * v);
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(peak, t + .009); g.gain.setTargetAtTime(peak * .55, t + .02, .5); g.gain.setTargetAtTime(peak * .22, t + 1.6, 2.6);
    lp.connect(g); g.connect(this.dry); if (ch === 1) g.connect(this.wet);
    this.v.set(id, { g, os, t });
  }
  end(id, rel = .13) {
    const x = this.v.get(id); if (!x) return; this.v.delete(id);
    const t = this.ctx.currentTime; if (x.g.gain.cancelAndHoldAtTime) x.g.gain.cancelAndHoldAtTime(t); else { const y = x.g.gain.value; x.g.gain.cancelScheduledValues(t); x.g.gain.setValueAtTime(y, t); }
    x.g.gain.setTargetAtTime(0, t, rel); for (const o of x.os) o.stop(t + rel * 8); x.os[0].onended = () => x.g.disconnect();
  }
  silence() { for (const id of [...this.v.keys()]) this.end(id, .04); }
  drum(n, vel, when) {
    if (!this.ready()) return;
    const c = this.ctx, t = Math.max(when || 0, c.currentTime), v = .35 + .65 * vel / 127;
    const tone = (f0, f1, dur, g, type = "sine") => { const o = c.createOscillator(), a = c.createGain(); o.type = type; o.frequency.setValueAtTime(f0, t); o.frequency.exponentialRampToValueAtTime(f1, t + dur * .5); a.gain.setValueAtTime(g * v, t); a.gain.exponentialRampToValueAtTime(.0005, t + dur); o.connect(a); a.connect(this.dry); o.start(t); o.stop(t + dur); };
    const hiss = (type, f, q, dur, g, d = 0) => { const s = c.createBufferSource(), b = c.createBiquadFilter(), a = c.createGain(); s.buffer = this.noise; b.type = type; b.frequency.value = f; b.Q.value = q; a.gain.setValueAtTime(0, t); a.gain.setValueAtTime(g * v, t + d); a.gain.exponentialRampToValueAtTime(.0005, t + d + dur); s.connect(b); b.connect(a); a.connect(this.dry); s.start(t + d, Math.random() * .4); s.stop(t + d + dur); };
    if (n === 36) tone(125, 46, .26, .62); else if (n === 38) { tone(210, 165, .11, .2); hiss("bandpass", 1900, .7, .15, .3); }
    else if (n === 39) { hiss("bandpass", 1300, 1.2, .03, .3); hiss("bandpass", 1300, 1.2, .14, .28, .022); }
    else if (n === 42) hiss("highpass", 5200, .4, .045, .16); else if (n === 46) hiss("highpass", 4800, .4, .24, .13);
    else if (n === 47) tone(170, 95, .28, .42); else if (n === 37) { tone(820, 760, .035, .22, "triangle"); hiss("bandpass", 2300, 2, .02, .16); }
    else if (n === 56) { tone(560, 556, .3, .12); tone(845, 840, .22, .08); }
    else if (n === 35 || n === 41 || n === 43 || n === 45) tone(140, 60, .24, .4); else hiss("highpass", 4200, .4, .06, .1);
  }
}

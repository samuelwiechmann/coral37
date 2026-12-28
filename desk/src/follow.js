"use strict";
/* The keyboard makes the sound and shows its own screen, sends the hands on channels 14 and 13 whatever its MIDI OUT
 * setting says, and reports its load and place four times a second (0x75). Same frame as twin.js (F0 7D 52 46, number,
 * 7 bits in 8, F7): 73 begin/alive/end, 74 the answer with the faders, 75 load and place. */
class Follow {
  constructor(now) { this.now = now || (() => performance.now()); this.out = null; this.off(); }
  static twin() { return typeof Twin !== "undefined" ? Twin : require("./twin.js").Twin; }
  say(cmd, body) { try { this.out?.(Follow.twin().wrap(cmd, body)); } catch { this.off(); this.out = null; } }
  off() { this.on = false; this.asked = this.tries = 0; this.at = null; this.load = null; this.diffAt = -1; }
  begin(out) { this.off(); this.out = out; this.ask(); }
  ask() { this.on = false; this.tries++; this.asked = this.now(); this.say(0x73, [1, 5000 & 255, 5000 >> 8]); }
  end() { if (this.on) this.say(0x73, [0]); this.off(); this.out = null; }
  /* a message from the keyboard: null when it is not one of these; { faders } at the begin; { load, at } for 0x75 */
  hear(d) {
    const m = Follow.twin().open(d); if (!m) return null;
    if (m.cmd === 0x74 && m.body[0] === 1 && m.body.length >= 5 && this.out) {
      this.on = true; this.at = null; this.load = null; this.diffAt = -1;
      return { faders: m.body.slice(1, 5) };
    }
    if (m.cmd === 0x75 && this.on && m.body[0] === 1 && m.body.length >= 18) {
      const b = m.body, u = (i) => b[i] | b[i + 1] << 8;
      this.load = { avg: b[1], peak: b[2], late: u(3), voices: b[5], cut: u(6), shed: u(16) };
      this.at = [b[8], u(9), u(11), u(13), b[15]];
      return { load: this.load, at: this.at };
    }
    return null;
  }
  /* once a second: a sign of life, or ask again (at most three times, two seconds apart) and then report "no answer" */
  beat() {
    if (!this.out) return null;
    if (this.on) { this.say(0x73, [2]); return null; }
    if (this.now() - this.asked < 2000) return null;
    if (this.tries < 3) { this.ask(); return null; }
    this.on = false; this.out = null; return "no answer";
  }
  /* true when the keyboard's place and the page's place were different for more than 2 seconds without a break */
  differs(pageAt) {
    if (!this.on || !this.at || !pageAt || this.at.length !== pageAt.length) { this.diffAt = -1; return false; }
    if (this.at.every((v, i) => v === pageAt[i])) { this.diffAt = -1; return false; }
    const t = this.now(); if (this.diffAt < 0) { this.diffAt = t; return false; }
    return t - this.diffAt > 2000;
  }
}
if (typeof module !== "undefined") module.exports = { Follow };

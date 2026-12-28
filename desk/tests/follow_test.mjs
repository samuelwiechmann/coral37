// node tests/follow_test.mjs     The keyboard makes the sound and the page follows: two copies of the program with follow.js and link.js between. No browser.
import { engine } from "./engine.mjs"; import { readFileSync } from "node:fs";
const load = (n, env = {}) => { const m = { exports: {} }; new Function("module", ...Object.keys(env), readFileSync(new URL("../src/" + n, import.meta.url), "utf8"))(m, ...Object.values(env)); return m.exports; };
const { Twin } = load("twin.js"), { Follow } = load("follow.js", { Twin }), { Link } = load("link.js");
let bad = 0, n = 0; const ok = (c, t, x = "") => { n++; if (!c) bad++; console.log(c ? "ok  " : "FAIL", t, x); };
const fb = (e) => new Uint16Array(e.x.memory.buffer, e.x.web_fb(), 57600), BYTES = [0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1];
async function pair() {
  const kb = await engine(), pg = await engine(), link = new Link(); let t = 0, sx = [], cable = true; const q = [], st = { faders: null, loads: [], noAnswer: null, other: [] };
  const follow = new Follow(() => t), hands = (l) => { for (const [f, a, b] of l) pg.x[f](a, b); };
  const say = (m) => { for (let i = 0; i < m.length; i += 3) { const c = m.slice(i, i + 3), end = i + 3 >= m.length; q.push((end ? 4 + c.length : 4) | c[0] << 8 | (c[1] || 0) << 16 | (c[2] || 0) << 24); } };
  const pump = () => {
    for (let i = 0; i < 700 && q.length && cable; i++) { if (!kb.x.web_midi_in(q[0] >>> 0)) break; q.shift(); }
    for (const p of kb.midiOut()) {
      if (!cable) continue;
      const b = [p >> 8 & 255, p >> 16 & 255, p >> 24 & 255], c = p & 15;
      if (c >= 4 && c <= 7) {
        sx.push(...b.slice(0, BYTES[c]));
        if (c > 4) {
          const r = follow.hear(sx);
          if (r?.faders) { st.faders = r.faders; link.reset(); hands([["desk_all_off"], ...r.faders.map((v, i) => ["desk_fader_rest", i, v]), ["desk_same"]]); }
          else if (r?.load) st.loads.push(r);
          else st.other.push(sx);
          sx = [];
        }
      } else hands(link.read(b));
    }
    pg.midiOut();
  };
  const go = (ms) => {
    for (let i = 0; i < ms; i += 5) {
      t += 5;
      for (const e of [kb, pg]) { e.x.web_step(5); while (e.x.web_avail() > 500) e.x.web_render(400); }
      pump();
      if (t % 1000 === 0) { const res = follow.beat(); if (res) st.noAnswer = res; }
    }
  };
  go(2500); return { kb, pg, link, follow, st, go, say, cable: (v) => { cable = v; if (!v) q.length = 0; } };
}
const diff = (a, b) => { const x = fb(a), y = fb(b); let d = 0; for (let i = 0; i < 57600; i++) d += x[i] !== y[i]; return d; };
/* the screen moves (colours fade): equal at one moment of the next two seconds is equal */
const alike = (p) => { let best = 1e9; for (let i = 0; i < 80 && best; i++) { p.go(25); const a = p.pg.state(), b = p.kb.state(), l = JSON.stringify([a.rgb, a.leds, a.at]) === JSON.stringify([b.rgb, b.leds, b.at]) ? 0 : 1; best = Math.min(best, diff(p.kb, p.pg) + l); } return best; };
const btn = (p, b) => { p.kb.x.web_smk_button(b, 1); p.go(80); p.kb.x.web_smk_button(b, 0); p.go(150); }, loud = (e) => { let m = 0; for (let i = 0; i < 40; i++) for (const v of e.render(128)[0]) m = Math.max(m, Math.abs(v)); return m; };
const cases = {
  async same() {
    const p = await pair(), { kb, pg, go, st } = p, x = kb.x;
    p.follow.begin(p.say); go(500);
    ok(p.follow.on && Array.isArray(st.faders) && st.faders.length === 4 && st.faders.every((v) => v >= 0 && v <= 127), "begin gets an answer with the four faders", st.faders);
    go(1200);
    const last = st.loads.at(-1);
    ok(st.loads.length >= 2 && last && ["avg", "peak", "late", "voices", "cut", "shed"].every((k) => typeof last.load[k] === "number") && last.at.length === 5, "load and place arrive", st.loads.length);
    ok(JSON.stringify(last.at) === JSON.stringify(pg.state().at) && !p.follow.differs(pg.state().at), "keyboard and page start at the same place", JSON.stringify(last.at));
    const bad = []; const see = (w) => { const d = alike(p); if (d) bad.push(w + " " + d); };
    x.web_smk_pad(1, 90); go(60); x.web_smk_key(12, 100); go(400);
    const a = loud(kb); loud(pg);
    ok(a > .001, "the keyboard makes the sound", a.toFixed(4));
    ok(st.loads.at(-1).load.voices > 0, "load reports sounding voices", st.loads.at(-1).load.voices);
    see("chord");
    x.web_smk_key(12, 0); x.web_smk_pad(1, 0); go(300); see("after chord");
    x.web_smk_enc(3, 2); go(150); see("another sound");
    x.web_smk_enc(0, 6); go(150); see("volume");
    for (const [w, k] of [["globe", 10], ["page 2", 3], ["page 3", 3], ["globe off", 10], ["fx", 14], ["fx off", 14], ["para", 13], ["para off", 13], ["seq", 15], ["seq off", 15], ["round", 17], ["round off", 17], ["scale", 8], ["scale off", 8], ["knob bank", 0], ["knob bank 2", 0]]) { btn(p, k); see(w); }
    ok(!bad.length, "both screens show the same after playing, sound and settings pages", bad.join(", "));
    ok(!p.follow.differs(pg.state().at), "differs stays false while both match");
    p.follow.end(); go(400); st.other.length = 0; go(1000);
    const extra75 = st.other.filter((m) => Twin.open(m)?.cmd === 0x75).length;
    x.web_smk_key(12, 100); go(100); const sEnd = loud(kb); x.web_smk_key(12, 0); go(200);
    ok(!p.follow.on && extra75 === 0 && sEnd > .0005, "end stops 0x75 and the keyboard still plays", `${extra75} ${sEnd.toFixed(4)}`);
  },
  async differs() {
    const p = await pair(), { pg, follow, go } = p;
    follow.begin(p.say); go(600);
    ok(follow.on && !follow.differs(pg.state().at), "before: does not differ");
    pg.x.web_smk_button(10, 1); go(80); pg.x.web_smk_button(10, 0); go(300);
    const d0 = follow.differs(pg.state().at);
    go(1500); const d1 = follow.differs(pg.state().at);
    go(700); const d2 = follow.differs(pg.state().at);
    ok(!d0 && !d1 && d2, "differs becomes true after more than 2 seconds on one side only", `${d0} ${d1} ${d2}`);
    pg.x.web_smk_button(10, 1); go(80); pg.x.web_smk_button(10, 0); go(300);
    ok(!follow.differs(pg.state().at), "differs clears when both match again");
    pg.x.web_smk_button(10, 1); go(80); pg.x.web_smk_button(10, 0); go(300);
    follow.differs(pg.state().at); go(1000); const b1 = follow.differs(pg.state().at);
    pg.x.web_smk_button(10, 1); go(80); pg.x.web_smk_button(10, 0); go(300);
    const b2 = follow.differs(pg.state().at);
    ok(!b1 && !b2, "a short difference does not trigger differs");
    follow.end();
  },
  async rough() {
    let t = 0; const sent = [], f = new Follow(() => t);
    f.begin((m) => sent.push(m));
    const first = Twin.open(sent[0]);
    ok(sent.length === 1 && first?.cmd === 0x73 && first.body[0] === 1 && (first.body[1] | first.body[2] << 8) === 5000, "begin sends 0x73 with 5000 ms");
    let res = null; const times = [0];
    for (let s = 1; s <= 10; s++) { t = s * 1000; const n0 = sent.length, r = f.beat(); if (sent.length > n0) times.push(t); if (r) res = r; }
    ok(sent.length === 3 && JSON.stringify(times) === "[0,2000,4000]" && res === "no answer" && !f.on, "old version: 3 asks, 2 s apart, then no answer", `${sent.length} ${times} ${res}`);
    ok(f.hear(Twin.wrap(0x71, [1, 0, 0, 0, 0])) === null && f.hear([0xf0, 1, 2, 3, 0xf7]) === null, "messages of others return null");
    const s = await pair(); s.follow.begin(() => {}); s.go(7000);
    ok(!s.follow.on && s.st.noAnswer === "no answer", "a keyboard that never answers reports no answer", s.st.noAnswer);
    const l = await pair(); let k = 0; l.follow.begin((m) => { const o = Twin.open(m); if (o?.cmd === 0x73 && o.body[0] === 1 && !k++) return; l.say(m); }); l.go(4500);
    ok(l.follow.on && k === 2 && l.st.loads.length > 0, "the first question is lost: the page asks again", `${k} ${l.st.loads.length}`);
    l.follow.end();
  },
};
const part = process.argv[2]; for (const [k, f] of Object.entries(cases)) if (!part || k === part) await f();
console.log(bad ? `${bad} of ${n} FAILED` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);

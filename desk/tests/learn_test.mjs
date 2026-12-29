// node desk/tests/learn_test.mjs [FOLDER]     Learn: both courses, played to the end by somebody who does only what the card says.
// First without a browser (the machine of learn.js and the keyboard program, faster than real), then in a real Chrome. About 3 minutes.
// "only node" or "only page" as the second argument runs one half. FOLDER gets the screenshots ("-": none).
import { readFileSync } from "node:fs"; import { engine } from "./engine.mjs"; import { chrome } from "./chrome.mjs";
const { Learn } = (() => { const m = { exports: {} }; new Function("module", readFileSync(new URL("../src/learn.js", import.meta.url), "utf8"))(m); return m.exports; })();
const to = process.argv[2] === "-" ? null : process.argv[2], half = process.argv[3] || ""; let bad = 0, n = 0; const ok = (g, t, x = "") => { n++; if (!g) bad++; console.log(g ? "ok  " : "FAIL", t, x); };

const texts = new Map();
/* somebody who does what the card says, and nothing else. io: look, press, pad, key, knob, fader, click, wait */
async function follow(io, stop = () => false, every = null) {
  const seen = [], add = (v) => { seen.push(v); texts.set(v.text, v.name); }; let hold = -1, last = "", same = 0;
  const free = async () => { if (hold >= 0) { await io.pad(hold, 0); hold = -1; } };
  for (let i = 0; i < 400; i++) {
    const v = await io.look(); if (!v || v.end || stop(v)) { await free(); return { seen, v }; }
    const key = v.count + v.text; if (key !== last) { add(v); last = key; same = 0; await every?.(v); } else if (++same > 40) { await free(); return { seen, v, stuck: true }; }
    const m = v.mark, t = v.text, k = +m.slice(1);
    if (v.done) { await free(); await io.wait(300); }
    else if (m[0] === "b") { await free(); await io.press(k); await io.wait(250); }
    else if (m[0] === "p") { if (hold >= 0 && /hold/i.test(t)) { await io.pad(k, 90); await io.wait(80); await io.pad(k, 0); await free(); } else if (/hold/i.test(t)) { hold = k; await io.pad(k, 90); await io.wait(500); } else { await io.pad(k, 90); await io.wait(80); await io.pad(k, 0); } await io.wait(150); }
    else if (m === "keys" || m[0] === "k") { const q = m === "keys" ? [12, 14, 16, 19][i % 4] : k; await io.key(q, 90); await io.wait(m === "keys" ? 250 : 900); await io.key(q, 0); await free(); await io.wait(120); }
    else if (m === "drums") { await io.pad(4 + i % 4, 90); await io.wait(80); await io.pad(4 + i % 4, 0); await io.wait(150); }
    else if (m[0] === "n") { await io.knob(k, / left/.test(t) ? -1 : 1); await io.wait(200); }
    else if (m[0] === "f") { const up = / up /.test(t); for (let x = 0; x <= 80; x += 8) { await io.fader(k, up ? x : 80 - x); await io.wait(30); } }
    else if (m[0] === "#") { await free(); await io.click(m); await io.wait(300); }
    else await io.wait(200);
  }
  await free(); return { seen, v: await io.look(), stuck: true };
}
const plainText = (t) => t.replaceAll("*", "");

/* ---- without a browser ---- */
/* a keyboard program of paper, for the fields that a program before 0.12 does not have */
class Paper {
  constructor() { this.p = 0; this.full = Array(8).fill(0); this.evs = this.full.map(() => [0, 0, 0, 0]); this.song = []; this.mode = "home"; this.trk = 0; this.snd = 0; this.play = this.rec = 0; this.f = 0; this.t = 0; this.down = new Set(); }
  ms(t) { this.t += t; }
  hit(f, a, v) {
    const S = this.mode === "SEQUENCER", counting = this.rec && this.t < this.t0;
    if (f === "web_smk_button" && v) { if (a === 12) { this.mode = "home"; this.play = 0; } if (a === 15) this.mode = S ? "RHYTHM MACHINE" : "SEQUENCER"; if (a === 16) this.play ^= 1; if (a === 17 && S) { this.rec ^= 1; if (this.rec) { this.t0 = this.t + 1500; this.play = 1; this.evs[this.p][3] += 4; this.full[this.p] = 1; } } }
    if (f === "desk_key" && v && this.rec && !counting) this.evs[this.p][this.trk]++;
    if (f === "desk_knob" && S) { if (a === 1) this.trk = Math.max(0, Math.min(3, this.trk + b1(v))); if (a === 3 || a === 5) this.snd += v; if (a === 2) this.p = Math.max(0, Math.min(8, this.p + b1(v))); }
    if (f === "desk_fader" && !a) this.f = v;
    if (f === "desk_pad") { if (!v) return this.down.delete(a); if (S && !this.rec && a % 8 < 4) { const i = a > 7 ? a - 4 : a, h = [...this.down][0]; if (h !== undefined) { const s = h > 7 ? h - 4 : h; if (!this.full[i]) { this.full[i] = 1; this.evs[i] = [...this.evs[s]]; this.p = i; } } else if (this.p === 8) this.song.push(i); else this.p = i; } this.down.add(a); }
  }
  state() {
    const S = this.mode === "SEQUENCER", song = this.p === 8, q = S && !this.rec, ch = ["DIM", "MIN", "MAJ", "SUS", "6", "m7", "M7", "9"], leds = Array(18).fill(0); leds[16] = this.play; leds[17] = this.rec; leds[15] = S ? 1 : 0;
    return { mode: this.mode, sound: "PAPER", leds, faders: [["Filter", "", this.f], ["", ""], ["", ""], ["", ""]], pads: Array.from({ length: 16 }, (_, i) => [i % 8 > 3 ? (i === 4 ? "KICK" : "x") : q ? "ABCDEFGH"[i > 7 ? i - 4 : i] : ch[i > 7 ? i - 4 : i], ""]),
      knobs: [["Volume", "50%"], ["Row", ["Chords", "Bass", "Layer", "Drums"][this.trk]], ["Pattern", song ? "Song" : "ABCDEFGH"[this.p]], ["Sound", "S" + this.snd], ["VOLUME", ""], ["SOUND", "S" + this.snd], ["KEY", "-"], ["MUTE", ""]],
      seq: { pat: this.p, full: [...this.full], rec: this.rec, count: this.rec && this.t < this.t0 ? 1 : 0, play: song || !this.full[this.p] ? 0 : this.play, bars: 1, trk: this.trk, ev: [...(this.evs[this.p] ?? [0, 0, 0, 0])], song: [...this.song], songplay: song ? this.play : 0 }, round: { n: 0, d: 0 }, tour: 0 };
  }
}
const b1 = Math.sign;
function desk(prog, over = {}, kept = null) {
  let t = 0; const page = { menu: false, rec: false, saved: 0 }, store = { v: kept }, m = new Learn.Machine({ now: () => t, kept, save: (k) => (store.v = JSON.parse(JSON.stringify(k))), env: () => ({ port: true, plain: false, has: () => true, page: { ...page }, ...over }) });
  const wait = (ms) => { for (let i = 0; i < ms; i += 25) { t += 25; prog.ms(25); if (i % 100 === 0) { m.state(prog.state()); m.tick(); } } m.state(prog.state()); m.tick(); }, go = (f, a, v) => { prog.hit(f, a, v); m.event(f, a, v); };
  return { m, page, store, go, wait, look: () => m.look(), press: (b) => { go("web_smk_button", b, 1); wait(60); go("web_smk_button", b, 0); }, pad: (p, v) => go("desk_pad", p, v), key: (k, v) => go("desk_key", k, v), knob: (k, d) => go("desk_knob", k, d), fader: (f, v) => go("desk_fader", f, v),
    click: (id) => { if (id === "#music") page.menu = true; if (id === "#mShut") page.menu = false; if (id === "#mRec") { page.rec = !page.rec; if (!page.rec) { page.saved++; } } } };
}
const real = async (flash) => { const e = await engine(undefined, flash); e.ms(2500); e.hit = (f, a, v) => e.x[f](a, v); return e; };
const tell = (seen) => { let c = ""; for (const v of seen) { if (v.count !== c) console.log("     " + (c = v.count)); console.log("       " + (v.done ? "= " : "- ") + plainText(v.text) + (v.mark ? `  [${v.mark}]` : "")); } };
const isNew = !!(await real()).state().seq; console.log(isNew ? "The program has the fields of 0.12." : "The program is older than 0.12: the song is played on paper only.");
if (half !== "page") {
  { const d = desk(await real()); d.wait(100); d.m.open("first"); const r = await follow(d); ok(!r.stuck && r.v?.end, "First steps, to the end with the keyboard program"); tell(r.seen); ok(d.store.v.first === 0, "a finished course begins at the start again"); }
  { const d = desk(new Paper()); d.wait(100); d.m.open("song"); const r = await follow(d); ok(!r.stuck && r.v?.end, "Your first song, on paper"); if (!isNew || r.stuck) tell(r.seen); }
  if (isNew) { const d = desk(await real()); d.wait(100); d.m.open("song"); const r = await follow(d), q = d.m.s.seq; ok(!r.stuck && r.v?.end, "Your first song, to the end with the keyboard program", JSON.stringify(q)); tell(r.seen); ok(JSON.stringify(q.song.slice(-4)) === "[0,1,0]" || q.song.length === 4 && q.song[0] === q.song[1] && q.song[2] !== q.song[0] && q.song[3] === q.song[0], "the song is A A B A", q.song.join()); }
  if (isNew) { const d = desk(await real()); d.wait(100); let r; for (const id of ["first", "song"]) { d.m.open(id); r = await follow(d, (v) => id === "song" && v.count === "Step 4 of 10"); } const q = d.m.s.seq; ok(!r.stuck && q.pat === 1 && q.ev[0] && q.ev[3] > 20, "after the first steps, the song takes the next empty pattern, with a beat", JSON.stringify(q)); tell(r.seen.slice(0, 16)); }
  { const kb = { port: false, has: () => false }, d = desk(await real(), kb); d.wait(100); d.m.open("first"); const r = await follow(d); ok(!r.stuck && r.v?.end && /letter A/.test(r.seen[0].text), "without a keyboard: the letters and the mouse are named"); tell(r.seen.filter((v) => /computer|mouse/.test(v.text))); }
  { const pl = { plain: true, has: (k) => k === "key" }, d = desk(await real(), pl); d.wait(100); d.m.open("first"); const r = await follow(d), b = r.seen.filter((v) => !v.done && v.mark[0] === "b"); ok(!r.stuck && r.v?.end && b.every((v) => /^Click/.test(v.text) && /in this page/.test(v.text)), "a keyboard without Coral37: buttons are clicked in the page", plainText(b[0]?.text ?? "")); }
  { /* strange hands: everything else first, in every step */
    let s = 7; const r = (k) => (s = (Math.imul(s, 1664525) + 1013904223) >>> 0) / 4294967296 * k | 0, d = desk(await real()); d.wait(100); let done = 0;
    for (const id of ["first", ...(isNew ? ["song"] : [])]) for (let st = 0; st < Learn.COURSES[id].steps.length; st++) {
      d.m.open(id, st); for (let i = 0; i < 12; i++) { const w = r(5), a = [0, 1, 2, 3, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17][r(15)]; if (w < 2) d.press(a); else if (w === 2) d.knob(1 + r(7), r(2) ? 1 : -1); else if (w === 3) { const p = r(16); d.pad(p, 80); d.wait(100); d.pad(p, 0); } else { const k = r(37); d.key(k, 80); d.wait(100); d.key(k, 0); } d.wait(150); }
      if (d.m.id !== id || d.m.i !== st || d.m.done) { done++; continue; } const f = await follow(d, (v) => !v.count.startsWith(`Step ${st + 1} `));
      if (f.stuck && !/Skip|Back/.test(f.v.text)) { ok(false, `${id} ${st + 1} after strange hands`, plainText(f.v.text) + " " + d.m.s.mode + " " + JSON.stringify(d.m.s.seq ?? "")); } else done++;
    }
    ok(done >= (isNew ? 18 : 8), "every step also goes on after twelve strange actions", done + " steps"); }
  { const d = desk(await real()); d.wait(100); d.m.open("first"); d.key(12, 90); d.wait(6000); ok(d.look().done && d.look().count === "Step 1 of 8", "the next step waits while a key is held"); d.key(12, 0); d.wait(300); ok(d.look().count === "Step 2 of 8", "and comes when it is let go");
    d.m.skip(); d.m.skip(); d.m.back(); ok(d.look().count === "Step 3 of 8", "Skip and Back"); d.m.close(); const e = desk(await real(), {}, d.store.v); e.wait(100); e.m.open("first"); ok(e.look().count === "Step 3 of 8", "a course that was left goes on at its step"); }
}

/* ---- in the page ---- */
if (half !== "node") {
  const c = await chrome(undefined, "1280,720"), P = (x) => c.run(x), q = (s) => JSON.stringify(s);
  const shot = async (name) => { if (to) await c.shot(`${to}/${name}.png`); };
  /* the real size of the page, not of the window */
  const size = (w, h) => c.cmd("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: 1, mobile: false });
  const covered = () => P(`(()=>{const r=e=>e.getBoundingClientRect(),p=r(document.querySelector("#panel")),k=document.querySelector("#card"),out=[];if(!k.hidden&&r(k).bottom>p.top+.5)out.push("card over panel");if(p.bottom>innerHeight+.5||p.right>innerWidth+.5||p.left<0)out.push("panel "+[p.left,p.top,p.right,p.bottom].map(Math.round)+" of "+innerWidth+"x"+innerHeight);if(document.documentElement.scrollWidth>innerWidth)out.push("wide");const t=document.querySelector("#say37");if(t.scrollWidth>t.clientWidth+1)out.push("text cut");return out.join()})()`);
  const io = { look: () => P("desk.learn.look()"), wait: c.wait, press: async (b) => { await P(`midi(0xbd,${102 + b},127)`); await c.wait(60); await P(`midi(0xbd,${102 + b},0)`); }, pad: (p, v) => P(`midi(0x9c,${p < 8 ? 44 + p : 28 + p},${v})`), key: (k, v) => P(`midi(${v ? 0x9d : 0x8d},${48 + k},${v})`),
    knob: (k, d) => P(`midi(0xbd,${20 + k},${64 + d})`), fader: (f, v) => P(`midi(0xbd,${28 + f},${v})`), click: (id) => P(`document.querySelector(${q(id)}).click()`) };
  const heights = new Set(), course = async (id) => { const cover = []; let i = 0; const r = await follow(io, () => false, async (v) => { const x = await covered(); if (x) cover.push(v.count + ": " + x); heights.add(await P("Math.round(document.querySelector('#card').getBoundingClientRect().height)")); await c.wait(60); await shot(`${id}-${String(++i).padStart(2, "0")}`); }); ok(!r.stuck && r.v?.end, `${id}: played to the end in the page`, r.stuck ? r.v?.count + " " + r.v?.text : r.seen.length + " sentences"); ok(!cover.length, `${id}: nothing covers the keyboard at 1280 by 720`, cover.join("; ")); for (let k = 0; k < 12 && !(await io.look()).end; k++) { await io.click("#sSkip"); await c.wait(100); } await c.wait(200); await shot(`${id}-end`); };
  try {
    await size(1280, 720); await c.open(); await P("window.saved37=[];HTMLAnchorElement.prototype.click=function(){saved37.push(this.download)};1"); await c.wait(200); await shot("start");
    ok((await P("document.querySelectorAll('a[href=\"../teach/index.html\"]').length")) === 1 && readFileSync(new URL("../index.html", import.meta.url), "utf8").split("../teach/index.html").length === 2, "the link to Chords by feel is there one time");
    await io.click("#first"); await c.wait(3500); ok(await P("document.querySelector('#sSkip').offsetParent!==null && !document.querySelector('dialog[open]')"), "the start dialog leads to the first steps", (await io.look()).text);
    ok(await P("document.querySelector('#say37').getAttribute('aria-live')==='polite'"), "the sentence is a polite live region");
    await io.press(1); await c.wait(200); ok((await io.look()).count === "Step 1 of 8" && !/wrong|not correct/i.test((await io.look()).text), "a different action does not block, and is not called wrong"); await io.press(1);
    await course("first"); ok(heights.size === 1, "the card always has the same height", [...heights].join());
    await io.click("#sSkip"); await c.wait(300); ok((await io.look()).name === "Your first song", "the end leads to the next course");
    if (isNew) { await course("song"); ok(await P("saved37.join()").then((s) => /\.wav/.test(s)), "the song was saved as a sound file"); }
    else for (let i = 0; i < 10; i++) { const x = await covered(); if (x) ok(false, "song step " + (i + 1), x); await shot("song-" + (i + 1)); await io.click("#sSkip"); await c.wait(250); }
    await io.click("#sBack"); await c.wait(300); ok(await P("!document.querySelector('#menu').hidden"), "All courses leads to the menu"); await shot("menu"); ok(!await covered(), "the menu covers nothing", await covered());
    await P("document.querySelector('.course').click()"); await c.wait(300); await io.click("#sSkip"); await io.click("#sSkip"); await io.click("#sSkip"); await io.click("#sBack"); await c.wait(200); ok((await io.look()).count === "Step 3 of 8", "Skip and Back", (await io.look()).count);
    await io.click("#sClose"); await c.wait(200); ok(await P("document.querySelector('#card').hidden && document.querySelector('.ring').hidden && document.activeElement.id==='learn'"), "Close: the card and the mark are gone");
    const small = []; await size(1000, 720); await c.open(); await io.click("#go"); await c.wait(3000); await io.click("#learn"); await c.wait(300); ok(/step 3 of 8/.test(await P("document.querySelector('.course').textContent")), "opened again: the menu knows the step"); await shot("menu-1000"); if (await covered()) small.push("menu " + await covered());
    await P("document.querySelector('.course').click()"); await c.wait(300); ok((await io.look()).count === "Step 3 of 8", "and the course goes on there");
    /* every sentence that the tests have seen, with the longer name of the two courses, at 1000 pixels */
    await P("document.querySelector('#where37 b').textContent='Your first song';document.querySelector('#where37 span').textContent='Step 10 of 10'"); const tall = [];
    for (const x of texts.keys()) { const h = await P(`(()=>{const e=document.querySelector('#say37');e.innerHTML=${q(x.replaceAll("<", "&lt;").replace(/\*([^*]+)\*/g, "<b>$1</b>"))};return Math.round(document.querySelector('#card').getBoundingClientRect().height)})()`); if (h > 72) tall.push(plainText(x)); const y = await covered(); if (y) small.push(y); } await shot("long-1000");
    ok(!tall.length, "every sentence fits on two lines at 1000 pixels", texts.size + " sentences" + tall.map((x) => "\n       " + x).join(""));
    ok(!small.length, "nothing is covered at 1000 by 720", small.join("; "));
    /* the keys of the computer reach the buttons */
    await P("document.querySelector('#learn').focus()"); const tab = async () => { for (const type of ["keyDown", "keyUp"]) await c.cmd("Input.dispatchKeyEvent", { type, key: "Tab", code: "Tab", windowsVirtualKeyCode: 9 }); return P("document.activeElement.id"); }; const ids = []; for (let i = 0; i < 6; i++) ids.push(await tab()); ok(["sBack", "sSkip", "sClose"].every((x) => ids.includes(x)), "Tab reaches Back, Skip and Close", ids.join(" "));
    /* contrast of what is written on the card */
    const ratio = await P(`(()=>{const L=(c)=>{const v=c.map(x=>(x/=255)<=.03928?x/12.92:((x+.055)/1.055)**2.4);return .2126*v[0]+.7152*v[1]+.0722*v[2]},n=(s)=>s.match(/[\\d.]+/g).map(Number),bg=n(getComputedStyle(document.querySelector("#card")).backgroundColor);return Math.min(...[...document.querySelectorAll("#card *")].filter(e=>e.textContent.trim()).map(e=>{const f=n(getComputedStyle(e).color),a=f[3]??1,m=[0,1,2].map(i=>f[i]*a+bg[i]*(1-a)),x=L(m),y=L(bg);return (Math.max(x,y)+.05)/(Math.min(x,y)+.05)}))})()`); ok(ratio >= 4.5, "contrast on the card", ratio.toFixed(1) + " to 1");
    await c.cmd("Emulation.setEmulatedMedia", { features: [{ name: "prefers-reduced-motion", value: "reduce" }] }); ok(await P("getComputedStyle(document.querySelector('.ring')).animationName==='none'"), "no pulse when motion is reduced");
    /* no keyboard at all: the mouse and the letters */
    await size(1280, 720); await P("localStorage.clear()"); await c.open(); await P("navigator.requestMIDIAccess=async()=>({inputs:new Map(),outputs:new Map()});1"); await io.click("#first"); await c.wait(1500);
    ok(/Click any key/.test((await io.look()).text) && await P("document.querySelector('#note').hidden"), "without a keyboard: one card and no other message", (await io.look()).text); await shot("no-keyboard");
    const at = await P("(()=>{const r=desk.learn&&document.querySelectorAll('.k')[19].getBoundingClientRect();return [r.left+r.width/2,r.bottom-20]})()"), mouse = (type) => c.cmd("Input.dispatchMouseEvent", { type, x: at[0], y: at[1], button: "left", clickCount: 1 }), letter = (type, code, key) => c.cmd("Input.dispatchKeyEvent", { type, code, key });
    await mouse("mousePressed"); await c.wait(100); ok((await io.look()).done, "a click on a key through the mark"); await mouse("mouseReleased"); await c.wait(2700); await letter("keyDown", "Digit2", "2"); await c.wait(100); const mid = (await io.look()).mark; await letter("keyDown", "KeyD", "d"); await c.wait(100); ok(mid === "keys" && (await io.look()).done, "a chord with the letters", (await io.look()).text); await letter("keyUp", "KeyD", "d"); await letter("keyUp", "Digit2", "2");
    await P("window.dispatchEvent(new Event('blur'))"); ok(!c.errors.length, "no errors", c.errors.join());
  } finally { await c.close(); }
}
console.log(bad ? `${bad} of ${n} FAILED` : `all ${n} checks passed`); process.exit(bad ? 1 : 0);

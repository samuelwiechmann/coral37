"use strict";
const $ = s => document.querySelector(s), el = (t, c, p, x) => { const e = document.createElement(t); if (c) e.className = c; if (x !== undefined) e.textContent = x; if (p) p.appendChild(e); return e; };
const FIELD = { none: ["#d8cdbd", 0], maj: ["#f0b84c", 0], min: ["#2e4867", 1], sus: ["#b9d5cd", 0], dim: ["#5a3a58", 1], dom: ["#e2834f", 0], soft: ["#f0c6a6", 0], min7: ["#476577", 1], six: ["#dcc35c", 0], deep: ["#35524f", 1], nine: ["#f3d684", 0] };
const INK = ["#251d18", "#fdf6ea"];
const store = { get(k, d) { try { const v = localStorage.getItem("coral37-" + k); return v === null ? d : JSON.parse(v); } catch { return d; } }, set(k, v) { try { localStorage.setItem("coral37-" + k, JSON.stringify(v)); } catch { /* the page works without it */ } } };

const clock = () => performance.now(), reader = new Reader(clock), synth = new Synth();
let view = "play", port = null, access = null, busy = false, askedAt = -9e9, layoutNames = {}, keepKeys = false, lastDrumPad = 0, rhythmSeen = 0, state = reader.read();
const player = new Player(m => hear(m, true));

/* ---- every message goes through here: from the keyboard and from the page ---- */
function hear(m, local) {
  const st = m[0] & 0xf0, ch = (m[0] & 15) + 1, was = reader.mode;
  if (!local && was === 0 && (ch === 13 || ch === 14) && st === 0x90 && m[2] && (player.keys.length || player.pads.length)) letGo();
  reader.feed(m, local);
  if (reader.mode !== was) modeChanged();
  if (!local && was === 1 && reader.mode === 1) {          /* controller mode: the keyboard is silent, the page makes the chords */
    if (ch === 1 && (st === 0x90 || st === 0x80)) { if (st === 0x90 && m[2]) player.keyDown(m[1], m[2]); else player.keyUp(m[1]); }
    if (ch === 10 && (st === 0x90 || st === 0x80) && m[1] >= 36 && m[1] <= 51) { if (st === 0x90 && m[2]) player.padDown(m[1], m[2]); else player.padUp(m[1]); }
  } else synth.feed(m);
  if (ch === 13 && st === 0x90) lastDrumPad = clock();
  if (!local && ch === 10 && st === 0x90 && reader.mode === 0 && clock() - lastDrumPad > 60) rhythmSeen = clock();
  const c = controlOf(m, local); if (c) touch(c.id, c);
  if (!local && c && c.on === 1 && view === "learn") byPad(c.id);
  wake();
}
/* In the lessons two drum pads turn the pages, so that both hands can stay on the keyboard. */
let paged = -9e9;
function byPad(id) {
  if (id !== "p43" && id !== "p42" || clock() - paged < 250) return; paged = clock();
  if (id === "p43") next(); else if (stepNo) openStep(lesson, stepNo - 1); else if (lesson) openStep(lesson - 1, LESSONS[lesson - 1].steps.length - 1);
}
const RAW = { bend: 8192, mod: 0, pedal: 0 };
function controlOf(m, local) {
  const st = m[0] & 0xf0, ch = (m[0] & 15) + 1, ctl = reader.mode === 1 ? 1 : 14, d1 = m[1], d2 = m[2];
  if (st === 0x90 && d2 && ch === (reader.mode === 1 && !local ? 10 : 13)) return { id: "p" + d1, on: 1 };
  if (st === 0x80 && ch === (reader.mode === 1 && !local ? 10 : 13)) return { id: "p" + d1, on: 0 };
  if (local || ch !== ctl) return null;
  if (st === 0x90 && d2) return { id: "keys", on: 2 };
  if (st === 0xe0) { const v = d1 | d2 << 7, far = Math.abs(v - 8192) > 300; RAW.bend = v; return { id: "pitch", on: far ? 1 : 0, v: v / 16383, silent: !far }; }
  if (st !== 0xb0) return null;
  if (d1 === 1) { const same = RAW.mod === d2; RAW.mod = d2; return { id: "mod", on: 2, v: d2 / 127, silent: same || clock() - askedAt < 400 }; }
  if (d1 === 64) { const down = d2 >= 64; const same = RAW.pedal === down; RAW.pedal = down; return { id: "pedal", on: down ? 1 : 0, silent: !down || same }; }
  if (d1 >= 20 && d1 <= 27) return { id: "k" + (d1 - 19), on: 2, turn: reader.mode === 1 ? null : d2 - 64, pos: reader.mode === 1 ? d2 : null };
  if (d1 >= 28 && d1 <= 31) return { id: "f" + (d1 - 27), on: 2, v: d2 / 127 };
  if (d1 >= 102 && d1 <= 119) return { id: "b" + d1, on: d2 ? 1 : 0 };
  return null;
}
function modeChanged() {
  player.keys = []; player.pads = []; player.now = new Map(); player.bass = null; synth.silence();
  if (reader.mode === 1) say("mode", synth.on ? "The keyboard is in controller mode, so this page makes the chords. Press BT to let the keyboard play by itself again."
    : "The keyboard is in controller mode and silent. Turn on the sound here, or press BT to let it play by itself again.", synth.on ? null : ["Turn on", () => setSound(true)]);
  else unsay("mode");
}
function letGo() { player.allUp(); }

/* ---- one plain sentence at a time ---- */
let told = null;
function say(id, text, act) { told = id; const n = $("#note"); n.hidden = false; n.textContent = ""; el("span", "", n, text); if (act) { const b = el("button", "", n, act[0]); b.onclick = () => { unsay(id); act[1](); }; } const x = el("button", "x", n, "Close"); x.onclick = () => unsay(id); }
function unsay(id) { if (!id || told === id) { told = null; $("#note").hidden = true; } }

/* ---- the keyboard ---- */
const isOurs = p => /CoralFlower FM-1|SMK-?37/i.test(p.name || "");
async function connect(quiet) {
  if (busy) return; busy = true;
  try {
    if (!navigator.requestMIDIAccess) { say("midi", "This browser cannot talk to a keyboard. Open the page in Chrome or Edge, or play here with the mouse."); return; }
    if (!access) {
      try { access = await navigator.requestMIDIAccess(); }
      catch { access = null; say("midi", "The browser is not allowed to use the keyboard. Click the symbol to the left of the address, allow MIDI, and then click Connect the keyboard."); return; }
      access.onstatechange = () => { clearTimeout(connect.t); connect.t = setTimeout(plugged, 250); };
    }
    /* An FM-1 has the same name. Only the SMK-37 speaks on channels 13 and 14, so the first one that does is the right one. */
    const inputs = [...access.inputs.values()].filter(p => isOurs(p) && p.state !== "disconnected"), good = [];
    if (!inputs.length) { say("midi", "No keyboard found. Switch it on and check the USB cable. The page connects as soon as it appears."); return; }
    for (const p of inputs) try { await p.open(); good.push(p); } catch { /* counted below */ }
    if (!good.length) { say("midi", "Another program is using the keyboard. Close that program, and then click Connect the keyboard."); return; }
    port = good[0];
    for (const p of good) p.onmidimessage = e => {
      if (e.data.length < 2 || e.data[0] >= 0xf0) return;
      if (p !== port) { const ch = (e.data[0] & 15) + 1; if (ch !== 13 && ch !== 14 || port.sure) return; port = p; reader.reset(); }
      if ((e.data[0] & 15) === 13) port.sure = true;
      hear(e.data, false);
    };
    letGo(); reader.reset(); reader.mode = 0; unsay("midi"); unsay("cable");
    showPort(); setSound(store.get("soundWithKeyboard", false), true);
    askedAt = clock();
    for (const out of [...access.outputs.values()].filter(p => isOurs(p) && p.state !== "disconnected")) try { await out.open(); out.send([0xbd, 3, 127]); } catch { /* the page can listen without it */ }
    if (!synth.on && !quiet) say("sound", "Connected. You hear the keyboard in your headphones. To use the speakers of this computer, turn on its sound here.", ["Turn on", () => setSound(true)]);
  } finally { busy = false; }
}
function plugged() {
  if (port && port.state === "disconnected") {
    port.onmidimessage = null; port.sure = false; port = null; reader.reset(); reader.mode = 0; synth.silence(); letGo(); showPort(); setSound(true, true); wake();
    say("cable", "The keyboard is gone. Check the cable and the power switch. The page connects again by itself."); return;
  }
  if (!port) connect(true);
}
function showPort() { const c = $("#conn"); c.textContent = port ? "Keyboard connected" : "Connect the keyboard"; c.classList.toggle("on", !!port); c.disabled = !!port; document.body.classList.toggle("nokb", !port); drawHelp(); }
function setSound(on, auto) {
  synth.on = on; if (on) synth.start(); if (!on) synth.silence();
  if (port && !auto) store.set("soundWithKeyboard", on);
  $("#snd").setAttribute("aria-checked", on); if (on) { unsay("sound"); unsay("mode"); }
  if (on && auto && port && !navigator.userActivation?.hasBeenActive) say("sound", "Click anywhere once. The browser allows sound only after a click.");
}
document.addEventListener("pointerdown", () => { if (synth.on) { synth.start(); if (told === "sound") unsay("sound"); } }, true);

/* ---- drawing: the instrument at the bottom ---- */
const WHITE = [0, 2, 4, 5, 7, 9, 11], CODES = { KeyA: 60, KeyW: 61, KeyS: 62, KeyE: 63, KeyD: 64, KeyF: 65, KeyT: 66, KeyG: 67, KeyY: 68, KeyH: 69, KeyU: 70, KeyJ: 71, KeyK: 72, KeyO: 73, KeyL: 74, KeyP: 75, Semicolon: 76 };
const PADKEY = { Digit1: 44, Digit2: 45, Digit3: 46, Digit4: 47, Digit5: 36, Digit6: 37, Digit7: 38, Digit8: 39, KeyV: 48, KeyB: 49, KeyN: 50, KeyM: 51 };
const PADNAME = { 44: "DIM", 45: "MIN", 46: "MAJ", 47: "SUS", 36: "6", 37: "m7", 38: "M7", 39: "9", 48: "kick", 49: "snare", 50: "clap", 51: "hat", 40: "open", 41: "tom", 42: "rim", 43: "bell" };
const PADWORD = { 44: "tense", 45: "dark", 46: "bright", 47: "open", 36: "friendly", 37: "restless", 38: "dreamy", 39: "airy" };
const PADFIELD = { 44: "dim", 45: "min", 46: "maj", 47: "sus", 36: "six", 37: "dom", 38: "soft", 39: "nine" };
const codeOf = Object.fromEntries(Object.entries(CODES).map(([c, n]) => [n, c]));
function makeKeys(box, letters) {
  const map = {}; let w = 0;
  for (let n = 48; n <= 84; n++) {
    const white = WHITE.includes(n % 12), k = el("div", "k " + (white ? "w" : "b"), box); k.dataset.n = n;
    k.style.left = white ? `calc(${w * 100 / 22}% + 1.5px)` : `${w * 100 / 22 - 1.375}%`; if (white) w++;
    if (letters && codeOf[n]) k.append(el("em", "", null, ""));
    map[n] = { k, t: k.appendChild(document.createElement("span")) };
  }
  const drag = new Map();
  const at = e => { const x = document.elementFromPoint(e.clientX, e.clientY)?.closest(".k"); return x && box.contains(x) ? +x.dataset.n : null; };
  const force = e => { const r = map[at(e)]?.k.getBoundingClientRect(); return r ? Math.round(64 + 50 * Math.min(1, (e.clientY - r.top) / r.height)) : 90; };
  box.addEventListener("pointerdown", e => {
    if (e.button) return; const n = at(e); if (n === null) return; e.preventDefault(); clicked();
    if (sticky()) { player.keys.includes(n) ? player.keyUp(n) : player.keyDown(n, force(e)); return; }
    drag.set(e.pointerId, n); player.keyDown(n, force(e)); try { box.setPointerCapture(e.pointerId); } catch { }
  });
  box.addEventListener("pointermove", e => { if (!drag.has(e.pointerId)) return; const n = at(e), o = drag.get(e.pointerId); if (n !== null && n !== o) { player.keyDown(n, force(e)); player.keyUp(o); drag.set(e.pointerId, n); } });
  const up = e => { if (drag.has(e.pointerId)) { player.tapUp(drag.get(e.pointerId)); drag.delete(e.pointerId); } };
  box.addEventListener("pointerup", up); box.addEventListener("pointercancel", up); box.addEventListener("lostpointercapture", up);
  return map;
}
function clicked() { if (!synth.on && !clicked.once) { clicked.once = true; say("sound", "The sound from this computer is off, so clicks are silent.", ["Turn on", () => setSound(true)]); } }
const sticky = () => view === "learn" ? !!(step().hand || step().hands || step().ownHand) : view === "play" && keepKeys;
function clickPad(p) {
  clicked();
  if (!CHORD_PADS.includes(p)) { player.padDown(p); setTimeout(() => player.padUp(p), 120); return; }
  if (player.pads.includes(p)) { player.padUp(p); return; }
  const group = TOP_PADS.includes(p) ? TOP_PADS : p === 39 ? [] : [36, 37, 38];
  for (const o of player.pads.slice()) if (group.includes(o)) player.padUp(o);
  player.padDown(p);
}
const padBtn = {}, padBox = $("#pads");
for (const row of [[44, 45, 46, 47, 0, 48, 49, 50, 51], [36, 37, 38, 39, 0, 40, 41, 42, 43]]) for (const p of row) {
  if (!p) { el("i", "", padBox); continue; }
  const b = el("button", "pad" + (PADFIELD[p] ? "" : " drum"), padBox, PADNAME[p]); if (PADWORD[p]) el("small", "", b, PADWORD[p]);
  if (PADFIELD[p]) { b.style.setProperty("--c", FIELD[PADFIELD[p]][0]); b.style.setProperty("--t", INK[FIELD[PADFIELD[p]][1]]); b.setAttribute("aria-pressed", "false"); }
  b.addEventListener("pointerdown", e => { if (e.button) return; e.preventDefault(); clickPad(p); });
  b.addEventListener("click", e => { if (e.detail === 0) clickPad(p); }); padBtn[p] = b;
}
const keyEl = makeKeys($("#keys"), true);

function html(chord) {
  const ac = s => s.replace(/[\u266d\u266f]/g, x => `<span class="ac">${x}</span>`);
  if (chord.kind !== "chord") return `<span class="nm">${ac(chord.name)}</span>`;
  return `<span class="nm">${ac(chord.rootName)}${Q[chord.q].name ? `<span class="q">${ac(Q[chord.q].name)}</span>` : ""}${chord.over ? `<span class="ov">${chord.q === "69" ? " over " : "/"}${ac(chord.over)}</span>` : ""}</span>`;
}
const spoken = s => s.replace(/\u266d/g, " flat").replace(/\u266f/g, " sharp");
const nameIn = (n, c) => c && c.kind === "chord" && c.pcs.includes(mod12(n)) ? noteInChord(mod12(n), c.root, Q[c.q]) : plainNote(n);
function wordsFor(c) {
  if (!c) return "";
  if (c.kind === "one") return "One note. Press a chord pad, or add two more keys.";
  if (c.kind === "two") return `Two notes, ${INTERVAL_WORDS[c.iv]} apart. A third note makes a chord.`;
  if (c.kind === "many") return "This mix has no common name. If you like it, it is right.";
  return Q[c.q].words;
}
const list = a => a.length < 2 ? a.join("") : a.slice(0, -1).join(", ") + " and " + a[a.length - 1];
function moveText(m, a, b) {
  const s = [];
  if (m.stay.length) s.push(`${list(m.stay.map(n => nameIn(n, b)))} ${m.stay.length > 1 ? "stay" : "stays"}.`);
  for (const [x, y] of m.moves) s.push(`${nameIn(x, a)} ${y > x ? "rises" : "falls"} to ${nameIn(y, b)}.`);
  if (m.fresh.length) s.push(`${list(m.fresh.map(n => nameIn(n, b)))} ${m.fresh.length > 1 ? "are" : "is"} new.`);
  if (m.gone.length) s.push(`${list(m.gone.map(n => nameIn(n, a)))} ${m.gone.length > 1 ? "leave" : "leaves"}.`);
  return s.join(" ");
}
let lastBig = "", lastMoves = null, lastHist = "";
function drawBig(box, c, live, withWords) {
  const key = c ? c.kind + c.name : "";
  if (box.dataset.k !== key) {
    box.dataset.k = key; box.innerHTML = c ? html(c) : `<span class="nm">${box.dataset.empty}</span>`; const p = el("p", "", box, c ? wordsFor(c) : box.dataset.hint); if (withWords) p.id = "words";
    const n = c ? c.name.replace(/[\u266d\u266f]/g, "").length : 0;
    box.className = !c || c.kind === "many" ? "rest" : c.kind === "two" ? "long" : n > 5 ? "long" : "";
  }
  box.classList.toggle("done", !live && !!c);
}
function drawField(c) {
  const f = view === "controls" || !c || c.kind !== "chord" ? FIELD.none : FIELD[Q[c.q].field];
  document.body.style.setProperty("--field", f[0]); document.body.classList.toggle("lite", !!f[1]);
}
function drawSide(c) {
  const h = reader.history, last = h[h.length - 1], prev = h[h.length - 2], s = $("#side");
  const isLast = last && c && sameChord(last.chord, c), m = isLast && prev ? voiceMoves(prev.notes, last.notes) : null;
  const key = c && c.kind === "chord" ? c.name + JSON.stringify(m) : ""; if (s.dataset.k === key) return; s.dataset.k = key; s.textContent = ""; lastMoves = m;
  if (key) {
    const nn = el("div", "nn", s); c.noteNames.forEach((n, i) => { const b = el("b", i ? "" : "r", nn); b.innerHTML = n.replace(/[\u266d\u266f]/g, x => `<span class="ac">${x}</span>`); });
    if (m) el("p", "", s, moveText(m, prev.chord, last.chord)); else if (!prev) el("p", "", s, "Play a second chord. Then you see which notes stay and which ones move.");
    if (c.rootName.includes(FLAT)) el("p", "aka", s, `The screen of the keyboard writes ${SHARP_NAMES[c.root]} for ${c.rootName}.`);
  }
  drawArcs(m);
}
function drawArcs(m) {
  const g = $("#arcs"), box = $("#keys"), W = box.clientWidth; g.textContent = ""; g.setAttribute("viewBox", `0 0 ${W} 32`); if (!m || view === "controls") return;
  const x = n => { const k = keyEl[n]?.k; return k ? k.offsetLeft + k.offsetWidth / 2 : null; }, ns = "http://www.w3.org/2000/svg";
  const put = (t, a) => { const e = document.createElementNS(ns, t); for (const k in a) e.setAttribute(k, a[k]); g.append(e); };
  for (const n of m.stay) { const c = x(n); if (c !== null) put("circle", { cx: c, cy: 25, r: 5 }); }
  for (const [a, b] of m.moves) { const p = x(a), q = x(b); if (p === null || q === null) continue; const h = Math.max(2, 20 - Math.abs(q - p) * .12), d = q > p ? 1 : -1; put("path", { d: `M${p} 28Q${(p + q) / 2} ${h - 10} ${q - d * 3} 22` }); put("path", { class: "h", d: `M${q} 31l${-d * 11} -4l${d * 7} -8z` }); }
}
function drawHist() {
  const h = reader.history, key = h.map(e => e.chord.name).join("|"); if (key === lastHist && $("#hist").childElementCount) return; lastHist = key; const b = $("#hist"); b.textContent = "";
  h.forEach(e => { const k = el("button", "", b); k.innerHTML = html(e.chord); const f = FIELD[Q[e.chord.q].field]; k.style.setProperty("--c", f[0]); k.style.setProperty("--t", INK[f[1]]); k.setAttribute("aria-label", "Hear " + spoken(e.chord.name) + " again"); k.onclick = () => { clicked(); replay(e); }; });
  for (let i = h.length; i < 8; i++) el("span", "", b); if (!h.length) { b.textContent = ""; el("p", "", b, "Your last eight chords stay here. Click one to hear it again."); for (let i = 0; i < 5; i++) el("span", "", b); }
}
let replayEnd = null;
function replay(e, ms = 1500) {
  if (replayEnd) replayEnd(); letGo(); reader.quiet = true; reader.newEpisode(clock());
  for (const n of e.notes) hear([0x90, n, 84], true); if (e.bass !== undefined) hear([0x91, e.bass, 84], true);
  const stop = () => { clearTimeout(t); replayEnd = null; for (const n of e.notes) hear([0x80, n, 0], true); if (e.bass !== undefined) hear([0x81, e.bass, 0], true); paint(); reader.quiet = false; }, t = setTimeout(stop, ms); replayEnd = stop;
}

let targets = { keys: [], pads: [], names: {} };
function drawKeys(map, o) {
  const c = o.chord && o.chord.kind === "chord" ? o.chord : null, on = new Set(o.notes);
  for (const n in map) {
    const i = +n, { k, t } = map[n], s = o.live && on.has(i), p = o.keys.has(i), w = map === keyEl && targets.keys.includes(i), r = s && c && mod12(i) === c.root;
    const cls = "k " + (WHITE.includes(i % 12) ? "w" : "b") + (s ? " s" : "") + (r ? " r" : "") + (p ? " p" : "") + (w ? " want" : "");
    if (k.className !== cls) k.className = cls;
    const x = s || p ? nameIn(i, c) : w ? targets.names[i] || plainNote(i) : i % 12 === 0 ? "C" : ""; if (t.textContent !== x) { t.textContent = x; }
    t.style.opacity = s || p || w ? 1 : .5;
  }
}
function drawPads(o) { for (const p in padBtn) { const b = padBtn[p], on = o.pads.has(+p); b.classList.toggle("on", on); if (PADFIELD[p]) b.setAttribute("aria-pressed", on); b.classList.toggle("want", (targets.pads.includes(+p) || (+p === 43 && done && !!port && view === "learn")) && !on); } }
function drawHelp() {
  const h = $("#help"); let t;
  if (view === "learn" && sticky()) t = port ? "With the mouse, click the marked keys one by one. They stay down." : "Click the marked keys one by one. They stay down. Click again to let go.";
  else if (view === "learn") t = "With the mouse, click the pad first and then the key.";
  else t = port ? "Press Escape to clear a note that hangs." : "Click a pad, then a key. Or type: 1 to 8 are pads, letters are keys.";
  h.textContent = t; $("#keep").hidden = view !== "play";
  for (const n in codeOf) { const e = keyEl[n]?.k.querySelector("em"); if (e) e.textContent = port ? "" : (layoutNames[codeOf[n]] || (codeOf[n] === "Semicolon" ? ";" : codeOf[n].slice(3))); }
}

/* ---- Learn ---- */
let lesson = Math.min(7, store.get("lesson", 0)), stepNo = 0, progress = 0, done = false, wasMatch = "", nearly = false, own = [];
const step = () => LESSONS[lesson].steps[stepNo], seen = new Set(store.get("seen", []));
/* With the mouse, keys that the next chord shares stay down, as fingers would. */
const shares = k => !!k && !player.pads.length && k.filter(n => player.keys.includes(n)).length >= 2;
function openStep(l, s) {
  const to = LESSONS[l].steps[s], keep = l === lesson && s === stepNo + 1 && shares(to.hands ? to.hands[0] : to.hand);
  if (!s && !state.live) reader.shown = null;
  if (l !== lesson) own = l === 7 ? own : []; lesson = l; stepNo = s; progress = 0; done = false; nearly = false; wasMatch = "stale"; if (!keep) letGo(); store.set("lesson", l); seen.add(l); store.set("seen", [...seen]);
  if (step().collect) own = []; drawLearn(); aim(); drawHelp(); wake();
}
const chips = () => { const s = step(); if (s.labels) return s.labels; if (s.seq && s.seq.length > 1) return s.seq.map(([r, q]) => makeChord(r, q)); if (s.collect || s.own) return [0, 1, 2, 3].map(i => own[i] ? own[i].chord : ""); return null; };
function drawLearn() {
  const L = LESSONS[lesson], s = step(), ix = $("#index");
  if (!ix.childElementCount) LESSONS.forEach((x, i) => { const b = el("button", "", ix, x.title); b.dataset.n = i + 1; b.onclick = () => openStep(i, 0); });
  [...ix.children].forEach((b, i) => { b.setAttribute("aria-current", i === lesson); b.classList.toggle("seen", seen.has(i)); });
  $("#sheet h2").textContent = L.title; $("#sheet .ear").textContent = L.ear; $("#say").textContent = s.say;
  const a = $("#after"); a.textContent = ""; if (done) { el("b", "", a, "There it is. "); a.append(s.after); } else if (nearly) a.textContent = "These are the right notes. Now try the marked keys, so that your hand moves less.";
  const cs = chips(), cb = $("#sheet .chips"); cb.hidden = !cs; cb.textContent = "";
  if (cs) cs.forEach((c, i) => {
    const ok = i < progress || done || (s.collect && !!own[i]), e = el(s.own && own[i] ? "button" : "span", ok ? "d" : i === progress ? "n" : "", cb); if (typeof c === "object") { e.innerHTML = html(c); if (ok) { const f = FIELD[Q[c.q].field]; e.style.setProperty("--c", f[0]); e.style.setProperty("--t", INK[f[1]]); } } else e.innerHTML = c ? `<span class="nm">${c.replace(/ /g, "&ensp;")}</span>` : "&ensp;";
    if (s.own && own[i]) e.onclick = () => { clicked(); replay(own[i]); };
  });
  const last = stepNo === L.steps.length - 1, go = $("#next"); go.textContent = done ? (last ? (lesson < 7 ? "Next lesson" : "Play freely") : "Next step") : "Skip this step"; go.classList.toggle("quiet", !done);
  $("#turn").hidden = !port; $("#back").hidden = !stepNo; const ex = $("#extra"); ex.hidden = !(lesson === 7); ex.textContent = s.own ? (tune ? "Stop my four chords" : "Hear my four chords") : beat ? "Stop the rhythm" : "Start the rhythm";
  if (s.own && own.length < 4) ex.hidden = true;
  const st = $("#sheet .steps"); st.textContent = ""; L.steps.forEach((_, i) => el("i", (i < stepNo || (i === stepNo && done) ? "d" : "") + (i === stepNo ? " c" : ""), st)); st.setAttribute("aria-label", `Step ${stepNo + 1} of ${L.steps.length}`);
}
function aim() {                                       /* which keys and pads are marked */
  targets = { keys: [], pads: [], names: {} }; if (view !== "learn") return;
  const s = step(), P = { maj: MAJ, min: MIN, sus4: SUS };
  if (s.ownHand) { const e = own[0] || { chord: makeChord(0, "maj") }; const v = voicing(60 + (e.chord.root > 6 ? e.chord.root - 12 : e.chord.root), e.chord.q).notes; targets.keys = v; v.forEach(n => targets.names[n] = nameIn(n, e.chord)); s.hand = v; return; }
  if (done && !s.seq) { targets.keys = s.hands ? s.hands[s.hands.length - 1] : s.hand || s.keys || []; targets.names = s.names || {}; targets.pads = s.pads || []; return; }
  if (s.hands) targets.keys = s.hands[Math.min(progress, s.hands.length - 1)];
  else if (s.hand) targets.keys = s.hand;
  else if (s.seq && !done) { const [r, q] = s.seq[Math.min(progress, s.seq.length - 1)]; targets.keys = s.keys.filter(k => mod12(k) === r); targets.pads = [P[q]]; }
  else { targets.keys = done ? [] : s.keys || []; targets.pads = done ? [] : s.pads || []; }
  targets.names = s.names || {};
}
const isShape = (a, b) => a.length === b.length && (a[0] - b[0]) % 12 === 0 && a.every((n, i) => n - a[0] === b[i] - b[0]);
const isNotes = (a, b) => { const x = new Set(a.map(mod12)), y = new Set(b.map(mod12)); return x.size === y.size && [...x].every(p => y.has(p)); };
function check(o) {
  if (done) return; const s = step(), c = o.live && o.chord.kind === "chord" ? o.chord : null; let hit = false, id = "";
  if (s.rhythm) { if (beat || clock() - rhythmSeen < 1500) finish(); return; }
  if (s.hand || s.hands) {
    const want = s.hands ? s.hands[progress] : s.hand, h = o.handKeys; id = h.join();
    if (h.length && isNotes(h, want)) { const strict = lesson === 6; if (!strict || isShape(h, want)) hit = true; else if (!nearly) { nearly = true; drawLearn(); } } else if (nearly && !h.length) { nearly = false; drawLearn(); }
  } else if (c) {
    id = c.root + c.q + reader.epStart;
    if (s.chord) hit = c.root === s.chord[0] && c.q === s.chord[1];
    else if (s.seq) hit = c.root === s.seq[progress][0] && c.q === s.seq[progress][1];
    else if (s.collect) { if (id !== wasMatch && clock() - reader.shownAt > 160 && !own.some(x => x.id === id)) { own.push({ id, chord: c, notes: o.notes.slice(), bass: o.bass }); wasMatch = id; if (own.length === 4) finish(); else drawLearn(); } return; }
    else if (s.own && own.length === 4 && !tune) hit = c.name === own[progress].chord.name;
  }
  if (!id) { wasMatch = ""; return; }
  if (!hit || id === wasMatch) return; wasMatch = id;
  const n = s.hands ? s.hands.length : s.seq ? s.seq.length : s.own ? 4 : 1; progress++; nearly = false;
  if (progress >= n) finish(); else { if (sticky()) { clearTimeout(check.t); const at = progress; check.t = setTimeout(() => { if (progress === at && player.keys.length && !shares(s.hands && s.hands[at])) letGo(); }, 900); } drawLearn(); aim(); }
}
function finish() { done = true; progress = 9; drawLearn(); aim(); wake(); }
function next() { if (stepNo < LESSONS[lesson].steps.length - 1) openStep(lesson, stepNo + 1); else if (lesson < 7) openStep(lesson + 1, 0); else show("play"); }

/* ---- a small rhythm and the player's own four chords, from the computer ---- */
let beat = null, tune = null;
const PAT = [[36, 42], [], [42], [], [38, 42], [], [42], [36], [36, 42], [], [42], [], [38, 42], [], [42, 37], []], BPM = 88;
function startBeat() {
  if (!synth.on) setSound(true); synth.start(); if (beat || !synth.ctx) return;
  beat = { i: 0, at: synth.ctx.currentTime + .12, id: setInterval(() => {
    while (beat && beat.at < synth.ctx.currentTime + .15) {
      const s = beat.i % 16; for (const d of PAT[s]) synth.drum(d, d === 42 ? 46 : d === 37 ? 40 : 88, beat.at);
      if (s === 0 && tune) { const e = own[tune.i++ % 4], wait = (beat.at - synth.ctx.currentTime) * 1000; setTimeout(() => tune && replay(e, 60000 / BPM * 3.7), Math.max(0, wait)); }
      beat.i++; beat.at += 15 / BPM;
    }
  }, 40) };
}
function stopBeat() { if (beat) clearInterval(beat.id); beat = null; tune = null; }
$("#extra").onclick = () => {
  if (step().own) { if (tune) { tune = null; if (replayEnd) replayEnd(); } else { tune = { i: 0 }; if (beat) { stopBeat(); tune = { i: 0 }; } startBeat(); } }
  else beat ? stopBeat() : startBeat(); drawLearn(); wake();
};
$("#next").onclick = next; $("#back").onclick = () => openStep(lesson, stepNo - 1);

/* ---- Controls ---- */
const ctl = {}, angle = {}; let selected = null, panelKeys = null;
function buildPanel() {
  const P = $("#panel"), X = v => v / 1262 * 100 + "%", Y = v => v / 545 * 100 + "%";
  const put = (id, cls, x, y, w, h, text) => { const e = el(id ? "button" : "div", cls, P); Object.assign(e.style, { left: X(x), top: Y(y), width: X(w), height: h === "sq" ? "auto" : Y(h) }); if (h === "sq") e.style.aspectRatio = "1"; if (text) e.innerHTML = text; if (id) { ctl[id] = e; e.setAttribute("aria-label", TELL[id][0]); e.addEventListener("click", () => { tell(id); flash(id); }); } return e; };
  put("pitch", "c whl", 24, 24, 40, 172); put("mod", "c whl", 80, 24, 40, 172); put(0, "lab", 14, 202, 60, 20, "PITCH"); put(0, "lab", 70, 202, 60, 20, "MOD"); ctl.pitch.style.setProperty("--v", .5);
  put("pedal", "c", 24, 322, 96, 44, "Pedal"); put("screen", "scr", 148, 20, 172, 176);
  [["b102", "KNOB<br>BANK"], ["b103", "FADER<br>BANK"], ["b104", "&lt;"], ["b105", "&gt;"], ["b106", "OCTAVE<br>-"], ["b107", "OCTAVE<br>+"]].forEach(([id, t], i) => put(id, "c", 160 + i % 2 * 76, 210 + (i >> 1) * 56, 70, 46, t));
  for (let i = 0; i < 8; i++) { put(0, "lab", 344 + i * 68, 18, 60, 20, "K" + (i + 1)); put("k" + (i + 1), "c knob", 349 + i * 68, 46, 50, "sq"); }
  [44, 45, 46, 47, 48, 49, 50, 51, 36, 37, 38, 39, 40, 41, 42, 43].forEach((p, i) => { const e = put("p" + p, "c", 344 + i % 8 * 68, 140 + (i >> 3) * 72, 62, 62, PADNAME[p]); e.style.fontSize = "17px"; e.addEventListener("click", () => { if (!PADFIELD[p]) clickPad(p); }); });
  put(0, "lab", 344, 288, 266, 20, "chord pads"); put(0, "lab", 616, 288, 266, 20, "drum pads");
  for (let i = 0; i < 4; i++) { put("f" + (i + 1), "c fad dunno", 928 + i * 82, 24, 34, 190); put(0, "lab", 910 + i * 82, 220, 70, 20, ["Fader 1", "Fader 2", "Fader 3", "Fader 4"][i]); }
  [["b108", "ARP"], ["b109", "NOTE<br>REPEAT"], ["b110", "SCALE"], ["b111", "CHORD"], ["b112", "GLOBE"], ["b113", "BT"], ["b114", "PATCH"], ["b115", "PARA"], ["b116", "FX"], ["b117", "SEQ"], ["b118", "SEQ<br>PLAY"], ["b119", "SEQ<br>REC"]].forEach(([id, t], i) => put(id, "c", 902 + i % 6 * 58, 264 + (i / 6 | 0) * 54, 54, 46, t));
  const k = el("div", "keys", P); Object.assign(k.style, { left: X(18), right: X(18), top: Y(388), bottom: Y(14) }); k.addEventListener("pointerdown", () => tell("keys")); ctl.keys = k; panelKeys = makeKeys(k, false);
}
function tell(id) { const t = TELL[id]; if (!t) return; if (selected) ctl[selected]?.classList.remove("sel"); selected = id; ctl[id]?.classList.add("sel"); const b = $("#tell"); b.textContent = ""; el("h2", "", b, t[0]); const d = el("div", "", b); el("p", "", d, t[1]); if (t[2]) el("p", "", d, t[2]); }
const timers = {};
function flash(id, ms = 260) { const e = ctl[id]; if (!e || id === "keys") return; e.classList.add("lit"); clearTimeout(timers[id]); timers[id] = setTimeout(() => e.classList.remove("lit"), ms); }
function touch(id, c) {
  const e = ctl[id]; if (!e) return;
  if (c.v !== undefined) e.classList.remove("dunno"), e.style.setProperty("--v", c.v);
  if (c.turn) { angle[id] = (angle[id] || 0) + c.turn * 15; e.style.setProperty("--a", angle[id] + "deg"); } else if (c.pos != null) e.style.setProperty("--a", (c.pos - 64) * 2.1 + "deg");
  if (c.silent) { if (!c.on) e.classList.remove("lit"); return; }
  if (c.on === 1) { clearTimeout(timers[id]); e.classList.add("lit"); } else if (c.on === 0) { e.classList.remove("lit"); return; } else flash(id, 700);
  if (view === "controls" && !(id === "keys" && selected && selected[0] === "p" && reader.held().length)) tell(id);
}

/* ---- views and the clock ---- */
function show(v) {
  view = v; letGo(); for (const x of ["play", "learn", "controls"]) $("#tab-" + x).setAttribute("aria-selected", x === v);
  $("#play").hidden = v !== "play"; $("#learn").hidden = v !== "learn"; $("#ctl").hidden = v !== "controls"; $("#inst").hidden = v === "controls";
  if (v !== "learn") { stopBeat(); if (replayEnd) replayEnd(); } if (v === "learn") openStep(lesson, stepNo); aim(); drawHelp(); $("#side").dataset.k = "?"; wake();
}
function paint() {
  const o = state = reader.read(); const c = o.chord; drawField(c);
  if (view === "controls") { drawKeys(panelKeys, o); const s = ctl.screen, k = c ? c.name : ""; if (s.dataset.k !== k) { s.dataset.k = k; s.innerHTML = c && c.kind === "chord" ? html(c) : ""; } return; }
  drawKeys(keyEl, o); drawPads(o); $("#bassn").textContent = o.bass !== undefined && o.live ? "Bass: " + nameIn(o.bass, c) : "";
  if (view === "play") { drawBig($("#big"), c, o.live, true); drawSide(c); drawHist(); } else { drawBig($("#hear"), c, o.live); drawSide(c); check(o); }
  $("#arcs").style.opacity = view === "play" || o.live ? 1 : 0;
}
let due = 0;
function wake() { if (!due) due = setTimeout(() => { due = 0; paint(); }, 9); }      /* a chord arrives as several messages within a few milliseconds */
setInterval(paint, 120);

const typed = new Map();
addEventListener("keydown", e => {
  if (e.ctrlKey || e.metaKey || e.altKey || e.target.matches?.("input")) return;
  if (e.key === "Escape") { stopBeat(); if (replayEnd) replayEnd(); letGo(); reader.reset(); synth.silence(); if (view === "learn") drawLearn(); wake(); return; }
  if (e.key === "Enter" && view === "learn" && !e.target.matches?.("button")) { next(); return; }
  const n = CODES[e.code], p = PADKEY[e.code]; if (n === undefined && p === undefined) return; e.preventDefault(); if (e.repeat || typed.has(e.code)) return; synth.on && synth.start(); clicked();
  if (n !== undefined) { if (/^\p{L}$|^;$/u.test(e.key)) { const k = e.key.toUpperCase(); if (layoutNames[e.code] !== k) { layoutNames[e.code] = k; drawHelp(); } } typed.set(e.code, n); if (sticky() && player.keys.includes(n)) { player.keyUp(n); return; } player.keyDown(n, 92); }
  else { typed.set(e.code, p); if (!typed.pads) { typed.pads = true; for (const x of player.pads.slice()) player.padUp(x); } player.padDown(p); }
});
addEventListener("keyup", e => { if (!typed.has(e.code)) return; const n = typed.get(e.code); typed.delete(e.code); if (CODES[e.code] !== undefined) { if (!sticky()) player.tapUp(n); } else { player.padUp(n); if (![...typed.keys()].some(c => PADKEY[c])) typed.pads = false; } });
addEventListener("blur", () => { typed.clear(); typed.pads = false; letGo(); });
addEventListener("resize", () => { $("#side").dataset.k = "?"; wake(); });

$("#snd").onclick = () => setSound(!synth.on); $("#conn").onclick = () => connect(); $("#vol").value = synth.level = store.get("volume", .7); $("#vol").oninput = e => { synth.volume(+e.target.value); store.set("volume", synth.level); };
$("#keep").onclick = () => { keepKeys = !keepKeys; $("#keep").setAttribute("aria-checked", keepKeys); if (!keepKeys) letGo(); };
for (const x of ["play", "learn", "controls"]) $("#tab-" + x).onclick = () => show(x);
buildPanel(); synth.start(); setSound(true, true); showPort(); show("play");
navigator.keyboard?.getLayoutMap?.().then(m => { for (const c in CODES) { const k = m.get(c); if (k) layoutNames[c] = k.toUpperCase(); } drawHelp(); }).catch(() => {});
if (navigator.requestMIDIAccess) navigator.permissions?.query({ name: "midi" }).then(p => { if (p.state === "granted") connect(true); }).catch(() => {});

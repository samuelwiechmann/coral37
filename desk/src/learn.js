"use strict";
/* Learn: two courses, one step at a time. A step is a function that looks at what is there now, and gives what the player
 * does next: [text, control to mark]. When it gives nothing, the step is done. So a step never blocks, it can begin
 * anywhere, and a strange action only changes what it says next. The page (app.js) feeds the hands and the state of the
 * program, and draws what look() gives. *name* in a text: the name of a control.
 * Controls: b0..b17 a button, p0..p15 a pad, n0..n7 a knob, f0..f3 a fader, k0..k36 a key, keys, drums, #id in the page. */
const Learn = (() => {
  const B = { "KNOB BANK": 0, "FADER BANK": 1, "<": 2, ">": 3, ARP: 6, "NOTE REPEAT": 7, SCALE: 8, CHORD: 9, GLOBE: 10, PATCH: 12, PARA: 13, FX: 14, SEQ: 15, "SEQ PLAY": 16, "SEQ REC": 17 };
  const ROWS = ["Chords", "Bass", "Layer", "Drums"], PAT = "ABCDEFGH", chordPad = (p) => p % 8 < 4, DIGIT = [1, 2, 3, 4, 0, 0, 0, 0, 5, 6, 7, 8];
  /* the four chords, A minor, F, C and G: the pad, its name, the key, and both on the computer's own keyboard. The keys have no
   * names in the texts, because the letters in the drawing are those of the computer's keyboard */
  const FOUR = [[1, "MIN", 21, "2", "H"], [2, "MAJ", 17, "3", "F"], [2, "MAJ", 12, "3", "A"], [2, "MAJ", 19, "3", "G"]];
  const pretty = (s) => s.toLowerCase().replace(/(^|\s)[a-z]/g, (x) => x.toUpperCase());

  /* ---- what a step can say ---- */
  const press = (c, n, then = "") => [`${c.plain ? "Click" : "Press"} *${n}*${c.plain ? " in this page" : ""}.${then && " " + then}`, "b" + B[n]];
  const turn = (c, k, then) => [`${c.has("knob") ? `Turn *K${k}*` : `Put the mouse on *K${k}* and scroll`}${then}`, "n" + (k - 1)];
  const typed = (c, kind, t) => c.has(kind) ? "" : ` On the computer keyboard: ${t}.`;
  /* the way back to the main screen: the button that opened a page closes it */
  const home = (c) => {
    const m = c.s.mode; if (m === "home") return null;
    const by = { GLOBAL: "GLOBE", EFFECTS: "FX", SOUND: "PARA", round: "SEQ REC" }[m];
    return by ? press(c, by, "This page closes.") : press(c, "PATCH", "The main screen comes back.");
  };
  /* the pads can be chords and drums, notes, steps or patterns */
  const usual = (c) => c.s.pads[1][0] === "MIN" ? null : c.s.mode === "home" ? press(c, "CHORD", "The pads become chords and drums again.") : home(c);
  const seq = (c) => {
    if (c.s.seq) return c.s.seq; const k = c.s.knobs, p = k[2][1] === "Song" ? 8 : Math.max(0, PAT.indexOf(k[2][1])), full = Array(8).fill(0);
    if (p < 8) full[p] = k[6][0] === "KEY" && k[6][1] !== "-" ? 1 : 0;                       /* a program before 0.12 says less */
    return { pat: p, full, rec: c.s.leds[17], count: 0, play: c.s.leds[16], bars: 0, trk: Math.max(0, ROWS.indexOf(k[3][1])), ev: null, song: [], songplay: p === 8 ? c.s.leds[16] : 0 };
  };
  const inSeq = (c) => {
    const m = c.s.mode; if (m === "SEQUENCER") return null;
    if (m === "PATTERN") return press(c, "PARA", "The page of the patterns comes back.");
    return m === "home" || m === "RHYTHM MACHINE" ? press(c, "SEQ", m === "home" ? "The sequencer opens. It keeps what you play." : "Do this again until the screen shows *SEQUENCER*.") : home(c);
  };
  const patPad = (c, i) => { const at = c.s.pads.findIndex((p) => p[0] === PAT[i]); return at >= 0 ? at : i + (i > 3 ? 4 : 0); };
  const toPattern = (c, i, then = "") => seq(c).pat > 7 ? turn(c, 3, ` to the left, until the screen shows pattern *${PAT[i]}*.`)       /* on the page of the song, a pad adds */
    : c.s.pads.some((p) => p[0] === PAT[i]) ? [`Press the pad *${PAT[i]}*.${then && " " + then}`, "p" + patPad(c, i)]
    : turn(c, 3, ` until the screen shows pattern *${PAT[i]}*.${then && " " + then}`);
  const toRow = (c, r) => turn(c, 4, ` to the ${seq(c).trk > r ? "left" : "right"}, until the row *${ROWS[r]}* is marked.`);
  /* hold a pad, then a key: only the one that is needed now is marked */
  const chord = (c, i, lead = "") => {
    const [p, pn, k, pt, kt] = FOUR[i % 4], n = `${lead}Chord ${i + 1} of 4: `;
    if (c.keys.size && c.n.sounding) { const x = FOUR[i + 1]; return [i < 3 ? `${n}count to 4, then let go. Next: *${x[1]}*.` : `${n}count to 4, then let go.`, ""]; }
    return [`${n}${c.pads.has(p) ? `hold *${pn}* and press the marked key.` : `hold *${pn}*. Then press the key that gets the mark.`}${typed(c, "pad", `hold ${pt} and press ${kt}`)}`, c.pads.has(p) ? "k" + k : "p" + p];
  };
  const range = (f) => f ? f.hi - f.lo : 0;

  /* ---- First steps ---- */
  const FIRST = [
    { do: (c) => c.n.keys ? null : [c.has("key") ? "Press any key." : "Click any key in the drawing. You can also press the letter A on the computer keyboard.", "keys"],
      said: (c) => c.s.sound && c.s.mode !== "round" ? `This is the sound ${pretty(c.s.sound)}.` : "You play music now." },
    { do: (c) => c.n.chords ? null : usual(c) ?? (c.held(chordPad) ? ["Hold the pad. Now press any key.", "keys"] : [`Hold the pad *MIN*. Then press any key.${typed(c, "pad", "hold 2 and press D")}`, "p1"]),
      said: "This is a chord: one key plays some notes that fit together." },
    { do: (c) => {
        if (c.m.at === undefined && c.s.sound !== c.b.sound) c.m.at = c.n.keys;
        return c.m.at !== undefined ? c.n.keys > c.m.at ? null : [`The sound is now ${pretty(c.s.sound)}. Press any key.`, "keys"] : home(c) ?? press(c, ">", "The sound changes. *<* goes back.");
      }, said: "*K4* does the same as *<* and *>*." },
    { do: (c) => c.n.drums > 3 ? null : usual(c) ?? (c.n.drums ? ["Press some more of these pads. Each pad is a drum.", "drums"] : [`Press the pad *KICK*.${typed(c, "pad", "press V")}`, "p4"]),
      said: "You play the drums by hand. A harder hit is louder." },
    { do: (c) => {
        const i = c.s.faders.findIndex((f) => f[0] === "Filter"), f = c.n.fad[i], play = c.s.leds[16], moved = range(f) >= 40;
        if (moved && f.v > 8) return [`Move fader ${i + 1} down again. The clear sound comes back.`, "f" + i];
        if (moved) return play ? press(c, "SEQ PLAY", "The beat stops.") : null;
        return home(c) ?? (!play ? press(c, "SEQ PLAY", "A beat starts.") : i < 0 ? press(c, "FADER BANK", "The faders get their effects back.") : [`Move fader ${i + 1} up slowly. Listen to the beat.`, "f" + i]);
      }, said: "A fader adds an effect. At the bottom, it does nothing." },
    { do: (c) => {
        const k = c.s.knobs[7]; if (k[0] === "COLORS") { c.m.was ??= k[1]; if (k[1] !== c.m.was) c.m.did = true; }
        if (c.m.did) return c.s.mode === "GLOBAL" ? press(c, "GLOBE", "On the keyboard's own screen, the four fields at the bottom belong to *K5*, *K6*, *K7* and *K8*, from left to right.") : null;
        if (c.s.mode !== "GLOBAL") return home(c) ?? press(c, "GLOBE", "A page with settings opens.");
        return k[0] === "COLORS" ? turn(c, 8, " to change the colours. In this page, the name and the value of each knob are directly below it.") : turn(c, 4, " to the left, until you see *Pads, colors*.");
      }, said: "The four fields at the bottom of the screen always belong to *K5* to *K8*." },
    { do: (c) => {
        const r = c.s.round, n = r ? r.n : c.n.keys, d = r ? r.d : c.n.drums;
        if (c.s.mode !== "round") return home(c) ?? press(c, "SEQ REC", "The round opens. It repeats what you play.");
        return n < 3 ? [n ? "Press some more keys. Every key fits." : "Press any key. The note comes back again and again.", "keys"] : d < 2 ? ["Press *KICK* and *SNARE*.", d ? "p5" : "p4"] : null;
      }, said: "This is a loop. It has eight steps, and it plays by itself." },
    { do: (c) => {
        const r = c.s.round, n = r ? r.n + r.d : 1, m = c.s.mode, q = c.s.seq;
        if (c.m.kept || m === "SEQUENCER" && c.m.in) { c.m.kept = true; return m === "SEQUENCER" && (q ? q.play : c.s.leds[16]) ? press(c, "SEQ PLAY", `Your loop is now pattern *${PAT[seq(c).pat] ?? "A"}*. It stops, and you can play it again later.`) : null; }
        if (m === "round") { c.m.in = true; return !n ? ["Press some keys. The round is empty.", "keys"] : q && q.full.every((x) => x) ? press(c, "SEQ REC", "All patterns are full, so this round cannot be kept.") : press(c, "SEQ", "The keyboard keeps your loop."); }
        return c.m.in && q && q.full.every((x) => x) ? null : home(c) ?? press(c, "SEQ REC", "The round opens.");
      }, said: (c) => c.m.kept ? "*SEQ PLAY* plays and stops what you kept." : "Now you know the round." },
  ];

  /* ---- Your first song ---- */
  const ends = (c, q, text) => q.rec ? press(c, "SEQ REC", text) : null, partA = (c) => c.keep.a ?? 0, partB = (c) => c.keep.b ?? 1;
  const added = (c, i) => { const e = seq(c).ev, b = c.b.seq?.ev; return e && b ? (i === undefined ? e[0] + e[1] + e[2] > 0 || c.n.recDrums > 1 : e[i] > (c.b.seq.pat === seq(c).pat ? b[i] : 0)) : c.n.recKeys > 0; };
  const songPage = (c, q) => q.pat < 8 ? turn(c, 3, " to the right, until the screen shows the song.") : null;
  /* on the page of the song, SEQ PLAY first stops a pattern that still plays */
  const playSong = (c, q, then) => inSeq(c) ?? songPage(c, q) ?? (q.songplay ? null : press(c, "SEQ PLAY", then));
  const ORDER = [0, 0, 1, 0];
  const SONG = [
    { do: (c) => c.n.chordsUp > 3 ? null : usual(c) ?? chord(c, c.n.chordsUp, c.n.chords ? "" : "These four chords sound good together. "),
      said: "You played A minor, F, C and G. Many songs use these four chords." },
    { do: (c) => {                                                      /* SEQ PLAY plays a full pattern, but a beat when the pattern is empty */
        const q = seq(c), free = q.full.indexOf(0), full = q.pat > 7 || q.full[q.pat], on = c.s.leds[16], own = q.play || q.songplay;
        if (on && !own && !full || on && free < 0) return null;
        if (full && free >= 0) return inSeq(c) ?? ends(c, q, "The recording ends.") ?? toPattern(c, free, "It is empty, so your song begins there.");
        return on ? press(c, "SEQ PLAY", "The music stops.") : home(c) ?? press(c, "SEQ PLAY", "A beat starts. It goes into your song.");
      }, said: "Count with the beat: 1, 2, 3, 4. This is one bar." },
    { do: (c) => {
        const q = seq(c), on = c.s.mode === "SEQUENCER"; if (on && q.rec) { c.m.rec = true; c.m.mine = q.pat; }
        if (on && c.m.rec && !q.rec) { if (added(c)) { c.keep.a = q.pat; return null; } c.m.rec = false; }
        if (!on) return inSeq(c); const free = q.full.indexOf(0);
        if (!q.rec) return (q.pat > 7 || q.full[q.pat]) && q.pat !== c.m.mine && free >= 0 ? toPattern(c, free, "It is empty.") : q.trk ? toRow(c, 0) : press(c, "SEQ REC", `${c.s.leds[16] ? "The recording waits for your first chord." : "The screen counts from 4 to 1."} Play the four chords, one for each bar.`);
        if (q.count) return [c.pads.has(1) ? "After the 1, press the marked key." : "Hold *MIN* now.", c.pads.has(1) ? "k21" : "p1"];
        return c.n.recChords < 4 ? chord(c, c.n.recChords) : press(c, "SEQ REC", "The recording ends.");
      }, said: (c) => `Pattern *${PAT[partA(c)]}* plays round and round.` },
    { do: (c) => {
        const q = seq(c), k = c.s.knobs[5], id = c.s.mode + q.pat + q.trk; if (c.m.id !== id) { c.m.id = id; c.m.was = k[1]; }
        return inSeq(c) ?? ends(c, q, "The recording ends.") ?? (q.pat > 7 ? toPattern(c, partA(c)) : q.trk ? toRow(c, 0) : k[1] !== c.m.was ? null : turn(c, 6, " slowly. The chords get another sound."));
      }, said: "The pattern keeps this sound." },
    { do: (c) => {
        const q = seq(c), a = inSeq(c); if (a) return a;
        if (q.rec) { c.m.rec = true; return q.count ? ["Wait for the 1. Then play some white keys.", ""] : c.n.recKeys > 3 ? press(c, "SEQ REC", "The recording ends. You can also play more first.") : ["Play some white keys, one after the other. They all fit.", "keys"]; }
        if (c.m.rec && added(c, 2)) return null;
        return q.pat > 7 ? toPattern(c, partA(c)) : q.trk !== 2 ? toRow(c, 2) : press(c, "SEQ REC", "Then play a melody with the white keys.");
      }, said: "The melody and the chords now play together." },
    { do: (c) => {
        const q = seq(c), had = c.b.seq?.full ?? q.full, now = q.full.findIndex((x, i) => x && !had[i]); if (now >= 0) { c.keep.b = now; return null; }
        const from = q.pat < 8 && q.full[q.pat] ? q.pat : q.full[partA(c)] ? partA(c) : q.full.indexOf(1), to = q.full.indexOf(0), a = inSeq(c) ?? ends(c, q, "The recording ends."); if (a) return a;
        if (from < 0) return ["There is no pattern yet. Click *Back*, and record one.", ""]; if (to < 0) return ["All patterns are full. Click *Skip*.", ""];
        c.keep.a = from; const x = patPad(c, from), y = patPad(c, to);
        return [`${c.pads.has(x) ? `Hold *${PAT[from]}* down. Press the pad *${PAT[to]}*.` : `Hold the pad *${PAT[from]}*. Then press the pad *${PAT[to]}*.`} This copies the music.${typed(c, "pad", `hold ${DIGIT[x]} and press ${DIGIT[y]}`)}`, "p" + (c.pads.has(x) ? y : x)];
      }, said: (c) => `*${PAT[partA(c)]}* and *${PAT[partB(c)]}* are the same now. Next, you change *${PAT[partB(c)]}*.` },
    { do: (c) => {
        const q = seq(c), a = partA(c), b = partB(c), x = inSeq(c) ?? ends(c, q, "The recording ends."); if (x) return x;
        if (c.n.surprise && q.pat === a) return null;
        if (!c.n.surprise) return q.pat !== b ? toPattern(c, b) : !q.play ? press(c, "SEQ PLAY", `Pattern *${PAT[b]}* plays.`) : press(c, "NOTE REPEAT", "The pattern changes a little.");
        const [t, m] = toPattern(c, a); return [`Listen. ${press(c, "NOTE REPEAT")[0].replace(/\.$/, "")} again for another surprise. If you like it, ${t[0].toLowerCase()}${t.slice(1)}`, m];
      }, said: (c) => `The second part *${PAT[partB(c)]}* is a little different. This makes a song interesting.` },
    { do: (c) => {
        const q = seq(c), x = inSeq(c) ?? ends(c, q, "The recording ends."), n = q.song.length - (c.m.had ??= q.song.length), l = ORDER.map((i) => PAT[i ? partB(c) : partA(c)]); if (n > 3) return null; if (x) return x;
        const y = songPage(c, q); if (y) return y;
        const i = ORDER[Math.max(0, n)] ? partB(c) : partA(c); return [`Press the pads *${l.join("*, *")}*, one after the other. Pad ${Math.max(0, n) + 1} of 4: *${PAT[i]}*.`, "p" + patPad(c, i)];
      }, said: "This is your song: the first part two times, the second part, and the first part again." },
    { do: (c) => {
        const q = seq(c), i = c.s.faders.findIndex((f) => f[0] === "Filter"), f = c.n.fad[i], x = inSeq(c) ?? ends(c, q, "The recording ends."); if (range(f) >= 40) return f.v > 8 ? [`Move fader ${i + 1} down again. The song becomes clear.`, "f" + i] : null; if (x) return x;
        return playSong(c, q, "Your song starts.") ?? (i < 0 ? press(c, "FADER BANK", "The faders get their effects back.") : [`Move fader ${i + 1} up slowly. The song becomes darker.`, "f" + i]);
      }, said: "You play your song by hand now. The faders and the drum pads work while it plays." },
    { do: (c) => {
        const p = c.page, q = seq(c); if (p.saved > c.m0.saved) return p.menu ? ["The sound file is saved. Click *Close*.", "#mShut"] : null; if (p.rec && q.songplay) c.m.on = true;
        if (!p.rec) { c.m.on = false; return p.menu ? ["Click *Record the sound*.", "#mRec"] : q.songplay || q.play ? press(c, "SEQ PLAY", "The music stops. You start it again for the recording.") : ["Click *Your music* at the top of this page. Then click *Record the sound*.", "#music"]; }
        if (c.m.on) return p.menu ? ["Click *Stop and save*.", "#mRec"] : ["The page records. At the end of your song, click *Your music*, and then *Stop and save*.", "#music"];
        return p.menu ? ["Click *Close*. The recording goes on.", "#mShut"] : playSong(c, q, "The page records your song.");
      }, said: "Your song is a sound file now. It is in your downloads." },
  ];
  const COURSES = {
    first: { name: "First steps", time: "about 4 minutes", steps: FIRST, end: "You know the controls now. Do you want to make a song?", next: "song" },
    song: { name: "Your first song", time: "about 10 minutes", steps: SONG, end: "You made a song. The keyboard program keeps its patterns.", next: null },
  };
  const NOTHING = { mode: "home", sound: "", knobs: Array(8).fill(["", "", -1]), faders: Array(4).fill(["Filter", "", 0]), pads: Array(16).fill(["", "", -1]).map((p, i) => i === 1 ? ["MIN", "", -1] : p), leds: Array(18).fill(0) };

  class Machine {
    /* env(): { port, plain, has(kind) } and page: { menu, rec, saved }; keep: what was kept in the browser; save(it) */
    constructor({ env, now, kept, save }) { Object.assign(this, { env, now, save }); this.kept = { first: 0, song: 0, a: null, b: null, ...kept }; this.id = null; this.s = null; this.keys = new Set(); this.pads = new Set(); this.latch = false; }
    get on() { return this.id !== null; }
    at(id) { return this.kept[id] < COURSES[id].steps.length ? this.kept[id] : 0; }
    open(id, i = this.at(id)) { this.id = id; this.go(i); }
    close() { this.id = null; }
    go(i) {
      const n = COURSES[this.id].steps.length; this.i = Math.max(0, i); this.end = this.i >= n; this.kept[this.id] = this.end ? 0 : this.i; this.save(this.kept);
      this.done = null; this.fresh = true; this.b = this.s ?? NOTHING; this.m = {}; this.m0 = { saved: this.env().page.saved }; this.idle = this.now();
      this.n = { keys: 0, chords: 0, chordsUp: 0, drums: 0, recKeys: 0, recDrums: 0, recChords: 0, surprise: 0, sounding: false, fad: [] }; this.check();
    }
    back() { if (this.i) this.go(this.i - 1); else this.close(); return this.on; }
    skip() { this.go(this.i + 1); }
    c() {
      const e = this.env(), s = this.s ?? NOTHING, t = this;
      return { s, b: this.b, n: this.n, m: this.m, m0: this.m0, keys: this.keys, pads: this.pads, keep: this.kept, page: e.page, plain: e.plain, has: e.has, held: (f) => [...t.pads].some(f) };
    }
    check() {
      if (!this.on || this.end || this.done) return;
      const st = COURSES[this.id].steps[this.i], c = this.c(), x = st.do(c);
      if (x) this.what = x; else { this.done = { t: this.now(), say: typeof st.said === "function" ? st.said(c) : st.said }; this.save(this.kept); }
    }
    state(s) { if (!this.s && this.on) this.b = s; this.s = s; if (!s.leds[9]) this.latch = false; this.check(); }
    event(f, a, v) {
      const n = this.n ?? {}, s = this.s ?? NOTHING, rec = s.seq ? s.seq.rec && !s.seq.count : s.leds[17] && s.mode === "SEQUENCER";
      if (f === "desk_all_off") { this.keys.clear(); this.pads.clear(); n.sounding = false; }
      else if (f === "desk_pad") {
        if (!v) this.pads.delete(a); else { this.pads.add(a); if (a % 8 > 3) { n.drums++; if (rec) n.recDrums++; } else if (s.leds[9]) this.latch = true; }
      } else if (f === "desk_key") {
        if (v) {
          this.keys.add(a); n.keys++; if (rec) n.recKeys++;
          if (s.mode !== "round" && !n.sounding && (this.latch || [...this.pads].some(chordPad) || this.keys.size === 3)) { n.sounding = true; n.chords++; }
        } else { this.keys.delete(a); if (!this.keys.size && n.sounding) { n.sounding = false; n.chordsUp++; if (rec) n.recChords++; } }
      } else if (f === "desk_fader") { const x = n.fad ? n.fad[a] ??= { lo: v, hi: v } : {}; x.lo = Math.min(x.lo, v); x.hi = Math.max(x.hi, v); x.v = v; this.idle = this.now(); }
      else if (f === "desk_knob" || f === "desk_turn") this.idle = this.now();
      else if (f === "web_smk_button" && v && a === 7 && s.mode === "SEQUENCER") n.surprise++;
      this.check();
    }
    /* the next step comes by itself, but not under a hand: no key is held, and no knob or fader moves */
    tick() {
      this.check(); const d = this.done, t = this.now(); if (!d || !this.on) return;
      if (t - d.t >= Math.min(3600, Math.max(2000, d.say.length * 42)) && t - this.idle >= 1200 && !this.keys.size && !this.pads.size) this.go(this.i + 1);
    }
    look() {
      if (!this.on) return null; const k = COURSES[this.id], n = k.steps.length;
      if (this.end) return { name: k.name, count: "Done", text: k.end, mark: "", end: true, next: k.next };
      return { name: k.name, count: `Step ${this.i + 1} of ${n}`, text: this.done ? this.done.say : this.what[0], mark: this.done ? "" : this.what[1], done: !!this.done };
    }
  }
  return { Machine, COURSES };
})();
if (typeof module !== "undefined") module.exports = { Learn };

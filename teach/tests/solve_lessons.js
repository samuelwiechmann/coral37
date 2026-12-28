// Plays every step of every lesson in the open page and lists the steps that were not noticed. Paste it into the console.
window.W = ms => new Promise(r => setTimeout(r, ms));
window.solve = async () => {
  const s = step(), PQ = { maj: [46], min: [45], sus4: [47], maj7: [38], 7: [37], m7: [45, 37] };
  const hold = async ks => { for (const k of ks) player.keyDown(k); await W(60); };
  const pl = async (r, q, k) => { letGo(); await W(20); PQ[q].forEach(p => player.padDown(p)); player.keyDown(k ?? (s.keys || [60]).find(k => k % 12 === r) ?? 60); await W(60); };
  if (s.rhythm) { startBeat(); await W(250); return; }
  if (s.collect) { for (const [r, q] of [[2, "min"], [7, "7"], [0, "maj7"], [9, "min"]]) { await pl(r, q, 48 + r); await W(360); } letGo(); return; }
  if (s.own) { for (const e of own.slice()) await pl(0, e.chord.q, 48 + e.chord.root); return; }
  if (s.hands) { for (const h of s.hands) { letGo(); await W(30); await hold(h); } return; }
  if (s.hand) { letGo(); await hold(s.hand); return; }
  if (s.chord) await pl(...s.chord); if (s.seq) for (const c of s.seq) await pl(...c);
};
window.solveAll = async () => { const bad = []; let n = 0; show("learn"); for (let l = 0; l < 8; l++) for (let i = 0; i < LESSONS[l].steps.length; i++) { openStep(l, i); await W(40); const b = done; await solve(); await W(200); n++; if (b || !done) bad.push([l + 1, i + 1, b, done]); } stopBeat(); return n + " steps, not noticed: " + JSON.stringify(bad); };

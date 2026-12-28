"use strict";
/* The music as a file. The keyboard's program answers questions over USB about what it keeps (firmware/src/cf_backup.c:
 * LIST, GET, PUT, RESTART); the program in the page answers the same ones. The file is the one of the CoralFlower
 * installer page ("felucca-backup", version 1). ask(command, bytes) sends a question and gives the bytes of its answer. */
const Music = {
  INFO: 1, LIST: 65, GET: 66, PUT: 67, RESTART: 72,
  /* what "Open a file" puts back: patterns and song, the patterns' sounds, the player's own sounds. The settings, the
   * volume among them, stay as they are */
  IDS: [6, 7, 8, 9, 10, 11, 50, 51, 52, 53, 54, 55, 59, 60, 61, 62, 63, 64, 65, 66, 67],
  num: (n) => [0, 7, 14, 21, 28].map((s) => n >>> s & (s === 28 ? 15 : 127)),
  get: (a, o) => { if (a.length < o + 5) throw new Error("A short answer"); return (a[o] | a[o + 1] << 7 | a[o + 2] << 14 | a[o + 3] << 21 | a[o + 4] << 28) >>> 0; },
  pack(b) { const a = []; for (let i = 0; i < b.length; i += 7) { const c = [...b.subarray(i, i + 7)]; a.push(c.reduce((m, x, k) => m | (x >> 7) << k, 0), ...c.map((x) => x & 127)); } return a; },
  unpack(a, n) { const b = new Uint8Array(n); let i = 0, j = 0; while (j < n) { const m = a[i++]; for (let k = 0; k < 7 && j < n; k++) { if (a[i] === undefined) throw new Error("A short answer"); b[j++] = a[i++] | (m >> k & 1) << 7; } } return b; },
  crc(b) { let c = -1; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xedb88320 : 0); } return ~c >>> 0; },
  async list(ask) {
    const a = await ask(Music.LIST, []); if (a[0] !== 1 || a[1] || a.length !== 3 + a[2] * 11) throw new Error("The program gave no list");
    return Array.from({ length: a[2] }, (_, i) => ({ id: a[3 + i * 11], size: Music.get(a, 4 + i * 11), crc: Music.get(a, 9 + i * 11) }));
  },
  async save(ask, tell = () => {}) {
    const v = await ask(Music.INFO, []), firmware = String.fromCharCode(...v.slice(0, v.indexOf(0))), objects = [], l = await Music.list(ask), all = l.reduce((n, o) => n + o.size, 0); let done = 0;
    for (const o of l) {
      const b = new Uint8Array(o.size);
      for (let i = 0; i < o.size; i += 256) { const n = Math.min(256, o.size - i), a = await ask(Music.GET, [o.id, ...Music.num(i), n & 127, n >> 7]); if (a[1] || a[0] !== o.id || Music.get(a, 2) !== i) throw new Error("The music changed while it was read. Stop the music and try again."); b.set(Music.unpack(a.slice(9), n), i); tell((done += n) / all); }
      if (Music.crc(b) !== o.crc) throw new Error("The music changed while it was read. Stop the music and try again.");
      let s = ""; for (const x of b) s += String.fromCharCode(x); objects.push({ ...o, data: btoa(s) });
    }
    return { format: "felucca-backup", version: 1, firmware, created: new Date().toISOString(), objects };
  },
  read(text) {
    let f; try { f = JSON.parse(text); } catch { /* below */ }
    if (f?.format !== "felucca-backup" || f.version !== 1 || !Array.isArray(f.objects)) throw new Error("This is not a music file of this page.");
    const l = f.objects.filter((o) => Music.IDS.includes(o?.id)).map((o) => { const b = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0)); if (b.length !== o.size || Music.crc(b) !== o.crc) throw new Error("The file is damaged."); return { ...o, bytes: b }; });
    if (!l.some((o) => o.id >= 50 && o.size)) throw new Error("There are no patterns in this file."); return l;
  },
  async load(ask, l, tell = () => {}) {
    const has = new Set((await Music.list(ask)).map((o) => o.id)), put = async (a) => { const r = await ask(Music.PUT, a); if (r[2]) throw Object.assign(new Error("The keyboard did not take a part of the file (answer " + r[2] + ")."), { rc: r[2] }); };
    l = l.filter((o) => has.has(o.id)); const all = l.reduce((n, o) => n + o.size, 0); let done = 0, left = 0;
    for (const o of l) {
      try { await put([0, o.id, ...Music.num(o.size), ...Music.num(o.crc)]); } catch (e) { if (o.id === 59 && e.rc) { left++; continue; } throw e; }       /* (the patterns' sounds of an older version) */
      for (let i = 0; i < o.size; i += 256) { const b = o.bytes.subarray(i, i + 256); await put([1, o.id, ...Music.num(i), ...Music.pack(b)]); tell((done += b.length) / all); }
      await put([2, o.id]);
    }
    await ask(Music.RESTART, []); return left;
  },
  /* the sound as a file: 16 bits, two sides */
  wav(parts, rate) {
    const n = parts.reduce((s, p) => s + p[0].length, 0), v = new DataView(new ArrayBuffer(44 + n * 4)), w = (o, s) => { for (let i = 0; i < 4; i++) v.setUint8(o + i, s.charCodeAt(i)); };
    w(0, "RIFF"); v.setUint32(4, 36 + n * 4, true); w(8, "WAVE"); w(12, "fmt "); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, 2, true); v.setUint32(24, rate, true); v.setUint32(28, rate * 4, true); v.setUint16(32, 4, true); v.setUint16(34, 16, true); w(36, "data"); v.setUint32(40, n * 4, true);
    let o = 44; for (const [l, r] of parts) for (let i = 0; i < l.length; i++) for (const x of [l[i], r[i]]) { v.setInt16(o, Math.round(Math.max(-1, Math.min(1, x)) * 32767), true); o += 2; }
    return v.buffer;
  },
};
if (typeof module !== "undefined") module.exports = { Music };

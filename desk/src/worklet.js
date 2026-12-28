// SPDX-License-Identifier: GPL-3.0-only
// The keyboard's program (coral37.wasm: tools/emu/web/smk_desk.c) on the audio thread. The page sends what the hands do
// as [name, a, b]; back come the sound, the screen and, as JSON, what every control does now.
class Coral37 extends AudioWorkletProcessor {
  constructor() {
    super();
    this.x = null; this.writes = -1; this.last = ""; this.pub = 0; this.rec = null; this.dirty = 0; this.dirtyAt = -1; this.beat = 0; this.muted = false;
    this.port.onmessage = (e) => { const m = e.data; if (m.load) this.load(this.kept = m.load); else if (m.sx) this.port.postMessage({ sx: this.ask(m.sx) }); else if (m.again) this.again(m.raw); else if (m.restore !== undefined) this.restore(m.restore, m.first); else if (m.snapshot) this.snapshot(); else if (m.mute !== undefined) this.muted = !!m.mute; else if (m.rec !== undefined) this.record(m.rec); else if (this.x) { for (const [f, a, b] of m) this.x[f](a, b); } };
  }
  async load(m) {
    let mem;
    const any = (o) => new Proxy(o, { get: (t, k) => t[k] ?? (() => 0) });
    const wasi = any({
      clock_time_get: (i, p, o) => { new DataView(mem.buffer).setBigUint64(o, BigInt(Math.round(currentTime * 1e9)), true); return 0; },
      environ_sizes_get: (n, l) => { const d = new DataView(mem.buffer); d.setUint32(n, 0, true); d.setUint32(l, 0, true); return 0; },
      fd_write: (f, v, n, o) => { const d = new DataView(mem.buffer); let s = 0; for (let i = 0; i < n; i++) s += d.getUint32(v + 8 * i + 4, true); d.setUint32(o, s, true); return 0; },
    });
    try {
      const { instance } = await WebAssembly.instantiate(m.wasm, { wasi_snapshot_preview1: wasi, env: any({}) });
      const x = instance.exports; mem = this.mem = x.memory; x._initialize();
      if (m.flash && m.flash.byteLength === x.web_flash_size()) { new Uint8Array(mem.buffer, x.web_flash_stage(), m.flash.byteLength).set(new Uint8Array(m.flash)); x.web_flash_stage_len(m.flash.byteLength); }
      x.web_boot(); for (const [f, a, b] of m.first) x[f](a, b);
      x.web_step(700); x.web_render(1024); while (x.web_avail() > 256) x.web_render(Math.min(1024, x.web_avail() - 128));   // the start is not heard
      this.dirty = x.web_flash_dirty(); this.dirtyAt = -1; this.x = x; this.port.postMessage({ ready: true });
    } catch (e) { this.port.postMessage({ error: String(e) }); }
  }
  /* a question about the music (music.js), answered by the program at once */
  ask(b) { const x = this.x; if (!x) return []; new Uint8Array(this.mem.buffer, x.desk_sx(), b.length).set(b); const n = x.desk_sx_run(b.length); while (x.web_midi_out_take()) ; return Array.from(new Uint8Array(this.mem.buffer, x.desk_sx_out(), n)); }
  /* off and on again, with the music that was put in */
  again(raw) { const x = this.x; if (!x) return; const flash = new Uint8Array(this.mem.buffer, x.web_flash(), x.web_flash_size()).slice().buffer; this.x = null; this.writes = -1; this.last = ""; if (!raw) this.port.postMessage({ flash }); this.load({ ...this.kept, flash, first: raw ? [] : this.kept.first }); }
  /* off and on again, with a given flash memory from the database */
  restore(flash, first) { this.x = null; this.writes = -1; this.last = ""; this.load({ ...this.kept, flash, first: first || this.kept.first }); }
  /* send the flash memory now, so the page can keep it before overwriting */
  snapshot() { const x = this.x; if (!x) return this.port.postMessage({ snapshot: null }); const flash = new Uint8Array(this.mem.buffer, x.web_flash(), x.web_flash_size()).slice().buffer; this.dirty = x.web_flash_dirty(); this.dirtyAt = -1; this.port.postMessage({ snapshot: flash }, [flash]); }
  record(on) { if (on) { this.rec = [[], []]; return; } if (this.rec) this.give(); this.rec = null; this.port.postMessage({ recEnd: true }); }
  give() { const p = this.rec.map((l) => { const o = new Float32Array(l.length * 128); l.forEach((b, i) => o.set(b, i * 128)); return o; }); this.rec = [[], []]; this.port.postMessage({ rec: p }, p.map((a) => a.buffer)); }
  text(p, n) { const u = new Uint8Array(this.mem.buffer, p, n); let s = ""; for (let i = 0; i < n; i++) s += String.fromCharCode(u[i]); return s; }
  publish() {
    const x = this.x, m = {}, p = x.desk_state(), s = this.text(p, x.desk_state_len()), w = x.web_lcd_writes(), d = x.web_flash_dirty(); let any = false; const give = [];
    if (currentTime - this.beat >= 1) { this.beat = currentTime; m.beat = any = true; }                 // (a timer of the page sleeps while it is in the background)
    if (s !== this.last) { this.last = m.state = s; any = true; }
    if (w !== this.writes) { this.writes = w; m.lcd = new Uint16Array(this.mem.buffer, x.web_fb(), 57600).slice(); give.push(m.lcd.buffer); any = true; }
    if (d !== this.dirty) { this.dirty = d; this.dirtyAt = currentTime; }
    else if (this.dirtyAt >= 0 && currentTime - this.dirtyAt > 1) { this.dirtyAt = -1; m.flash = new Uint8Array(this.mem.buffer, x.web_flash(), x.web_flash_size()).slice().buffer; give.push(m.flash); any = true; }
    if (any) this.port.postMessage(m, give);
  }
  process(_, [out]) {
    const x = this.x; if (!x) return true;
    try {
      const n = out[0].length; x.desk_render(n);
      if (this.muted) { out[0].fill(0); out[1]?.fill(0); }
      else { out[0].set(new Float32Array(this.mem.buffer, x.web_out_l(), n)); if (out[1]) out[1].set(new Float32Array(this.mem.buffer, x.web_out_r(), n)); }
      if (this.rec && !this.muted) { this.rec[0].push(out[0].slice()); this.rec[1].push((out[1] || out[0]).slice()); if (this.rec[0].length >= 172) this.give(); }
      while (x.web_midi_out_take()) ;
      if (currentTime - this.pub >= 1 / 40) { this.pub = currentTime; this.publish(); }
    } catch (e) { this.x = null; this.port.postMessage({ error: String(e) }); }
    return true;
  }
}
registerProcessor("coral37", Coral37);

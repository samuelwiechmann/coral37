// The keyboard program (coral37.wasm) in Node, for the tests.
import { readFileSync } from "node:fs";
export async function engine(path = new URL("../src/coral37.wasm", import.meta.url), flash = null) {
  let mem;
  const wasi = {
    clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
    fd_write: (fd, iov, n, out) => { const d = new DataView(mem.buffer); let l = 0; for (let i = 0; i < n; i++) l += d.getUint32(iov + 8 * i + 4, true); d.setUint32(out, l, true); return 0; },
    environ_sizes_get: (n, l) => { const d = new DataView(mem.buffer); d.setUint32(n, 0, true); d.setUint32(l, 0, true); return 0; },
  };
  const any = (o) => new Proxy(o, { get: (t, k) => t[k] ?? (() => 0) });
  const { instance } = await WebAssembly.instantiate(readFileSync(path), { wasi_snapshot_preview1: any(wasi), env: any({}) });
  const x = instance.exports;
  mem = x.memory;
  x._initialize?.();
  if (flash) { new Uint8Array(mem.buffer, x.web_flash_stage(), flash.length).set(flash); x.web_flash_stage_len(flash.length); }
  x.web_boot();
  const str = (p) => { const u = new Uint8Array(mem.buffer, p); let s = ""; for (let i = 0; u[i]; i++) s += String.fromCharCode(u[i]); return s; };
  return {
    x, state: () => JSON.parse(str(x.desk_state())), version: () => str(x.web_version()),
    render(n) { x.web_render(n); return [new Float32Array(mem.buffer, x.web_out_l(), n).slice(), new Float32Array(mem.buffer, x.web_out_r(), n).slice()]; },
    ms(t) { for (let n = Math.round(t * 44.1); n > 0; n -= 441) x.web_render(Math.min(441, n)); },
    flash: () => new Uint8Array(mem.buffer, x.web_flash(), x.web_flash_size()).slice(),
    midiOut() { const a = []; for (let p; (p = x.web_midi_out_take()); ) a.push(p >>> 0); return a; },
  };
}

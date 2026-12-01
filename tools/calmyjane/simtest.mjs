// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Headless test of the CalmVave mode on the browser simulator build.
//   node tools/calmyjane/simtest.mjs [outDir]
// Drives buttons/keys/encoders through the wasm, writes PNG screenshots and
// WAV captures, and fails on silence, clipping storms or NaN output.
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';

const root = path.resolve(path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, '$1')), '../..');
const out = path.resolve(process.argv[2] || path.join(root, 'build/simtest'));
fs.mkdirSync(out, { recursive: true });
const wasm = fs.readFileSync(path.join(root, 'build/web/simulator.wasm'));
const c = new WebAssembly.Instance(new WebAssembly.Module(wasm), {}).exports;
c._initialize();
c.sim_boot(1);
c.sim_control(3, 0, 900); // MASTER knob

const B = { OCT_DOWN: 0, OCT_UP: 1, FX: 2, SCL: 3, ENV: 4, LFO: 5, EDIT: 6, GLO: 7, HOME: 8, SAVE: 9, ARP: 10, SEQ: 11, PLAY: 12, REC: 13 };
const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
const failures = [];
let capture = null;

function run(ms) {
  const blocks = Math.ceil(ms * 44.1 / 128);
  for (let i = 0; i < blocks; ++i) {
    const p = c.sim_render();
    if (capture) capture.push(Float32Array.from(new Float32Array(c.memory.buffer, p, 256)));
  }
}
const press = (b, ms = 60) => { c.sim_control(0, b, 1); run(ms); c.sim_control(0, b, 0); run(40); };
const key = (k, ms = 150) => { c.sim_control(1, k, 1); run(ms); c.sim_control(1, k, 0); run(40); };
const turn = (e, v) => { c.sim_control(2, e, v); run(40); };

function png(name) {
  const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 240 * 240);
  const raw = Buffer.alloc(240 * (240 * 3 + 1));
  for (let y = 0; y < 240; ++y) {
    raw[y * 721] = 0;
    for (let x = 0; x < 240; ++x) {
      const v = px[y * 240 + x], o = y * 721 + 1 + x * 3;
      raw[o] = ((v >> 11) & 31) * 255 / 31; raw[o + 1] = ((v >> 5) & 63) * 255 / 63; raw[o + 2] = (v & 31) * 255 / 31;
    }
  }
  const crcTable = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
  const crc = b => { let c = 0xffffffff; for (const x of b) c = crcTable[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (type, data) => { const len = Buffer.alloc(4); len.writeUInt32BE(data.length); const td = Buffer.concat([Buffer.from(type), data]); const cr = Buffer.alloc(4); cr.writeUInt32BE(crc(td)); return Buffer.concat([len, td, cr]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(240, 0); ihdr.writeUInt32BE(240, 4); ihdr[8] = 8; ihdr[9] = 2;
  fs.writeFileSync(path.join(out, name + '.png'), Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
function record(name, fn, { expectSound = true } = {}) {
  capture = [];
  fn();
  const blocks = capture; capture = null;
  const n = blocks.length * 128, pcm = Buffer.alloc(44 + n * 4);
  let sum = 0, peak = 0, nan = 0, clip = 0;
  let o = 44;
  for (const b of blocks) for (let i = 0; i < 256; ++i) {
    const v = b[i];
    if (!Number.isFinite(v)) { nan++; continue; }
    sum += v * v; peak = Math.max(peak, Math.abs(v)); if (Math.abs(v) > 0.999) clip++;
    pcm.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(v * 32767))), o); o += 2;
  }
  pcm.write('RIFF', 0); pcm.writeUInt32LE(36 + n * 4, 4); pcm.write('WAVEfmt ', 8); pcm.writeUInt32LE(16, 16);
  pcm.writeUInt16LE(1, 20); pcm.writeUInt16LE(2, 22); pcm.writeUInt32LE(44100, 24); pcm.writeUInt32LE(44100 * 4, 28);
  pcm.writeUInt16LE(4, 32); pcm.writeUInt16LE(16, 34); pcm.write('data', 36); pcm.writeUInt32LE(n * 4, 40);
  fs.writeFileSync(path.join(out, name + '.wav'), pcm);
  const rms = Math.sqrt(sum / (n * 2));
  const line = `${name.padEnd(22)} rms=${rms.toFixed(4)} peak=${peak.toFixed(3)} clipped=${clip} nan=${nan}`;
  console.log(line);
  if (nan) failures.push(`${name}: NaN output`);
  if (expectSound && rms < 0.005) failures.push(`${name}: silent (rms ${rms})`);
  if (clip > n * 0.02) failures.push(`${name}: clipping (${clip})`);
}

run(1500);
png('00-stock-boot');
// Enter: hold OCT- and OCT+ for over a second.
record('01-greeting', () => {
  c.sim_control(0, B.OCT_DOWN, 1); c.sim_control(0, B.OCT_UP, 1);
  run(1150);
  c.sim_control(0, B.OCT_DOWN, 0); c.sim_control(0, B.OCT_UP, 0);
  run(500); png('01-splash');
  run(1200);
});
run(1500);
png('02-perform-stopped');
record('03-warehouse', () => { press(B.PLAY); run(4000); });
png('03-perform-playing');
// Every preset, playing.
for (let i = 0; i < 8; ++i) {
  press(B.HOME); if (i === 0) png('04-presets');
  key(WHITE[i], 60); press(B.HOME);
  record(`05-preset-${i + 1}`, () => run(3500));
  png(`05-preset-${i + 1}`);
}
press(B.HOME); key(WHITE[0], 60); press(B.HOME);
// Macros: sweep all four up.
record('06-macros-up', () => { for (let e = 2; e < 6; ++e) turn(e, 40); run(800); for (let e = 2; e < 6; ++e) turn(e, 40); run(2500); });
png('06-macros-up');
record('06-macros-down', () => { for (let e = 2; e < 6; ++e) turn(e, -80); run(2500); });
// Mute mode: GLO latch, mute kick and hats, queue pattern 5 (breakdown).
press(B.GLO); key(WHITE[0]); key(WHITE[2]); key(WHITE[12]);
png('07-mute-mode');
record('07-breakdown', () => run(4000));
key(WHITE[0]); key(WHITE[2]); key(WHITE[8]); press(B.GLO);
// Select ACID (black key 7), edit pages.
key(BLACK[6]); press(B.EDIT); png('08-acid-step');
press(B.EDIT); turn(2, 20); png('08-acid-filter');
key(BLACK[7]); press(B.EDIT); press(B.EDIT); png('08-synth-setup');
press(B.SEQ);
// Generator: variation and brand new groove.
press(B.ARP); run(200); png('09-variation');
c.sim_control(0, B.ARP, 1); run(900); c.sim_control(0, B.ARP, 0); run(100); png('09-new-groove');
record('09-new-groove', () => run(3000));
// Fill and evolve across 9 bars.
press(B.ENV);
record('10-evolve', () => run(16000));
png('10-after-evolve');
// Keys mode: play the ACID track live.
key(BLACK[6]); press(B.SCL);
record('11-keys-acid', () => { for (const k of [0, 3, 7, 10, 12]) key(k, 150); });
press(B.SCL); press(B.FX); png('12-fx');
press(B.PLAY);
// Leave: same gesture returns to the untouched stock instrument.
c.sim_control(0, B.OCT_DOWN, 1); c.sim_control(0, B.OCT_UP, 1); run(1150);
c.sim_control(0, B.OCT_DOWN, 0); c.sim_control(0, B.OCT_UP, 0); run(600);
png('13-stock-again');
record('13-stock-silent', () => { run(500); }, { expectSound: false });

if (failures.length) { console.error('FAIL\n' + failures.join('\n')); process.exit(1); }
console.log('PASS - screenshots and audio in ' + out);

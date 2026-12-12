// Builds SFX_Hurt.wav from a recorded clip (16-bit PCM WAV, any channel count / rate).
// Usage: node SourceAudio/make_hurt_from_clip.mjs <input.wav> [startSec] [endSec]
// Edits: trim, mono mixdown, 80 Hz high-pass (removes phone rumble), fades, normalize to -0.5 dBFS.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const [input, startArg = "4.47", endArg = "5.45"] = process.argv.slice(2);
const buf = readFileSync(input);
let off = 12, fmt, data;
while (off < buf.length) {
  const id = buf.toString("ascii", off, off + 4), size = buf.readUInt32LE(off + 4);
  if (id === "fmt ") fmt = { ch: buf.readUInt16LE(off + 10), rate: buf.readUInt32LE(off + 12), bits: buf.readUInt16LE(off + 22) };
  if (id === "data") data = buf.subarray(off + 8, off + 8 + size);
  off += 8 + size + (size & 1);
}
if (!fmt || fmt.bits !== 16) throw new Error("Expected 16-bit PCM WAV");

const frame = 2 * fmt.ch, total = data.length / frame;
const start = Math.max(0, Math.floor(Number(startArg) * fmt.rate));
const end = Math.min(total, Math.floor(Number(endArg) * fmt.rate));
const out = new Float32Array(end - start);
for (let i = start; i < end; i++) {
  let s = 0;
  for (let c = 0; c < fmt.ch; c++) s += data.readInt16LE(i * frame + c * 2) / 32768;
  out[i - start] = s / fmt.ch;
}

// One-pole high-pass at 80 Hz.
const rc = 1 / (2 * Math.PI * 80), dt = 1 / fmt.rate, a = rc / (rc + dt);
let prevX = 0, prevY = 0;
for (let i = 0; i < out.length; i++) {
  const y = a * (prevY + out[i] - prevX);
  prevX = out[i]; prevY = y; out[i] = y;
}

const fadeIn = Math.floor(0.015 * fmt.rate), fadeOut = Math.floor(0.12 * fmt.rate);
for (let i = 0; i < fadeIn && i < out.length; i++) out[i] *= i / fadeIn;
for (let i = 0; i < fadeOut && i < out.length; i++) out[out.length - 1 - i] *= i / fadeOut;

let peak = 0;
for (const v of out) peak = Math.max(peak, Math.abs(v));
const gain = peak > 0 ? 0.944 / peak : 1;

const pcm = Buffer.alloc(out.length * 2);
out.forEach((v, i) => pcm.writeInt16LE(Math.round(Math.max(-1, Math.min(1, v * gain)) * 32767), i * 2));
const h = Buffer.alloc(44);
h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVE", 8);
h.write("fmt ", 12); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
h.writeUInt32LE(fmt.rate, 24); h.writeUInt32LE(fmt.rate * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34);
h.write("data", 36); h.writeUInt32LE(pcm.length, 40);

const outDir = join(dirname(fileURLToPath(import.meta.url)), "SFX");
mkdirSync(outDir, { recursive: true });
writeFileSync(join(outDir, "SFX_Hurt.wav"), Buffer.concat([h, pcm]));
console.log(`SFX_Hurt.wav ${(out.length / fmt.rate).toFixed(2)}s, gain x${gain.toFixed(2)}`);

// Removes crackle/hiss from a short voice clip (16-bit or 32-bit float PCM WAV, any channels).
// Usage: node SourceAudio/denoise.mjs <in.wav> <out.wav> [strength=1.5]
// Steps: click repair -> spectral noise reduction (per-bin noise floor) -> gentle low-pass
// above 6 kHz -> fades -> normalize to -1 dBFS. Output: mono 16-bit WAV at the input rate.
import { readFileSync, writeFileSync } from "node:fs";

const [inPath, outPath, strengthArg = "1.5"] = process.argv.slice(2);
const strength = Number(strengthArg);

// ---- read ----
const buf = readFileSync(inPath);
let off = 12, fmt, data;
while (off < buf.length) {
  const id = buf.toString("ascii", off, off + 4), size = buf.readUInt32LE(off + 4);
  if (id === "fmt ") fmt = { tag: buf.readUInt16LE(off + 8), ch: buf.readUInt16LE(off + 10), rate: buf.readUInt32LE(off + 12), bits: buf.readUInt16LE(off + 22) };
  if (id === "data") data = buf.subarray(off + 8, off + 8 + size);
  off += 8 + size + (size & 1);
}
const bps = fmt.bits / 8, frame = bps * fmt.ch, n = Math.floor(data.length / frame), RATE = fmt.rate;
const x = new Float32Array(n);
for (let i = 0; i < n; i++) {
  let s = 0;
  for (let c = 0; c < fmt.ch; c++) {
    const p = i * frame + c * bps;
    s += fmt.bits === 32 ? data.readFloatLE(p) : data.readInt16LE(p) / 32768;
  }
  x[i] = s / fmt.ch;
}

// ---- 1. click repair: replace samples that jump far from their neighbours ----
for (let i = 2; i < n - 2; i++) {
  const pred = (x[i - 2] + 2 * x[i - 1] + 2 * x[i + 1] + x[i + 2]) / 6;
  if (Math.abs(x[i] - pred) > 0.2) x[i] = pred;
}

// ---- FFT (radix-2, in place) ----
function fft(re, im, inverse) {
  const N = re.length;
  for (let i = 1, j = 0; i < N; i++) {
    let bit = N >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
  }
  for (let len = 2; len <= N; len <<= 1) {
    const ang = (2 * Math.PI / len) * (inverse ? 1 : -1);
    const wr = Math.cos(ang), wi = Math.sin(ang);
    for (let i = 0; i < N; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; k++) {
        const a = i + k, b = a + len / 2;
        const tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
        const ncr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = ncr;
      }
    }
  }
  if (inverse) for (let i = 0; i < N; i++) { re[i] /= N; im[i] /= N; }
}

// ---- 2. spectral noise reduction ----
const N = 1024, HOP = 256, BINS = N / 2 + 1;
const win = Float32Array.from({ length: N }, (_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * i / N));
const padded = new Float32Array(n + 2 * N); padded.set(x, N);
const frames = [];
for (let s = 0; s + N <= padded.length; s += HOP) {
  const re = new Float64Array(N), im = new Float64Array(N);
  for (let i = 0; i < N; i++) re[i] = padded[s + i] * win[i];
  fft(re, im, false);
  frames.push({ s, re, im, mag: Float64Array.from({ length: BINS }, (_, k) => Math.hypot(re[k], im[k])) });
}
// Noise floor per bin = 15th percentile of magnitude over time (the hiss is always there, the voice is not).
const noise = new Float64Array(BINS);
for (let k = 0; k < BINS; k++) {
  const m = frames.map(f => f.mag[k]).sort((a, b) => a - b);
  noise[k] = m[Math.floor(m.length * 0.15)];
}
// Gain per bin with temporal smoothing to avoid "musical noise".
const prevGain = new Float64Array(BINS).fill(1);
const out = new Float64Array(padded.length);
const norm = new Float64Array(padded.length);
for (const f of frames) {
  for (let k = 0; k < BINS; k++) {
    const freq = k * RATE / N;
    // Hiss above 3 kHz is the crackle: remove it harder there.
    const over = freq > 3000 ? strength * 1.6 : strength;
    let g = 1 - (over * noise[k]) / (f.mag[k] + 1e-12);
    g = Math.max(freq > 3000 ? 0.05 : 0.12, g);
    // Gentle low-pass: -12 dB/oct roll-off above 6 kHz.
    if (freq > 6000) g *= Math.pow(6000 / freq, 2);
    g = 0.6 * g + 0.4 * prevGain[k];
    prevGain[k] = g;
    f.re[k] *= g; f.im[k] *= g;
    if (k > 0 && k < N / 2) { f.re[N - k] = f.re[k]; f.im[N - k] = -f.im[k]; }
  }
  fft(f.re, f.im, true);
  for (let i = 0; i < N; i++) { out[f.s + i] += f.re[i] * win[i]; norm[f.s + i] += win[i] * win[i]; }
}
const y = Float32Array.from({ length: n }, (_, i) => norm[N + i] > 1e-6 ? out[N + i] / norm[N + i] : 0);

// ---- 3. fades + normalize ----
const fi = Math.floor(0.008 * RATE), fo = Math.floor(0.06 * RATE);
for (let i = 0; i < fi && i < n; i++) y[i] *= i / fi;
for (let i = 0; i < fo && i < n; i++) y[n - 1 - i] *= i / fo;
let peak = 0; for (const v of y) peak = Math.max(peak, Math.abs(v));
const gain = peak > 0 ? 0.89 / peak : 1;

// ---- write mono 16-bit ----
const pcm = Buffer.alloc(n * 2);
y.forEach((v, i) => pcm.writeInt16LE(Math.round(Math.max(-1, Math.min(1, v * gain)) * 32767), i * 2));
const h = Buffer.alloc(44);
h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVE", 8);
h.write("fmt ", 12); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
h.writeUInt32LE(RATE, 24); h.writeUInt32LE(RATE * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34);
h.write("data", 36); h.writeUInt32LE(pcm.length, 40);
writeFileSync(outPath, Buffer.concat([h, pcm]));
console.log(`${outPath}: ${(n / RATE).toFixed(3)}s @ ${RATE} Hz, strength ${strength}`);

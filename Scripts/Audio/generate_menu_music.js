// Ana menü müziği üretici — "Gölet" temalı, sakin, kesintisiz döngü (seamless loop).
// Kullanım:  node Scripts/Audio/generate_menu_music.js [çıktı.wav]
// İçerik: sıcak pad akorları, kalimba/marimba melodisi, yumuşak bas, ara sıra su damlası,
// çok hafif su/rüzgâr ambiyansı ve reverb. Davul yok. Tamamen prosedürel, telifsiz.

const fs = require('fs');
const path = require('path');

const SR = 44100;
const BPM = 72;
const BEAT = 60 / BPM;
const BARS = 16;
const LOOP_SEC = BARS * 4 * BEAT;          // ~53.3 sn
const TAIL_SEC = 8;                         // döngü başına sarılacak kuyruk (reverb + uzayan notalar)
const L = Math.round(LOOP_SEC * SR);
const N = L + Math.round(TAIL_SEC * SR);

const outPath = process.argv[2] ||
  path.join(__dirname, '..', '..', 'SourceAudio', 'MUS_MainMenu_PondLoop.wav');

// --- deterministik rastgele -------------------------------------------------
let seed = 1337;
const rnd = () => ((seed = (seed * 1664525 + 1013904223) >>> 0) / 4294967296);

const mtof = m => 440 * Math.pow(2, (m - 69) / 12);
const TAU = Math.PI * 2;

const left = new Float32Array(N);
const right = new Float32Array(N);
const add = (i, l, r) => { if (i >= 0 && i < N) { left[i] += l; right[i] += r; } };

// --- yumuşak testere dalga tablosu (yüksek harmonikler kısık => "filtreli" sıcak ses)
const TBL = 4096;
const softSaw = new Float32Array(TBL);
for (let i = 0; i < TBL; i++) {
  let s = 0;
  for (let h = 1; h <= 10; h++) s += Math.sin(TAU * h * i / TBL) / Math.pow(h, 1.8);
  softSaw[i] = s;
}
const lookup = (tbl, ph) => tbl[((ph % 1) * TBL) | 0];

// --- Pad -----------------------------------------------------------------------
function pad(startBeat, beats, notes, amp) {
  const t0 = startBeat * BEAT, dur = beats * BEAT;
  const atk = 1.6, rel = 2.2;
  const s0 = Math.round(t0 * SR), len = Math.round((dur + rel) * SR);
  for (const m of notes) {
    const f = mtof(m);
    const det = [-0.11, 0, 0.12].map(c => f * Math.pow(2, c / 12));
    const ph = det.map(() => rnd());
    for (let k = 0; k < len; k++) {
      const t = k / SR;
      let env = Math.min(1, t / atk);
      if (t > dur) env *= Math.max(0, 1 - (t - dur) / rel);
      env = env * env * (3 - 2 * env); // smoothstep
      const lfo = 1 + 0.08 * Math.sin(TAU * 0.13 * (t0 + t));
      const a = lookup(softSaw, ph[0] + det[0] * t);
      const b = lookup(softSaw, ph[1] + det[1] * t);
      const c = lookup(softSaw, ph[2] + det[2] * t);
      const v = env * amp * lfo;
      add(s0 + k, v * (a * 0.7 + b * 0.5 + c * 0.25), v * (a * 0.25 + b * 0.5 + c * 0.7));
    }
  }
}

// --- Kalimba / mallet ------------------------------------------------------------
function kalimba(beat, m, vel, pan) {
  const t0 = beat * BEAT + (rnd() - 0.5) * 0.02; // hafif insansı zamanlama
  const f = mtof(m);
  const s0 = Math.round(t0 * SR), len = Math.round(3.5 * SR);
  const amp = 0.16 * vel;
  const gl = Math.cos(pan * Math.PI / 2), gr = Math.sin(pan * Math.PI / 2);
  for (let k = 0; k < len; k++) {
    const t = k / SR;
    const atk = Math.min(1, t / 0.004);
    const v = atk * amp * (
      Math.sin(TAU * f * t) * Math.exp(-t * 2.2) +
      0.22 * Math.sin(TAU * f * 2 * t) * Math.exp(-t * 7) +
      0.07 * Math.sin(TAU * f * 5.4 * t) * Math.exp(-t * 22));
    add(s0 + k, v * gl, v * gr);
  }
}

// --- Bas -------------------------------------------------------------------------
function bass(startBeat, beats, m, amp) {
  const t0 = startBeat * BEAT, dur = beats * BEAT;
  const f = mtof(m), s0 = Math.round(t0 * SR), len = Math.round((dur + 1.2) * SR);
  for (let k = 0; k < len; k++) {
    const t = k / SR;
    let env = Math.min(1, t / 0.25) * Math.exp(-t * 0.35);
    if (t > dur) env *= Math.max(0, 1 - (t - dur) / 1.2);
    const v = amp * env * (Math.sin(TAU * f * t) + 0.15 * Math.sin(TAU * 2 * f * t));
    add(s0 + k, v, v);
  }
}

// --- Su damlası ------------------------------------------------------------------
function droplet(sec, base, vel, pan) {
  const s0 = Math.round(sec * SR), len = Math.round(0.12 * SR);
  const gl = Math.cos(pan * Math.PI / 2), gr = Math.sin(pan * Math.PI / 2);
  let ph = 0;
  for (let k = 0; k < len; k++) {
    const t = k / SR;
    const f = base * (1 + 1.6 * (1 - Math.exp(-t * 60)));
    ph += f / SR;
    const v = vel * Math.min(1, t / 0.001) * Math.exp(-t * 45) * Math.sin(TAU * ph);
    add(s0 + k, v * gl, v * gr);
  }
}

// ================================================================================
// Müzik: F majör, Fmaj7 | Am7 | Bbmaj7 | C6/9 — her akor 2 ölçü, döngü 2 kez
// ================================================================================
const chords = [
  { pad: [53, 57, 60, 64], bass: 41 }, // Fmaj7
  { pad: [55, 57, 60, 64], bass: 45 }, // Am7
  { pad: [53, 57, 58, 62], bass: 46 }, // Bbmaj7
  { pad: [55, 57, 60, 62], bass: 48 }, // C6/9
];
for (let cyc = 0; cyc < 2; cyc++) {
  chords.forEach((c, i) => {
    const b = (cyc * 4 + i) * 8;
    pad(b, 8, c.pad, 0.018);
    bass(b, 4, c.bass, 0.09);
    bass(b + 4, 4, c.bass, 0.07);
  });
}

// [vuruş, midi, şiddet]
const melody = [
  [0, 81, .8], [1.5, 79, .6], [3, 77, .7], [5, 72, .6], [6.5, 74, .5],
  [8, 76, .8], [9.5, 79, .6], [11, 81, .7], [14, 84, .6],
  [16, 86, .7], [17.5, 84, .6], [19, 81, .7], [21, 77, .6], [22.5, 79, .5],
  [24, 79, .7], [26, 81, .6], [27.5, 79, .5], [29, 74, .6],
  [32, 77, .7], [33, 81, .6], [34.5, 84, .7], [36, 81, .6], [38, 79, .5],
  [40, 76, .7], [41.5, 72, .5], [43, 76, .6], [44.5, 79, .6], [46, 81, .5],
  [48, 74, .7], [49.5, 77, .6], [51, 81, .7], [52.5, 86, .5], [54, 84, .6],
  [56, 79, .6], [58, 77, .6], [59.5, 76, .5], [61, 72, .5],
];
melody.forEach(([b, m, v]) => kalimba(b, m, v, 0.35 + rnd() * 0.3));

// Alçak oktavda yumuşak arpej "cevaplar" (her akorun 2. ölçüsünde)
const arps = [[60, 64, 69], [64, 67, 72], [62, 65, 69], [62, 67, 69]];
for (let cyc = 0; cyc < 2; cyc++) {
  arps.forEach((a, i) => {
    const b = (cyc * 4 + i) * 8 + 4;
    a.forEach((m, j) => kalimba(b + j * 0.5 + 0.5, m, 0.32, 0.2 + j * 0.3));
  });
}

// Su damlaları — seyrek, rastgele
for (let s = 1.3; s < LOOP_SEC - 0.5; s += 2.2 + rnd() * 4.5) {
  droplet(s, 700 + rnd() * 700, 0.035 + rnd() * 0.03, 0.1 + rnd() * 0.8);
  if (rnd() < 0.35) droplet(s + 0.09 + rnd() * 0.1, 900 + rnd() * 600, 0.02, rnd());
}

// --- Reverb (Freeverb benzeri) ------------------------------------------------------
function freeverb(inp, spread) {
  const combs = [1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617].map(d => d + spread);
  const aps = [556, 441, 341, 225].map(d => d + spread);
  const fb = 0.86, damp = 0.35;
  const out = new Float32Array(inp.length);
  const cb = combs.map(d => ({ buf: new Float32Array(d), i: 0, st: 0 }));
  const ab = aps.map(d => ({ buf: new Float32Array(d), i: 0 }));
  for (let n = 0; n < inp.length; n++) {
    const x = inp[n] * 0.015;
    let s = 0;
    for (const c of cb) {
      const y = c.buf[c.i];
      c.st = y * (1 - damp) + c.st * damp;
      c.buf[c.i] = x + c.st * fb;
      c.i = (c.i + 1) % c.buf.length;
      s += y;
    }
    for (const a of ab) {
      const y = a.buf[a.i];
      a.buf[a.i] = s + y * 0.5;
      a.i = (a.i + 1) % a.buf.length;
      s = y - s;
    }
    out[n] = s;
  }
  return out;
}
const mono = new Float32Array(N);
for (let i = 0; i < N; i++) mono[i] = (left[i] + right[i]) * 0.5;
const revL = freeverb(mono, 0), revR = freeverb(mono, 23);
const WET = 2.2;
for (let i = 0; i < N; i++) { left[i] += revL[i] * WET; right[i] += revR[i] * WET; }

// --- Döngüyü kapat: kuyruğu başa sar --------------------------------------------------
const outL = new Float32Array(L), outR = new Float32Array(L);
for (let i = 0; i < L; i++) { outL[i] = left[i]; outR[i] = right[i]; }
for (let i = L; i < N; i++) { outL[i - L] += left[i]; outR[i - L] += right[i]; }

// --- Ambiyans: hafif filtreli gürültü (kesintisiz geçişle) ----------------------------
{
  const X = Math.round(2 * SR);
  const M = L + X;
  const nl = new Float32Array(M), nr = new Float32Array(M);
  let a = 0, b = 0, a2 = 0, b2 = 0;
  for (let i = 0; i < M; i++) {
    a += 0.02 * ((rnd() * 2 - 1) - a); a2 += 0.02 * (a - a2);
    b += 0.02 * ((rnd() * 2 - 1) - b); b2 += 0.02 * (b - b2);
    nl[i] = a2; nr[i] = b2;
  }
  for (let i = 0; i < L; i++) {
    let l = nl[i], r = nr[i];
    if (i < X) { const w = i / X; l = l * w + nl[L + i] * (1 - w); r = r * w + nr[L + i] * (1 - w); }
    const mod = 0.7 + 0.3 * Math.sin(TAU * (i / L) * 3); // döngüye tam oturan yavaş dalgalanma
    outL[i] += l * 0.35 * mod;
    outR[i] += r * 0.35 * mod;
  }
}

// --- Master: yumuşak tepe sınırlama + normalize (-3 dBFS) ----------------------------
let peak = 0;
for (let i = 0; i < L; i++) peak = Math.max(peak, Math.abs(outL[i]), Math.abs(outR[i]));
const g = 0.708 / peak;
const buf = Buffer.alloc(44 + L * 4);
buf.write('RIFF', 0); buf.writeUInt32LE(36 + L * 4, 4); buf.write('WAVE', 8);
buf.write('fmt ', 12); buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20); buf.writeUInt16LE(2, 22);
buf.writeUInt32LE(SR, 24); buf.writeUInt32LE(SR * 4, 28); buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34);
buf.write('data', 36); buf.writeUInt32LE(L * 4, 40);
for (let i = 0; i < L; i++) {
  buf.writeInt16LE(Math.round(Math.max(-1, Math.min(1, outL[i] * g)) * 32767), 44 + i * 4);
  buf.writeInt16LE(Math.round(Math.max(-1, Math.min(1, outR[i] * g)) * 32767), 46 + i * 4);
}
fs.mkdirSync(path.dirname(outPath), { recursive: true });
fs.writeFileSync(outPath, buf);
console.log(`Yazıldı: ${outPath}  (${LOOP_SEC.toFixed(2)} sn, peak öncesi ${peak.toFixed(3)})`);

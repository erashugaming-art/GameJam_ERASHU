// Synthesizes a raspy, cartoon "auhhh" pain groan, modelled on the reference clip
// (SourceAudio/Clip/SFX_Hurt_AudacityKesimi.wav): ~0.4 s, rough/unstable pitch,
// strong resonance around 2 kHz, breathy tail.
// Source-filter model: glottal pulses (+ jitter, period-doubling rasp, breath noise)
// through time-varying formant resonators moving a -> u -> breathy h.
// Usage: node SourceAudio/synth_auhh.mjs   (writes SourceAudio/SFX/SFX_Hurt_Auhh_*.wav)
import { writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const RATE = 48000;
const outDir = join(dirname(fileURLToPath(import.meta.url)), "SFX");
mkdirSync(outDir, { recursive: true });

const lerp = (a, b, t) => a + (b - a) * Math.min(1, Math.max(0, t));
const smooth = (t) => { t = Math.min(1, Math.max(0, t)); return t * t * (3 - 2 * t); };

// Piecewise-linear curve through [time, value] points.
const curve = (pts) => (t) => {
  if (t <= pts[0][0]) return pts[0][1];
  for (let i = 1; i < pts.length; i++) {
    if (t <= pts[i][0]) return lerp(pts[i - 1][1], pts[i][1], smooth((t - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0])));
  }
  return pts[pts.length - 1][1];
};

function makeRng(seed) {
  return () => { seed = (seed * 1664525 + 1013904223) >>> 0; return seed / 4294967296; };
}

// Two-pole resonator with time-varying frequency/bandwidth.
function resonator() {
  let y1 = 0, y2 = 0;
  return (x, f, bw) => {
    const r = Math.exp(-Math.PI * bw / RATE);
    const a1 = 2 * r * Math.cos(2 * Math.PI * f / RATE), a2 = -r * r;
    const y = (1 - r) * x + a1 * y1 + a2 * y2;
    y2 = y1; y1 = y;
    return y;
  };
}

// RBJ biquad high-pass.
function highpass(fc, q = 0.707) {
  const w = 2 * Math.PI * fc / RATE, al = Math.sin(w) / (2 * q), c = Math.cos(w), a0 = 1 + al;
  const b0 = (1 + c) / 2 / a0, b1 = -(1 + c) / a0, b2 = (1 + c) / 2 / a0, a1 = -2 * c / a0, a2 = (1 - al) / a0;
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  return (x) => { const y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; };
}

function synth({ name, dur, pitch, rasp, breath, seed, vowel, presence = 4.5, lowCut = 900 }) {
  const rng = makeRng(seed);
  const n = Math.floor(dur * RATE);
  const out = new Float32Array(n);
  const f0 = curve(pitch.map(([t, v]) => [t * dur, v]));
  // Vowel path: "a" (open) -> "u" (rounded) -> breathy "h". [F1, F2, F3]
  const F1 = curve(vowel.map(([t, v]) => [t * dur, v[0]]));
  const F2 = curve(vowel.map(([t, v]) => [t * dur, v[1]]));
  const F3 = curve(vowel.map(([t, v]) => [t * dur, v[2]]));
  // Voicing fades into breath at the end ("hhh").
  const voiceAmp = curve([[0, 0], [0.025, 1], [0.55 * dur, 1], [0.85 * dur, 0.35], [dur, 0]]);
  const breathAmp = curve([[0, 0.3], [0.03, 0.6], [0.6 * dur, 0.7], [0.9 * dur, 1], [dur, 0]]);
  const r1 = resonator(), r2 = resonator(), r3 = resonator(), r4 = resonator(), rn = resonator();
  // The reference sounds like a voice through a small speaker: little below ~800 Hz.
  const hp1 = highpass(lowCut), hp2 = highpass(lowCut);

  let phase = 0, periodIndex = 0, jitter = 1, prevFlow = 0, shimmer = 1;
  for (let i = 0; i < n; i++) {
    const t = i / RATE;
    // Glottal source: Rosenberg pulse, differentiated (radiated flow).
    phase += (f0(t) * jitter) / RATE;
    if (phase >= 1) {
      phase -= 1; periodIndex++;
      jitter = 1 + (rng() - 0.5) * 0.08;                     // unstable, rough pitch
      shimmer = (periodIndex % 2 ? 1 - rasp : 1) * (1 + (rng() - 0.5) * 0.3); // rasp: period doubling
    }
    const Tp = 0.45, Tn = 0.2;
    const flow = phase < Tp ? 0.5 * (1 - Math.cos(Math.PI * phase / Tp))
      : phase < Tp + Tn ? Math.cos(Math.PI * (phase - Tp) / (2 * Tn)) : 0;
    const pulse = (flow - prevFlow) * 40 * shimmer;
    prevFlow = flow;

    const noise = rng() * 2 - 1;
    const src = pulse * voiceAmp(t) + noise * breath * breathAmp(t) * (0.35 + 0.65 * flow);

    // Parallel formants; F4 ~2.1 kHz is the reference clip's strong "nasal/speaker" resonance.
    const y = r1(src, F1(t), 90) * 1.0
      + r2(src, F2(t), 110) * 0.8
      + r3(src, F3(t), 160) * 0.55
      + r4(src, 2100, 260) * presence
      + rn(noise * breathAmp(t) * breath, 3200, 2200) * 0.9; // breathy "hhh"
    out[i] = hp2(hp1(y));
  }

  // Remove DC, fades, soft saturation for grit, normalize to -1 dBFS.
  let mean = 0; for (const v of out) mean += v; mean /= n;
  let peak = 0; for (let i = 0; i < n; i++) { out[i] -= mean; peak = Math.max(peak, Math.abs(out[i])); }
  for (let i = 0; i < n; i++) out[i] = Math.tanh((out[i] / peak) * 1.8);
  const fo = Math.floor(0.05 * RATE), fi = Math.floor(0.004 * RATE);
  for (let i = 0; i < fi; i++) out[i] *= i / fi;
  for (let i = 0; i < fo; i++) out[n - 1 - i] *= i / fo;
  peak = 0; for (const v of out) peak = Math.max(peak, Math.abs(v));

  const pcm = Buffer.alloc(n * 2);
  out.forEach((v, i) => pcm.writeInt16LE(Math.round((v / peak) * 0.89 * 32767), i * 2));
  const h = Buffer.alloc(44);
  h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVE", 8);
  h.write("fmt ", 12); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
  h.writeUInt32LE(RATE, 24); h.writeUInt32LE(RATE * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34);
  h.write("data", 36); h.writeUInt32LE(pcm.length, 40);
  writeFileSync(join(outDir, `${name}.wav`), Buffer.concat([h, pcm]));
  console.log(`${name}.wav ${dur}s`);
}

const vowel = [
  [0.0, [750, 1250, 2500]],  // "a"
  [0.3, [700, 1150, 2450]],
  [0.6, [420, 850, 2300]],   // "u"
  [1.0, [380, 800, 2250]],   // breathy "hhh" keeps the rounded shape
];

// Reference-like: mid pitch, rough.
synth({ name: "SFX_Hurt_Auhh_Normal", dur: 0.45, seed: 7, rasp: 0.45, breath: 0.35, vowel,
  pitch: [[0, 165], [0.12, 195], [0.5, 150], [1, 105]] });
// Deeper, grumpier.
synth({ name: "SFX_Hurt_Auhh_Kalin", dur: 0.5, seed: 11, rasp: 0.6, breath: 0.4, vowel,
  pitch: [[0, 120], [0.12, 140], [0.5, 105], [1, 75]] });
// Higher, more cartoonish.
synth({ name: "SFX_Hurt_Auhh_Ince", dur: 0.4, seed: 23, rasp: 0.3, breath: 0.3, vowel,
  pitch: [[0, 240], [0.12, 290], [0.5, 220], [1, 160]] });

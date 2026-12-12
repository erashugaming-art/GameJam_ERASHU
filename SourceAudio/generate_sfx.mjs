// Generates the gameplay SFX as 16-bit mono WAV files (no external tools needed).
// Run:  node SourceAudio/generate_sfx.mjs
// Then drag SourceAudio/SFX/*.wav into the Content Browser folder /Game/Audio/SFX
// (keep the file names: the code loads /Game/Audio/SFX/SFX_<Name>).
import { writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const RATE = 44100;
const outDir = join(dirname(fileURLToPath(import.meta.url)), "SFX");
mkdirSync(outDir, { recursive: true });

// Deterministic noise so regenerating gives identical files.
let seed = 1337;
const noise = () => {
  seed = (seed * 1664525 + 1013904223) >>> 0;
  return seed / 2147483648 - 1;
};

const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const env = (t, attack, decay) => (t < attack ? t / attack : Math.exp(-(t - attack) / decay));

function render(seconds, fn) {
  const n = Math.floor(seconds * RATE);
  const out = new Float32Array(n);
  for (let i = 0; i < n; i++) out[i] = fn(i / RATE, i);
  // Normalize, drive into a soft clipper for loudness (louder tails, same peak),
  // short fade-out to avoid clicks, then normalize to -0.5 dBFS.
  const normalize = (target) => {
    let peak = 0;
    for (const v of out) peak = Math.max(peak, Math.abs(v));
    const gain = peak > 0 ? target / peak : 1;
    for (let i = 0; i < n; i++) out[i] *= gain;
  };
  normalize(1);
  const DRIVE = 3.0;
  for (let i = 0; i < n; i++) out[i] = Math.tanh(out[i] * DRIVE);
  const fade = Math.min(n, Math.floor(0.01 * RATE));
  for (let i = 0; i < fade; i++) out[n - 1 - i] *= i / fade;
  normalize(0.944);
  return out;
}

function writeWav(name, samples) {
  const data = Buffer.alloc(samples.length * 2);
  samples.forEach((v, i) => data.writeInt16LE(Math.round(clamp(v, -1, 1) * 32767), i * 2));
  const h = Buffer.alloc(44);
  h.write("RIFF", 0); h.writeUInt32LE(36 + data.length, 4); h.write("WAVE", 8);
  h.write("fmt ", 12); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
  h.writeUInt32LE(RATE, 24); h.writeUInt32LE(RATE * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34);
  h.write("data", 36); h.writeUInt32LE(data.length, 40);
  writeFileSync(join(outDir, `${name}.wav`), Buffer.concat([h, data]));
  console.log(`${name}.wav  ${(samples.length / RATE).toFixed(2)}s`);
}

// Simple one-pole low-pass, used to shape noise.
function lowpass() {
  let y = 0;
  return (x, cutoff) => {
    const a = 1 - Math.exp((-2 * Math.PI * cutoff) / RATE);
    y += a * (x - y);
    return y;
  };
}

// Sine with a running phase so pitch sweeps stay smooth.
function osc() {
  let phase = 0;
  return (freq, shape = "sine") => {
    phase = (phase + freq / RATE) % 1;
    if (shape === "square") return phase < 0.5 ? 1 : -1;
    if (shape === "tri") return 1 - 4 * Math.abs(phase - 0.5);
    return Math.sin(2 * Math.PI * phase);
  };
}

// ATTACK: quick swish (band of noise sweeping up then down) with a soft wet "flick".
{
  const lp1 = lowpass(), lp2 = lowpass(), o = osc();
  writeWav("SFX_Attack", render(0.22, (t) => {
    const sweep = 900 + 3200 * Math.sin(Math.PI * clamp(t / 0.2, 0, 1));
    const n = noise();
    const band = lp1(n, sweep) - lp2(n, sweep * 0.35);
    const flick = o(520 - 1400 * t) * env(t, 0.002, 0.04) * 0.35;
    return band * env(t, 0.03, 0.06) * 1.6 + flick;
  }));
}

// HIT (enemy takes damage): squishy jelly impact, pitch drops fast plus a noise slap.
{
  const lp = lowpass(), o = osc(), o2 = osc();
  writeWav("SFX_Hit", render(0.25, (t) => {
    const f = 90 + 380 * Math.exp(-t / 0.035);
    const body = o(f) * env(t, 0.002, 0.07);
    const wobble = o2(f * 1.5 + 20 * Math.sin(2 * Math.PI * 28 * t)) * env(t, 0.002, 0.05) * 0.4;
    const slap = lp(noise(), 2500) * env(t, 0.001, 0.018) * 1.2;
    return body + wobble + slap;
  }));
}

// HURT (synth fallback, not used in game: SFX_Hurt comes from make_hurt_from_clip.mjs): lower, duller thud with a short descending "oof" tone.
{
  const lp = lowpass(), o = osc(), o2 = osc();
  writeWav("SFX_Hurt_Synth", render(0.38, (t) => {
    const thud = o(60 + 160 * Math.exp(-t / 0.04)) * env(t, 0.002, 0.09);
    const oof = o2(330 - 260 * t, "tri") * env(t, 0.01, 0.12) * 0.45;
    const slap = lp(noise(), 1200) * env(t, 0.001, 0.03);
    return thud + oof + slap;
  }));
}

// ENEMY DEATH: jelly "splat": big noise burst, bubbly pops and a falling tone.
{
  const lp = lowpass(), o = osc(), o2 = osc();
  writeWav("SFX_EnemyDeath", render(0.6, (t) => {
    const splat = lp(noise(), 1800 - 1400 * clamp(t / 0.3, 0, 1)) * env(t, 0.002, 0.09) * 1.3;
    const fall = o(420 * Math.exp(-t / 0.18) + 50) * env(t, 0.005, 0.15) * 0.7;
    const bubbleRate = 18;
    const bubblePhase = (t * bubbleRate) % 1;
    const bubbles = o2(700 + 900 * bubblePhase) * Math.exp(-bubblePhase * 9) * env(t, 0.05, 0.18) * 0.35;
    return splat + fall + bubbles;
  }));
}

// PLAYER DEATH: sad descending three-note phrase with a low rumble underneath.
{
  const lp = lowpass(), o = osc(), sub = osc();
  const notes = [392.0, 311.1, 233.1]; // G4, Eb4, Bb3
  const step = 0.32;
  writeWav("SFX_PlayerDeath", render(1.6, (t) => {
    const idx = Math.min(notes.length - 1, Math.floor(t / step));
    const local = t - idx * step;
    const last = idx === notes.length - 1;
    const bend = last ? Math.exp(-local / 0.6) * 0.25 + 0.75 : 1;
    const vib = 1 + 0.012 * Math.sin(2 * Math.PI * 5.5 * t);
    const tone = o(notes[idx] * bend * vib, "tri") * env(local, 0.01, last ? 0.45 : 0.18);
    const rumble = lp(noise(), 160) * env(t, 0.02, 0.5) * 2.5 + sub(55) * env(t, 0.02, 0.5) * 0.4;
    return tone * 0.8 + rumble;
  }));
}

// LEVEL UP: bright rising arpeggio (C5 E5 G5 C6) with a sparkle tail.
{
  const o = osc(), o2 = osc(), sp = osc();
  const notes = [523.25, 659.25, 783.99, 1046.5];
  const step = 0.09;
  writeWav("SFX_LevelUp", render(1.0, (t) => {
    const idx = Math.min(notes.length - 1, Math.floor(t / step));
    const local = t - idx * step;
    const last = idx === notes.length - 1;
    const f = notes[idx];
    const tone = (o(f, "square") * 0.35 + o2(f * 2, "tri") * 0.4) * env(local, 0.004, last ? 0.35 : 0.08);
    const sparkle = sp(2093 + 600 * Math.sin(2 * Math.PI * 9 * t)) *
      env(Math.max(0, t - 0.3), 0.02, 0.25) * (t > 0.3 ? 0.25 : 0) * (0.6 + 0.4 * Math.sin(2 * Math.PI * 23 * t));
    return tone + sparkle;
  }));
}

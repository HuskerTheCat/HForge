// Makes the starter sounds in samples/: a drum kit and three pitched sounds.
// Run it from the HForge folder with: node tools/makeSamples.mjs
import { mkdirSync, writeFileSync } from 'node:fs';

const RATE = 44100;
const TAU = Math.PI * 2;

// the same noise every run, so rerunning gives the same files
let seed = 12345;
const noise = () => {
  seed = (seed * 1664525 + 1013904223) >>> 0;
  return seed / 2147483648 - 1;
};

// a buffer of that many seconds, one value per sample
function make(seconds, sample) {
  return Float32Array.from({ length: Math.round(seconds * RATE) }, (_, i) => sample(i / RATE));
}

const decay = (t, tau) => Math.exp(-t / tau);

// takes the low end off, so noise sounds like metal and air
function highPass(buffer, cutoff) {
  const a = Math.exp(-TAU * cutoff / RATE);
  let lastIn = 0, lastOut = 0;
  return buffer.map(x => {
    lastOut = a * (lastOut + x - lastIn);
    lastIn = x;
    return lastOut;
  });
}

// a sine that glides from one pitch down to another
function sweep(seconds, from, to, glide, tau) {
  let phase = 0;
  return make(seconds, t => {
    phase += TAU * (to + (from - to) * decay(t, glide)) / RATE;
    return Math.sin(phase) * decay(t, tau);
  });
}

function mix(...buffers) {
  const out = new Float32Array(Math.max(...buffers.map(b => b.length)));
  for (const b of buffers) b.forEach((x, i) => { out[i] += x; });
  return out;
}

const scaled = (buffer, gain) => buffer.map(x => x * gain);

// 16 bit mono, as loud as it can be without clipping
function toWav(buffer) {
  const peak = buffer.reduce((most, x) => Math.max(most, Math.abs(x)), 0);
  const data = Buffer.alloc(44 + buffer.length * 2);
  data.write('RIFF', 0); data.writeUInt32LE(36 + buffer.length * 2, 4); data.write('WAVEfmt ', 8);
  data.writeUInt32LE(16, 16); data.writeUInt16LE(1, 20); data.writeUInt16LE(1, 22);
  data.writeUInt32LE(RATE, 24); data.writeUInt32LE(RATE * 2, 28); data.writeUInt16LE(2, 32); data.writeUInt16LE(16, 34);
  data.write('data', 36); data.writeUInt32LE(buffer.length * 2, 40);
  buffer.forEach((x, i) => data.writeInt16LE(Math.round(x / peak * 0.9 * 32767), 44 + i * 2));
  return data;
}

const hat = (seconds, tau) => highPass(make(seconds, t => noise() * decay(t, tau)), 7000);

// file names match the rows of the drum grid
const kit = {
  'kick': mix(sweep(0.5, 160, 48, 0.03, 0.15), make(0.5, t => noise() * decay(t, 0.002) * 0.4)),
  'snare': mix(sweep(0.3, 220, 180, 0.02, 0.06), scaled(highPass(make(0.3, t => noise() * decay(t, 0.09)), 1500), 0.8)),
  'clap': highPass(make(0.35, t => noise() * (decay(t % 0.011, 0.004) * (t < 0.033 ? 1 : 0) + decay(t, 0.09) * 0.6)), 1000),
  'rim': mix(sweep(0.1, 900, 800, 0.01, 0.015), make(0.1, t => noise() * decay(t, 0.003))),
  'closed hat': hat(0.12, 0.025),
  'open hat': hat(0.6, 0.18),
  'low tom': sweep(0.6, 140, 95, 0.05, 0.2),
  'mid tom': sweep(0.5, 190, 135, 0.05, 0.17),
  'high tom': sweep(0.45, 250, 185, 0.05, 0.15),
  'crash': highPass(make(1.6, t => noise() * decay(t, 0.5)), 4500),
  'ride': mix(highPass(make(1.2, t => noise() * decay(t, 0.3)), 6000),
              make(1.2, t => (Math.sin(TAU * 3100 * t) + Math.sin(TAU * 4700 * t)) * 0.15 * decay(t, 0.4))),
};

// pitched sounds are all played on C4 (261.63 Hz), the sampler tunes them for the other notes
const C4 = 261.63;

// a plucked string: noise going round a loop that gets smoother each lap
function pluck() {
  const length = Math.round(RATE / C4);
  const ring = Float32Array.from({ length }, noise);
  const out = new Float32Array(Math.round(1.8 * RATE));

  for (let n = 0; n < out.length; n++) {
    const i = n % length;
    out[n] = ring[i];
    ring[i] = (ring[i] + ring[(i + 1) % length]) * 0.4985;
  }
  return out;
}

// sines at bell-like ratios, the higher ones fading faster
const bell = make(2.5, t => [[1, 1, 1.5], [2.76, 0.6, 1.0], [5.4, 0.35, 0.6], [8.93, 0.2, 0.35]]
  .reduce((sum, [ratio, level, tau]) => sum + Math.sin(TAU * C4 * ratio * t) * level * decay(t, tau), 0));

const sub = make(1.5, t => (Math.sin(TAU * C4 * t) + 0.3 * Math.sin(TAU * C4 * 2 * t)) * Math.min(1, t / 0.005) * decay(t, 0.7));

mkdirSync('samples/Starter Kit', { recursive: true });
for (const [name, buffer] of Object.entries(kit)) writeFileSync(`samples/Starter Kit/${name}.wav`, toWav(buffer));
writeFileSync('samples/Pluck.wav', toWav(pluck()));
writeFileSync('samples/Bell.wav', toWav(bell));
writeFileSync('samples/Sub.wav', toWav(sub));
console.log(`Made ${Object.keys(kit).length} drum sounds and 3 pitched sounds in samples/`);

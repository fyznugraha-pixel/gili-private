import fs from "node:fs";
import path from "node:path";

const SAMPLE_RATE = 48000;
const OUT_DIR = path.resolve(process.cwd(), "public", "audio");

function ensureDir(dir) {
  fs.mkdirSync(dir, { recursive: true });
}

function writeStereoWav(filename, samplesL, samplesR) {
  const numSamples = samplesL.length;
  const dataSize = numSamples * 4;
  const buffer = Buffer.alloc(44 + dataSize);

  buffer.write("RIFF", 0);
  buffer.writeUInt32LE(36 + dataSize, 4);
  buffer.write("WAVE", 8);
  buffer.write("fmt ", 12);
  buffer.writeUInt32LE(16, 16);
  buffer.writeUInt16LE(1, 20);
  buffer.writeUInt16LE(2, 22);
  buffer.writeUInt32LE(SAMPLE_RATE, 24);
  buffer.writeUInt32LE(SAMPLE_RATE * 4, 28);
  buffer.writeUInt16LE(4, 32);
  buffer.writeUInt16LE(16, 34);
  buffer.write("data", 36);
  buffer.writeUInt32LE(dataSize, 40);

  for (let i = 0; i < numSamples; i++) {
    const l = Math.max(-0.98, Math.min(0.98, samplesL[i]));
    const r = Math.max(-0.98, Math.min(0.98, samplesR[i]));
    buffer.writeInt16LE(Math.round(l * 32767), 44 + i * 4);
    buffer.writeInt16LE(Math.round(r * 32767), 46 + i * 4);
  }

  fs.writeFileSync(path.join(OUT_DIR, filename), buffer);
}

function seededRand(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s * 1664525 + 1013904223) >>> 0;
    return (s / 0x100000000) * 2 - 1;
  };
}

function midiToFreq(midi) {
  return 440 * Math.pow(2, (midi - 69) / 12);
}

function generateBgm() {
  const bpm = 100;
  const beatSec = 60 / bpm;
  const barSec = beatSec * 4;
  const bars = 8;
  const totalSec = barSec * bars;
  const totalSamples = Math.round(totalSec * SAMPLE_RATE);

  const rawL = new Float64Array(totalSamples);
  const rawR = new Float64Array(totalSamples);

  const progression = [
    { root: 41, chord: [53, 57, 60, 64, 67] }, // Fmaj9
    { root: 40, chord: [52, 55, 59, 62, 67] }, // Em7add11
    { root: 38, chord: [50, 53, 57, 60, 64] }, // Dm9
    { root: 43, chord: [48, 55, 59, 62, 64] }, // Cmaj9/G
  ];

  // Warm electric pad & Rhodes chords on a circular buffer for clickless loop
  for (let bar = 0; bar < bars; bar++) {
    const chordSpec = progression[Math.floor(bar / 2) % progression.length];
    const barStart = bar * barSec;

    // Chord events: bar start + gentle syncopated push on beat 2.5
    const hits = [
      { offset: 0, dur: barSec * 0.94, gain: 0.14 },
      { offset: beatSec * 2.5, dur: beatSec * 1.35, gain: 0.085 },
    ];

    for (const hit of hits) {
      const startSample = Math.floor((barStart + hit.offset) * SAMPLE_RATE);
      const lenSamples = Math.floor(hit.dur * SAMPLE_RATE);

      chordSpec.chord.forEach((midi, voiceIdx) => {
        const freq = midiToFreq(midi);
        const detune = (voiceIdx % 2 === 0 ? 1 : -1) * 0.0022;
        const pan = 0.5 + (voiceIdx - 2) * 0.12;
        const gainL = hit.gain * Math.cos(pan * Math.PI * 0.5);
        const gainR = hit.gain * Math.sin(pan * Math.PI * 0.5);

        for (let i = 0; i < lenSamples; i++) {
          const t = i / SAMPLE_RATE;
          const idx = (startSample + i) % totalSamples;
          const env =
            Math.min(1, t / 0.035) *
            Math.exp(-t * 1.45) *
            Math.min(1, (hit.dur - t) / 0.08);
          const tine = Math.exp(-t * 22) * 0.25;
          const fundamental =
            Math.sin(2 * Math.PI * freq * t) +
            0.18 * Math.sin(2 * Math.PI * freq * 2 * t) * Math.exp(-t * 2.8) +
            tine * Math.sin(2 * Math.PI * freq * 3 * t);
          const chorus = Math.sin(2 * Math.PI * freq * (1 + detune) * t) * 0.35;
          const val = (fundamental + chorus) * env * 0.32;
          rawL[idx] += val * gainL;
          rawR[idx] += val * gainR;
        }
      });
    }

    // Subtle deep sub-bass anchoring beats 1 and 3
    for (const beatOffset of [0, beatSec * 2]) {
      const startSample = Math.floor((barStart + beatOffset) * SAMPLE_RATE);
      const lenSamples = Math.floor(beatSec * 1.65 * SAMPLE_RATE);
      const bassFreq = midiToFreq(chordSpec.root);
      for (let i = 0; i < lenSamples; i++) {
        const t = i / SAMPLE_RATE;
        const idx = (startSample + i) % totalSamples;
        const env = Math.min(1, t / 0.025) * Math.exp(-t * 2.1);
        const val =
          (Math.sin(2 * Math.PI * bassFreq * t) +
            0.12 * Math.sin(2 * Math.PI * bassFreq * 2 * t)) *
          env *
          0.16;
        rawL[idx] += val;
        rawR[idx] += val;
      }
    }
  }

  // Soft muted felt kick (beats 1 & 3) and brushed micro-shaker (eighth notes)
  const rng = seededRand(40219);
  for (let beat = 0; beat < bars * 4; beat++) {
    const beatStart = Math.floor(beat * beatSec * SAMPLE_RATE);

    if (beat % 2 === 0) {
      const kickLen = Math.floor(0.16 * SAMPLE_RATE);
      let phase = 0;
      for (let i = 0; i < kickLen; i++) {
        const t = i / SAMPLE_RATE;
        const idx = (beatStart + i) % totalSamples;
        const f = 44 + 62 * Math.exp(-t * 34);
        phase += (2 * Math.PI * f) / SAMPLE_RATE;
        const env = Math.min(1, t / 0.004) * Math.exp(-t * 22);
        const val = Math.sin(phase) * env * 0.14;
        rawL[idx] += val;
        rawR[idx] += val;
      }
    }

    // Soft brushed micro-percussion on 8th-note offbeats
    const halfBeatStart = Math.floor((beat + 0.5) * beatSec * SAMPLE_RATE);
    const hatLen = Math.floor(0.045 * SAMPLE_RATE);
    let hpPrev = 0;
    for (let i = 0; i < hatLen; i++) {
      const t = i / SAMPLE_RATE;
      const idx = (halfBeatStart + i) % totalSamples;
      const noise = rng();
      const high = noise - hpPrev;
      hpPrev = noise * 0.85;
      const env = Math.exp(-t * 95) * Math.min(1, t / 0.002);
      const val = high * env * 0.018;
      rawL[idx] += val * 0.9;
      rawR[idx] += val * 1.1;
    }
  }

  // Circular stereo ambient delay reflections + soft limiting for seamless 8-bar loop
  const outL = new Float64Array(totalSamples);
  const outR = new Float64Array(totalSamples);
  const tapL1 = Math.floor(0.175 * SAMPLE_RATE);
  const tapL2 = Math.floor(0.36 * SAMPLE_RATE);
  const tapR1 = Math.floor(0.22 * SAMPLE_RATE);
  const tapR2 = Math.floor(0.41 * SAMPLE_RATE);

  for (let i = 0; i < totalSamples; i++) {
    const wetL =
      0.16 * rawR[(i - tapL1 + totalSamples) % totalSamples] +
      0.09 * rawL[(i - tapL2 + totalSamples) % totalSamples];
    const wetR =
      0.16 * rawL[(i - tapR1 + totalSamples) % totalSamples] +
      0.09 * rawR[(i - tapR2 + totalSamples) % totalSamples];

    outL[i] = Math.tanh((rawL[i] + wetL) * 0.9) * 0.48;
    outR[i] = Math.tanh((rawR[i] + wetR) * 0.9) * 0.48;
  }

  writeStereoWav("bgm-gili-100bpm.wav", outL, outR);
}

function generateSfxBassDrop() {
  const len = Math.floor(0.68 * SAMPLE_RATE);
  const l = new Float64Array(len);
  const r = new Float64Array(len);
  let phase = 0;
  for (let i = 0; i < len; i++) {
    const t = i / SAMPLE_RATE;
    const f = 38 + 64 * Math.exp(-t * 6.5);
    phase += (2 * Math.PI * f) / SAMPLE_RATE;
    const env = Math.min(1, t / 0.006) * Math.exp(-t * 4.2);
    const val = (Math.sin(phase) + 0.15 * Math.sin(phase * 2) * Math.exp(-t * 14)) * env * 0.55;
    l[i] = val;
    r[i] = val;
  }
  writeStereoWav("sfx-bass-drop.wav", l, r);
}

function generateSfxHoverTick() {
  const len = Math.floor(0.09 * SAMPLE_RATE);
  const l = new Float64Array(len);
  const r = new Float64Array(len);
  let phase = 0;
  for (let i = 0; i < len; i++) {
    const t = i / SAMPLE_RATE;
    const f = 780 + 920 * Math.exp(-t * 90);
    phase += (2 * Math.PI * f) / SAMPLE_RATE;
    const env = Math.min(1, t / 0.0015) * Math.exp(-t * 68);
    const val = Math.sin(phase) * env * 0.36;
    l[i] = val * 0.96;
    r[i] = val * 1.0;
  }
  writeStereoWav("sfx-hover-tick.wav", l, r);
}

function generateSfxSpringPop() {
  const len = Math.floor(0.26 * SAMPLE_RATE);
  const l = new Float64Array(len);
  const r = new Float64Array(len);
  let phase = 0;
  for (let i = 0; i < len; i++) {
    const t = i / SAMPLE_RATE;
    const f = 510 - 270 * Math.exp(-t * 28) + 70 * Math.exp(-t * 45) * Math.sin(t * 95);
    phase += (2 * Math.PI * f) / SAMPLE_RATE;
    const env = Math.min(1, t / 0.005) * Math.exp(-t * 17);
    const val = (Math.sin(phase) + 0.2 * Math.sin(phase * 1.5)) * env * 0.4;
    l[i] = val;
    r[i] = val;
  }
  writeStereoWav("sfx-spring-pop.wav", l, r);
}

function generateSfxTileClick() {
  const len = Math.floor(0.08 * SAMPLE_RATE);
  const l = new Float64Array(len);
  const r = new Float64Array(len);
  for (let i = 0; i < len; i++) {
    const t = i / SAMPLE_RATE;
    const body = Math.sin(2 * Math.PI * 290 * t) * Math.exp(-t * 55) * 0.34;
    const click = Math.sin(2 * Math.PI * 1350 * t) * Math.exp(-t * 140) * 0.25;
    const val = (body + click) * Math.min(1, t / 0.001);
    l[i] = val;
    r[i] = val;
  }
  writeStereoWav("sfx-tile-click.wav", l, r);
}

function generateSfxSweepWhoosh() {
  const len = Math.floor(0.58 * SAMPLE_RATE);
  const l = new Float64Array(len);
  const r = new Float64Array(len);
  const rng = seededRand(88317);
  let lp = 0;
  let bp = 0;
  for (let i = 0; i < len; i++) {
    const t = i / SAMPLE_RATE;
    const norm = t / 0.58;
    const cutoff = 0.04 + 0.16 * Math.sin(Math.PI * norm);
    const noise = rng();
    lp += cutoff * (noise - lp);
    bp += 0.25 * (lp - bp);
    const env = Math.sin(Math.PI * norm) ** 1.4;
    const val = (lp - bp * 0.45) * env * 0.46;
    l[i] = val * (1.0 - norm * 0.18);
    r[i] = val * (0.82 + norm * 0.18);
  }
  writeStereoWav("sfx-sweep-whoosh.wav", l, r);
}

function generateSfxDockSnap() {
  const len = Math.floor(0.22 * SAMPLE_RATE);
  const l = new Float64Array(len);
  const r = new Float64Array(len);
  let phase = 0;
  for (let i = 0; i < len; i++) {
    const t = i / SAMPLE_RATE;
    const f = 98 + 82 * Math.exp(-t * 32);
    phase += (2 * Math.PI * f) / SAMPLE_RATE;
    const latch = Math.sin(2 * Math.PI * 1720 * t) * Math.exp(-t * 120) * 0.22;
    const thud = Math.sin(phase) * Math.exp(-t * 24) * 0.44;
    const val = (latch + thud) * Math.min(1, t / 0.0015);
    l[i] = val;
    r[i] = val;
  }
  writeStereoWav("sfx-dock-snap.wav", l, r);
}

ensureDir(OUT_DIR);
generateBgm();
generateSfxBassDrop();
generateSfxHoverTick();
generateSfxSpringPop();
generateSfxTileClick();
generateSfxSweepWhoosh();
generateSfxDockSnap();
console.log("Generated 7 deterministic WAV audio assets in", OUT_DIR);

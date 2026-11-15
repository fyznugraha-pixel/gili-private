import { Easing, interpolate, spring } from "remotion";
import { GILI_SPRINGS } from "./tokens";

export type GiliSpringPreset = keyof typeof GILI_SPRINGS;

export const EASE_GILI_OUT = Easing.bezier(0.22, 1, 0.36, 1);
export const EASE_GILI_IN_OUT = Easing.bezier(0.4, 0, 0.2, 1);

export function msToFrames(ms: number, fps: number): number {
  return Math.max(1, Math.round((ms / 1000) * fps));
}

export function clampedInterpolate(
  frame: number,
  inputRange: readonly number[],
  outputRange: readonly number[],
  easing: (t: number) => number = EASE_GILI_OUT
): number {
  return interpolate(frame, [...inputRange], [...outputRange], {
    extrapolateLeft: "clamp",
    extrapolateRight: "clamp",
    easing,
  });
}

export function giliSpring(
  frame: number,
  fps: number,
  preset: GiliSpringPreset = "smooth",
  delayFrames = 0
): number {
  return spring({
    frame: Math.max(0, frame - delayFrames),
    fps,
    config: GILI_SPRINGS[preset],
  });
}

export const TIMELINE_PRESETS = {
  main96s: {
    fps: 60,
    totalSeconds: 96,
    scenes: [
      { id: "S01", label: "Hook", durationSec: 4 },
      { id: "S02", label: "Notch Morph", durationSec: 8 },
      { id: "S03", label: "Control Center", durationSec: 8 },
      { id: "S04", label: "Media & Lirik", durationSec: 10 },
      { id: "S05", label: "File Shelf & Tools", durationSec: 12 },
      { id: "S06", label: "Taskbar Dock & Auto Layout", durationSec: 10 },
      { id: "S07", label: "Galeri 40+ Modul", durationSec: 10 },
      { id: "S08", label: "Jendela Sistem Part 1", durationSec: 8 },
      { id: "S09", label: "Jendela Sistem Part 2", durationSec: 8 },
      { id: "S10", label: "Tema Solid vs Liquid", durationSec: 8 },
      { id: "S11", label: "Mini Player & Flow", durationSec: 5 },
      { id: "S12", label: "Penutup CTA", durationSec: 5 },
    ],
  },
  cut30s: { fps: 30, totalSeconds: 30 },
  cut15s: { fps: 30, totalSeconds: 15 },
} as const;

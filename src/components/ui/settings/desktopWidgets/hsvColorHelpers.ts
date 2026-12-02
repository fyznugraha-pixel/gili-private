import type {
  BackgroundMode,
  ColorRoleSource,
  RgbaColor,
  WidgetStyleConfig,
  WidgetVisualStyle,
} from "../../../../services/desktopWidgetsService";

export type ColorRoleKey = "text_primary" | "text_secondary" | "accent" | "card_color";

const clamp01 = (v: number) => Math.max(0, Math.min(1, v));

export function rgbToHsv(r: number, g: number, b: number): [number, number, number] {
  const rn = r / 255;
  const gn = g / 255;
  const bn = b / 255;
  const max = Math.max(rn, gn, bn);
  const min = Math.min(rn, gn, bn);
  const d = max - min;
  let h = 0;
  if (d !== 0) {
    if (max === rn) h = ((gn - bn) / d) % 6;
    else if (max === gn) h = (bn - rn) / d + 2;
    else h = (rn - gn) / d + 4;
    h *= 60;
    if (h < 0) h += 360;
  }
  const s = max === 0 ? 0 : d / max;
  return [h, s, max];
}

const clampByte = (n: number) => Math.max(0, Math.min(255, Math.round(n)));

export function srgbRelativeLuminance(r: number, g: number, b: number): number {
  const toLinear = (ch: number) => {
    const v = Math.max(0, Math.min(255, ch)) / 255;
    return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * toLinear(r) + 0.7152 * toLinear(g) + 0.0722 * toLinear(b);
}

export function hsvToRgb(h: number, s: number, v: number): [number, number, number] {
  const safeH = Number.isFinite(h) ? ((h % 360) + 360) % 360 : 0;
  const safeS = clamp01(Number.isFinite(s) ? s : 0);
  const safeV = clamp01(Number.isFinite(v) ? v : 0);
  const c = safeV * safeS;
  const x = c * (1 - Math.abs(((safeH / 60) % 2) - 1));
  const m = safeV - c;
  let r = 0;
  let g = 0;
  let b = 0;
  if (safeH < 60) [r, g, b] = [c, x, 0];
  else if (safeH < 120) [r, g, b] = [x, c, 0];
  else if (safeH < 180) [r, g, b] = [0, c, x];
  else if (safeH < 240) [r, g, b] = [0, x, c];
  else if (safeH < 300) [r, g, b] = [x, 0, c];
  else [r, g, b] = [c, 0, x];
  return [
    clampByte((r + m) * 255),
    clampByte((g + m) * 255),
    clampByte((b + m) * 255),
  ];
}

/** Ensures dragging the hue slider from achromatic white, black, or gray immediately shifts to a chromatic color without blowing out chromatic dark themes. */
export function applyHueDrag(current: RgbaColor, nextHue: number): RgbaColor {
  const [, s, v] = rgbToHsv(current.r, current.g, current.b);
  const effectiveS = s < 0.12 ? 0.72 : s;
  const effectiveV = v < 0.04 || (s < 0.12 && v < 0.15) ? 0.85 : v;
  const [r, g, b] = hsvToRgb(nextHue, effectiveS, effectiveV);
  return { r, g, b, a: current.a };
}

export function shouldAutoPromoteBackgroundMode(
  role: ColorRoleKey,
  backgroundMode: BackgroundMode,
  visualStyle: WidgetVisualStyle
): BackgroundMode | null {
  if (role !== "card_color" || backgroundMode !== "none") {
    return null;
  }
  return visualStyle === "modern" ? "glass" : "solid";
}

function customCardAlpha(src?: ColorRoleSource): number | null {
  if (!src || src.mode !== "custom") return null;
  return Math.max(0.15, clamp01(src.color.a));
}

export function computePreviewCardAlpha(style: WidgetStyleConfig): number {
  const customA = customCardAlpha(style.card_color);
  switch (style.background_mode) {
    case "none":
      return 0;
    case "subtle_tint":
      return Math.max(0.1, Math.min(0.25, style.tint_opacity));
    case "glass":
      return customA !== null ? Math.max(0.12, Math.min(0.78, customA * 0.56)) : 0.52;
    case "solid":
    default:
      return customA !== null ? Math.max(0.15, Math.min(0.96, customA * 0.96)) : 0.96;
  }
}

export interface NavbarAccentPalette {
  fill: string;
  text: string;
  inkDark: string;
  inkLight: string;
  tintDark: string;
  tintLight: string;
}

const CALIBRATED_ACCENTS: Record<string, NavbarAccentPalette> = {
  "#3882f6": {
    fill: "#2563eb",
    text: "#ffffff",
    inkDark: "#7cb3fa",
    inkLight: "#1d4ed8",
    tintDark: "rgba(37, 99, 235, 0.22)",
    tintLight: "rgba(29, 78, 216, 0.12)",
  },
  "#2563eb": {
    fill: "#2563eb",
    text: "#ffffff",
    inkDark: "#7cb3fa",
    inkLight: "#1d4ed8",
    tintDark: "rgba(37, 99, 235, 0.22)",
    tintLight: "rgba(29, 78, 216, 0.12)",
  },
  "#14b8a6": {
    fill: "#0f766e",
    text: "#ffffff",
    inkDark: "#5eead4",
    inkLight: "#0f766e",
    tintDark: "rgba(15, 118, 110, 0.22)",
    tintLight: "rgba(15, 118, 110, 0.12)",
  },
  "#0f766e": {
    fill: "#0f766e",
    text: "#ffffff",
    inkDark: "#5eead4",
    inkLight: "#0f766e",
    tintDark: "rgba(15, 118, 110, 0.22)",
    tintLight: "rgba(15, 118, 110, 0.12)",
  },
  "#a855f7": {
    fill: "#7e22ce",
    text: "#ffffff",
    inkDark: "#d8b4fe",
    inkLight: "#6b21a8",
    tintDark: "rgba(126, 34, 206, 0.22)",
    tintLight: "rgba(107, 33, 168, 0.12)",
  },
  "#f43f5e": {
    fill: "#be123c",
    text: "#ffffff",
    inkDark: "#fda4af",
    inkLight: "#be123c",
    tintDark: "rgba(190, 18, 60, 0.22)",
    tintLight: "rgba(190, 18, 60, 0.12)",
  },
  "#f59e0b": {
    fill: "#b45309",
    text: "#ffffff",
    inkDark: "#fcd34d",
    inkLight: "#92400e",
    tintDark: "rgba(180, 83, 9, 0.22)",
    tintLight: "rgba(146, 64, 14, 0.12)",
  },
  "#22c55e": {
    fill: "#15803d",
    text: "#ffffff",
    inkDark: "#6ee7b7",
    inkLight: "#166534",
    tintDark: "rgba(21, 128, 61, 0.22)",
    tintLight: "rgba(22, 101, 52, 0.12)",
  },
};

function parseHexRgb(hex: string): [number, number, number] | null {
  const clean = hex.trim().replace(/^#/, "");
  if (!/^[0-9a-fA-F]{6}$/.test(clean)) return null;
  return [
    parseInt(clean.slice(0, 2), 16),
    parseInt(clean.slice(2, 4), 16),
    parseInt(clean.slice(4, 6), 16),
  ];
}

/** Resolves calibrated WCAG AA accent tokens for dark and light navbar surfaces. */
export function resolveNavbarAccentPalette(accent?: string | null): NavbarAccentPalette {
  const key = (accent || "#3882f6").trim().toLowerCase();
  if (CALIBRATED_ACCENTS[key]) {
    return CALIBRATED_ACCENTS[key];
  }
  const rgb = parseHexRgb(key);
  if (!rgb) {
    return CALIBRATED_ACCENTS["#3882f6"];
  }
  const [r, g, b] = rgb;
  const luma = (0.299 * r + 0.587 * g + 0.114 * b) / 255;
  return {
    fill: luma > 0.62 ? "#2563eb" : `#${key.replace(/^#/, "")}`,
    text: "#ffffff",
    inkDark: `rgb(${Math.min(255, Math.round(r + (255 - r) * 0.45))}, ${Math.min(255, Math.round(g + (255 - g) * 0.45))}, ${Math.min(255, Math.round(b + (255 - b) * 0.45))})`,
    inkLight: `rgb(${Math.round(r * 0.65)}, ${Math.round(g * 0.65)}, ${Math.round(b * 0.65)})`,
    tintDark: `rgba(${r}, ${g}, ${b}, 0.22)`,
    tintLight: `rgba(${r}, ${g}, ${b}, 0.12)`,
  };
}

/** Writes calibrated `--mod-accent-*` custom properties onto a target element. */
export function applyNavbarAccentCssVars(
  target: HTMLElement | null,
  accent: string | null | undefined,
  isLightSurface: boolean
): void {
  if (!target) return;
  const p = resolveNavbarAccentPalette(accent);
  target.style.setProperty("--mod-accent-fill", p.fill);
  target.style.setProperty("--mod-accent-text", p.text);
  target.style.setProperty("--mod-accent-ink", isLightSurface ? p.inkLight : p.inkDark);
  target.style.setProperty("--mod-accent-tint", isLightSurface ? p.tintLight : p.tintDark);
}

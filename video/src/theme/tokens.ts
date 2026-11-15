export const GILI_VIDEO_TOKENS = {
  bgCanvas: "#090a0d",
  surfaceSolid: "#0f1117",
  surfaceCard: "#14161c",
  surfaceElevated: "#1a1d26",
  borderHairline: "rgba(255, 255, 255, 0.10)",
  borderStrong: "rgba(255, 255, 255, 0.18)",
  textPrimary: "#f4f4f5",
  textMuted: "#b9c0cc",
  textSubtle: "#7c8596",
  accentFill: "#2563eb",
  accentInk: "#7cb3fa",
  accentTint: "rgba(37, 99, 235, 0.22)",
  statusOk: "#67cfa3",
  radiusCard: 16,
  radiusCapsule: 12,
  radiusPill: 9999,
  safeAreaX: 120,
  safeAreaY: 100,
} as const;

export type GiliThemeMode = "solid" | "liquid";

export const GILI_ACCENTS = {
  sapphire: "#3882f6",
  emerald: "#34c3a0",
  lavender: "#a78bfa",
  amber: "#f5b531",
  crimson: "#f43f5e",
  cyan: "#38bdf8",
  teal: "#14b8a6",
} as const;

export const GILI_NOTCH_SIZES = {
  compact: { width: 52, height: 7, radius: 4 },
  idle: { width: 256, height: 32, compactWidth: 224, largeWidth: 300, earRadius: 10 },
  hover: { width: 296, height: 42, earRadius: 12, bottomRadius: 16 },
  expanded: { width: 680, height: 292, radius: 32, earRadius: 18 },
  quickTodo: { width: 560, heightCompact: 218, heightExpanded: 342, radius: 28 },
  quickAiChat: { width: 520, heightIdle: 148, heightReply: 372, radius: 28 },
  waterToast: { width: 460, height: 84, radius: 24 },
} as const;

export const GILI_DOCK_METRICS = {
  height: 48,
  floatingMargin: 8,
  radius: 14,
  pillRadius: 10,
  itemGap: 4,
} as const;

export const GILI_SPRINGS = {
  smooth: { stiffness: 290, damping: 24, mass: 0.76 },
  snappy: { stiffness: 420, damping: 32, mass: 0.85 },
  gentle: { stiffness: 220, damping: 26, mass: 0.9 },
  module: { stiffness: 340, damping: 28, mass: 0.8 },
} as const;

export const GILI_SURFACE_MODES: Record<
  GiliThemeMode,
  {
    notchMode: "solid" | "glass";
    dockStyle: "solid" | "liquid";
    background: string;
    surface: string;
    stroke: string;
    opacityPercent: number;
    blurPx: number;
    backdropFilter: string;
    boxShadow: string;
  }
> = {
  solid: {
    notchMode: "solid",
    dockStyle: "solid",
    background: "#000000",
    surface: "rgba(10, 10, 14, 0.96)",
    stroke: "rgba(255, 255, 255, 0.12)",
    opacityPercent: 100,
    blurPx: 0,
    backdropFilter: "none",
    boxShadow: "0 18px 44px rgba(0, 0, 0, 0.58)",
  },
  liquid: {
    notchMode: "glass",
    dockStyle: "liquid",
    background: "rgba(18, 18, 26, 0.68)",
    surface: "rgba(16, 16, 24, 0.58)",
    stroke: "rgba(255, 255, 255, 0.24)",
    opacityPercent: 72,
    blurPx: 36,
    backdropFilter: "blur(36px) saturate(190%)",
    boxShadow: "0 20px 52px rgba(0, 0, 0, 0.45), inset 0 1px 0 rgba(255, 255, 255, 0.22)",
  },
};

export const GILI_TYPOGRAPHY = {
  fontFamily: "Inter, 'Segoe UI', system-ui, sans-serif",
  heroDisplay: { size: 70, lineHeight: 1.06, weight: 700, tracking: -0.03 },
  sectionHeadline: { size: 54, lineHeight: 1.1, weight: 700, tracking: -0.025 },
  badge: { size: 22, lineHeight: 1.2, weight: 600, tracking: 0.02 },
  caption: { size: 28, lineHeight: 1.35, weight: 500, tracking: -0.01 },
} as const;

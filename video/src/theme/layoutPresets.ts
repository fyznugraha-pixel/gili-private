export type VideoLayoutMode = "9x16" | "16x9";

export interface LayoutPreset {
  mode: VideoLayoutMode;
  width: number;
  height: number;
  safeZone: {
    top: number;
    bottom: number;
    left: number;
    right: number;
    contentWidth: number;
    contentHeight: number;
  };
  headlineSize: number;
  subheadlineSize: number;
  badgeSize: number;
  notchScale: number;
  dockScale: number;
  flyoutScale: number;
  splitDirection: "vertical" | "horizontal";
}

const PRESET_9X16: LayoutPreset = {
  mode: "9x16",
  width: 1080,
  height: 1920,
  safeZone: {
    top: 220,
    bottom: 360,
    left: 72,
    right: 140,
    contentWidth: 868,
    contentHeight: 1340,
  },
  headlineSize: 66,
  subheadlineSize: 28,
  badgeSize: 20,
  notchScale: 1.24,
  dockScale: 1.0,
  flyoutScale: 1.15,
  splitDirection: "vertical",
};

const PRESET_16X9: LayoutPreset = {
  mode: "16x9",
  width: 1920,
  height: 1080,
  safeZone: {
    top: 84,
    bottom: 84,
    left: 112,
    right: 112,
    contentWidth: 1696,
    contentHeight: 912,
  },
  headlineSize: 62,
  subheadlineSize: 26,
  badgeSize: 18,
  notchScale: 1.18,
  dockScale: 1.05,
  flyoutScale: 1.06,
  splitDirection: "horizontal",
};

export function getLayoutPreset(layout: VideoLayoutMode): LayoutPreset {
  return layout === "16x9" ? PRESET_16X9 : PRESET_9X16;
}

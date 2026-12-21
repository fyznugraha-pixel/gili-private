export type NavbarShape = "anchored" | "floating" | "fullWidth";
export type NavbarFullWidthAlign = "left" | "center" | "right";
export type NavbarPosition = "bottom" | "top" | "left" | "right";
export type NavbarStyle = "solid" | "liquid" | "followNotch";
export type NavbarModuleStyle = "colorful" | "followTaskbar" | "custom";
export type NavbarBackground = "followNotch" | "black" | "custom";
export type NavbarIconSpacing = "tight" | "normal" | "roomy";
export type NavbarIconTheme =
  | "fluent"
  | "windows"
  | "ios"
  | "glass"
  | "monochrome"
  | "tinted"
  | "circle"
  | "retro"
  | "neon"
  | "clay"
  | "outline"
  | "pastel"
  | "sticker"
  | "contrast";
export type NavbarAutoHideMode = "normal" | "maxsize";
export type NavbarWindowAnimation = "genie" | "normal";
export type NavbarStartMenuStyle = "classic" | "launchpad" | "dual_pane" | "compact";
export type NavbarStartIconStyle =
  | "windows11"
  | "monochrome"
  | "classic"
  | "win7_orb"
  | "win_retro"
  | "win_accent"
  | "win_outline"
  | "aurora_tile"
  | "win_bloom"
  | "win_pearl"
  | "win_metro"
  | "grid";
export type NavbarSearchButtonStyle = "icon" | "pill" | "spotlight" | "circle";
export type NavbarSearchFlyoutStyle = "panel" | "spotlight" | "spotlight_split" | "compact";
export type NavbarQuickSettingsStyle = "classic" | "bento" | "compact" | "deck";
export type NavbarClockStyle =
  | "stacked"
  | "inline"
  | "clock_only"
  | "pill"
  | "analog_digital"
  | "with_seconds"
  | "split_badge"
  | "analog_only"
  | "flip_tiles"
  | "day_pill"
  | "editorial"
  | "mono_code";
export type NavbarAppIndicatorStyle = "pill" | "dot" | "glow_bar" | "frame";
export type NavbarGroupSeparatorStyle = "none" | "hairline" | "dot" | "accent_pill";
export type NavbarModuleView = "compact" | "full";
export type NavbarPowerState = "ACTIVE" | "IDLE" | "SUSPENDED";

export interface NavbarModuleConfig {
  id: string;
  group: 1 | 2 | 3;
  enabled: boolean;
  view: NavbarModuleView;
  fwZone?: NavbarFullWidthAlign;
}

export function resolveModuleFullWidthZone(
  mod: Pick<NavbarModuleConfig, "group" | "fwZone">,
  align: NavbarFullWidthAlign
): NavbarFullWidthAlign {
  if (mod.fwZone === "left" || mod.fwZone === "center" || mod.fwZone === "right") {
    return mod.fwZone;
  }
  return (mod.group || 2) === 3 ? "right" : align;
}

export interface NavbarConfig {
  enabled: boolean;
  shape: NavbarShape;
  fullWidthAlign?: NavbarFullWidthAlign;
  position: NavbarPosition;
  monitorId: string;
  cornerRadius: number;
  distanceFromEdge: number;
  taskbarHeight: number;
  iconSize: number;
  iconSpacing: NavbarIconSpacing;
  moduleGap: number;
  moduleAppsGap: number;
  iconTheme: NavbarIconTheme;
  style: NavbarStyle;
  moduleStyle: NavbarModuleStyle;
  moduleCustomColor?: string | null;
  background: NavbarBackground;
  customColor: string | null;
  accent: string;
  opacity: number;
  blur: number;
  autoHide: boolean;
  autoHideMode: NavbarAutoHideMode;
  windowAnimation: NavbarWindowAnimation;
  windowPreviews: boolean;
  magnify: boolean;
  appLabels: boolean;
  clock24h: boolean;
  clockStyle?: NavbarClockStyle;
  appIndicatorStyle?: NavbarAppIndicatorStyle;
  groupSeparatorStyle?: NavbarGroupSeparatorStyle;
  hideWindowsTaskbar: boolean;
  useGiliStart?: boolean;
  startMenuStyle?: NavbarStartMenuStyle;
  startIconStyle?: NavbarStartIconStyle;
  searchButtonStyle?: NavbarSearchButtonStyle;
  useGiliSearch?: boolean;
  searchFlyoutStyle?: NavbarSearchFlyoutStyle;
  useGiliQuickSettings?: boolean;
  quickSettingsStyle?: NavbarQuickSettingsStyle;
  useGiliVolumeOutput?: boolean;
  useGiliNotificationsCalendar?: boolean;
  useGiliTray?: boolean;
  modules: NavbarModuleConfig[];
}

export const BUILTIN_MODULE_IDS = [
  "start",
  "search",
  "pinnedApps",
  "runningApps",
  "hiddenTray",
  "systemIcons",
  "notifications",
  "clockDate",
] as const;

export type BuiltinModuleId = (typeof BUILTIN_MODULE_IDS)[number];

export const DEFAULT_NAVBAR_MODULES: NavbarModuleConfig[] = [
  { id: "start", group: 1, enabled: true, view: "compact" },
  { id: "search", group: 1, enabled: true, view: "compact" },
  { id: "pinnedApps", group: 2, enabled: true, view: "compact" },
  { id: "runningApps", group: 2, enabled: true, view: "compact" },
  { id: "hiddenTray", group: 3, enabled: true, view: "compact" },
  { id: "systemIcons", group: 3, enabled: true, view: "compact" },
  { id: "notifications", group: 3, enabled: true, view: "compact" },
  { id: "clockDate", group: 3, enabled: true, view: "compact" },
];

export const DEFAULT_NAVBAR_CONFIG: NavbarConfig = {
  enabled: false,
  shape: "floating",
  fullWidthAlign: "center",
  position: "bottom",
  monitorId: "all",
  cornerRadius: 15,
  distanceFromEdge: 14,
  taskbarHeight: 48,
  iconSize: 40,
  iconSpacing: "tight",
  moduleGap: 4,
  moduleAppsGap: 8,
  iconTheme: "fluent",
  style: "solid",
  moduleStyle: "colorful",
  moduleCustomColor: null,
  background: "black",
  customColor: null,
  accent: "#3882F6",
  opacity: 100,
  blur: 68,
  autoHide: false,
  autoHideMode: "normal",
  windowAnimation: "genie",
  windowPreviews: true,
  magnify: true,
  appLabels: false,
  clock24h: true,
  clockStyle: "stacked",
  appIndicatorStyle: "pill",
  groupSeparatorStyle: "none",
  hideWindowsTaskbar: false,
  useGiliStart: false,
  startMenuStyle: "classic",
  startIconStyle: "windows11",
  searchButtonStyle: "icon",
  useGiliSearch: false,
  searchFlyoutStyle: "panel",
  useGiliQuickSettings: false,
  quickSettingsStyle: "classic",
  useGiliVolumeOutput: false,
  useGiliNotificationsCalendar: false,
  useGiliTray: false,
  modules: DEFAULT_NAVBAR_MODULES,
};

export const NAVBAR_ACCENT_COLORS = [
  "#3882F6", // Blue
  "#14b8a6", // Teal
  "#a855f7", // Purple
  "#f43f5e", // Rose
  "#f59e0b", // Amber
  "#22c55e", // Emerald
] as const;

export const VALID_NAVBAR_ICON_THEMES: ReadonlySet<NavbarIconTheme> = new Set([
  "fluent",
  "windows",
  "ios",
  "glass",
  "monochrome",
  "tinted",
  "circle",
  "retro",
  "neon",
  "clay",
  "outline",
  "pastel",
  "sticker",
  "contrast",
]);


import { load, Store } from "@tauri-apps/plugin-store";
import { emit, listen } from "@tauri-apps/api/event";
import { invoke } from "@tauri-apps/api/core";
import {
  NavbarConfig,
  NavbarIconTheme,
  NavbarModuleConfig,
  NavbarModuleStyle,
  NavbarWindowAnimation,
  DEFAULT_NAVBAR_CONFIG,
  DEFAULT_NAVBAR_MODULES,
  NAVBAR_ACCENT_COLORS,
  VALID_NAVBAR_ICON_THEMES,
} from "../types/navbar";

export function hexToRgba(hex: string, alpha: number): string {
  const clean = hex.replace("#", "").trim();
  const safeAlpha = Math.max(0, Math.min(1, alpha));
  if (clean.length === 3) {
    const r = parseInt(clean[0] + clean[0], 16) || 0;
    const g = parseInt(clean[1] + clean[1], 16) || 0;
    const b = parseInt(clean[2] + clean[2], 16) || 0;
    return `rgba(${r}, ${g}, ${b}, ${safeAlpha})`;
  }
  if (clean.length >= 6) {
    const r = parseInt(clean.substring(0, 2), 16) || 0;
    const g = parseInt(clean.substring(2, 4), 16) || 0;
    const b = parseInt(clean.substring(4, 6), 16) || 0;
    return `rgba(${r}, ${g}, ${b}, ${safeAlpha})`;
  }
  return `rgba(0, 0, 0, ${safeAlpha})`;
}

export function darkenHex(hex: string, keep: number): string {
  const clean = hex.replace("#", "").trim();
  const full = clean.length === 3 ? clean.split("").map((c) => c + c).join("") : clean;
  const channel = (start: number) =>
    Math.round((parseInt(full.substring(start, start + 2), 16) || 0) * keep)
      .toString(16)
      .padStart(2, "0");
  return `#${channel(0)}${channel(2)}${channel(4)}`;
}

const STORE_FILENAME = "settings.json";
const STORE_KEY = "opt_navbar_config";
const STORE_DEFAULT_OFF_MIGRATION_KEY = "opt_navbar_default_off_v5";
const STORE_DUAL_MONITOR_MIGRATION_KEY = "opt_navbar_dual_monitor_all_v1";
const LOCAL_STORAGE_KEY = "island_navbar_config_v1";
const DEFAULT_OFF_MIGRATION_KEY = "island_navbar_default_off_v5";
const DUAL_MONITOR_MIGRATION_KEY = "island_navbar_dual_monitor_all_v1";
const BROADCAST_CHANNEL_NAME = "gili_navbar_sync_channel";

let storeInstance: Store | null = null;
let storeInitPromise: Promise<Store | null> | null = null;
let syncChannel: BroadcastChannel | null = null;
let debouncedSaveTimer: any = null;
let pendingConfigToSave: NavbarConfig | null = null;
let lastSavedSwitchesHash = "";
let lastSyncedWindowAnim: NavbarWindowAnimation | null = null;

function getSyncChannel(): BroadcastChannel | null {
  if (typeof window === "undefined" || typeof BroadcastChannel === "undefined") return null;
  if (!syncChannel) {
    try {
      syncChannel = new BroadcastChannel(BROADCAST_CHANNEL_NAME);
    } catch {}
  }
  return syncChannel;
}

async function flushConfigToStore(normalized: NavbarConfig): Promise<void> {
  try {
    const store = await getSettingsStore();
    if (store) {
      await store.set(STORE_KEY, normalized);
      await store.set(STORE_DEFAULT_OFF_MIGRATION_KEY, true);
      await store.set(STORE_DUAL_MONITOR_MIGRATION_KEY, true);
      await store.save();
    }
  } catch (err) {
    console.error("Failed to save navbar config to store:", err);
  }
}

export function subscribeToNavbarConfig(
  onUpdate: (config: NavbarConfig) => void
): () => void {
  const unlistenFns: (() => void)[] = [];

  // 1. BroadcastChannel (zero-IPC, instant cross-window sync across WebViews)
  const channel = getSyncChannel();
  if (channel) {
    const handler = (e: MessageEvent) => {
      if (e.data && typeof e.data === "object") {
        onUpdate(normalizeNavbarConfig(e.data));
      }
    };
    channel.addEventListener("message", handler);
    unlistenFns.push(() => channel.removeEventListener("message", handler));
  }

  // 2. Storage event (cross-webview fallback)
  if (typeof window !== "undefined") {
    const storageHandler = (e: StorageEvent) => {
      if (e.key === LOCAL_STORAGE_KEY && e.newValue) {
        try {
          onUpdate(normalizeNavbarConfig(JSON.parse(e.newValue)));
        } catch {}
      }
    };
    window.addEventListener("storage", storageHandler);
    unlistenFns.push(() => window.removeEventListener("storage", storageHandler));

    // 3. Custom DOM event (same window)
    const domHandler = (e: Event) => {
      const custom = e as CustomEvent<NavbarConfig>;
      if (custom.detail) {
        onUpdate(normalizeNavbarConfig(custom.detail));
      }
    };
    window.addEventListener("gili-navbar-config-sync", domHandler);
    unlistenFns.push(() => window.removeEventListener("gili-navbar-config-sync", domHandler));

    // 4. Tauri backend events (when native C++ sidecar reorders modules or toggles module views)
    let disposed = false;
    const handleBackendPayload = (payload: unknown) => {
      if (disposed || !payload || typeof payload !== "object") return;
      const normalized = normalizeNavbarConfig(payload as Partial<NavbarConfig>);
      const isSelfEcho =
        pendingConfigToSave !== null &&
        JSON.stringify(normalized) === JSON.stringify(pendingConfigToSave);
      if (!isSelfEcho) {
        if (debouncedSaveTimer) {
          clearTimeout(debouncedSaveTimer);
          debouncedSaveTimer = null;
        }
        pendingConfigToSave = null;
      }
      try {
        localStorage.setItem(LOCAL_STORAGE_KEY, JSON.stringify(normalized));
      } catch {}
      onUpdate(normalized);
    };
    const p1 = listen<NavbarConfig>("navbar_config_updated", (ev) => handleBackendPayload(ev.payload));
    const p2 = listen<NavbarConfig>("gili-navbar-config-sync", (ev) => handleBackendPayload(ev.payload));
    unlistenFns.push(() => {
      disposed = true;
      p1.then((fn) => fn()).catch(() => {});
      p2.then((fn) => fn()).catch(() => {});
    });
  }

  return () => {
    unlistenFns.forEach((fn) => fn());
  };
}

async function getSettingsStore(): Promise<Store | null> {
  if (typeof window === "undefined") return null;
  if (!storeInstance && !storeInitPromise) {
    storeInitPromise = load(STORE_FILENAME, { autoSave: true })
      .then((s) => {
        storeInstance = s;
        return s;
      })
      .catch((err) => {
        console.error("Failed to load settings store for navbar:", err);
        return null;
      })
      .finally(() => {
        storeInitPromise = null;
      });
  }
  if (storeInstance) return storeInstance;
  return storeInitPromise;
}

function clamp(value: unknown, min: number, max: number, fallback: number): number {
  if (typeof value !== "number" || isNaN(value)) return fallback;
  return Math.min(Math.max(value, min), max);
}

export function normalizeModules(rawModules: unknown): NavbarModuleConfig[] {
  if (!Array.isArray(rawModules)) {
    return DEFAULT_NAVBAR_MODULES.map((m) => ({ ...m }));
  }

  const seenIds = new Set<string>();
  const validModules: NavbarModuleConfig[] = [];

  for (const item of rawModules) {
    if (!item || typeof item !== "object" || typeof item.id !== "string") continue;
    const cleanId = item.id.trim();
    if (!cleanId) continue;

    const group = item.group === 1 || item.group === 2 || item.group === 3 ? item.group : 2;
    const enabled = typeof item.enabled === "boolean" ? item.enabled : true;
    const view = item.view === "full" ? "full" : "compact";
    const fwZone =
      item.fwZone === "left" || item.fwZone === "center" || item.fwZone === "right"
        ? item.fwZone
        : undefined;

    // Migrate legacy combined "startSearch" module into independent "start" and "search" entries
    if (cleanId === "startSearch") {
      for (const splitId of ["start", "search"] as const) {
        if (seenIds.has(splitId)) continue;
        seenIds.add(splitId);
        validModules.push({
          id: splitId,
          group,
          enabled,
          view,
          ...(fwZone ? { fwZone } : {}),
        });
      }
      continue;
    }

    if (seenIds.has(cleanId)) continue;
    seenIds.add(cleanId);

    validModules.push({
      id: cleanId,
      group,
      enabled,
      view,
      ...(fwZone ? { fwZone } : {}),
    });
  }

  // Ensure all built-in modules are present in the list
  for (const defaultMod of DEFAULT_NAVBAR_MODULES) {
    if (!seenIds.has(defaultMod.id)) {
      if (defaultMod.id === "start") {
        validModules.unshift({ ...defaultMod });
      } else if (defaultMod.id === "search") {
        const startIdx = validModules.findIndex((m) => m.id === "start");
        if (startIdx !== -1) {
          validModules.splice(startIdx + 1, 0, { ...defaultMod });
        } else {
          validModules.unshift({ ...defaultMod });
        }
      } else if (defaultMod.id === "hiddenTray") {
        // Place upgraded Hidden Tray before the right-side system group items
        const group3Idx = validModules.findIndex((m) => m.group === 3);
        if (group3Idx !== -1) {
          validModules.splice(group3Idx, 0, { ...defaultMod });
        } else {
          validModules.push({ ...defaultMod });
        }
      } else {
        validModules.push({ ...defaultMod });
      }
      seenIds.add(defaultMod.id);
    }
  }

  // Keep pinnedApps & runningApps in the same Full-Width zone when a partial config omits one
  const pinnedMod = validModules.find((m) => m.id === "pinnedApps");
  const runningMod = validModules.find((m) => m.id === "runningApps");
  if (pinnedMod && runningMod && pinnedMod.fwZone !== runningMod.fwZone) {
    const sharedZone = pinnedMod.fwZone ?? runningMod.fwZone;
    if (sharedZone) {
      pinnedMod.fwZone = sharedZone;
      runningMod.fwZone = sharedZone;
    }
  }

  return validModules;
}

export function normalizeNavbarConfig(raw: unknown): NavbarConfig {
  if (!raw || typeof raw !== "object") {
    return {
      ...DEFAULT_NAVBAR_CONFIG,
      modules: DEFAULT_NAVBAR_MODULES.map((m) => ({ ...m })),
    };
  }

  const r = raw as Record<string, any>;

  const shape =
    r.shape === "anchored" || r.shape === "fullWidth" ? r.shape : "floating";
  const fullWidthAlign =
    r.fullWidthAlign === "left" || r.fullWidthAlign === "right"
      ? r.fullWidthAlign
      : "center";
  const position =
    r.position === "top" || r.position === "left" || r.position === "right"
      ? r.position
      : "bottom";
  const style =
    r.style === "liquid" || r.style === "followNotch" ? r.style : "solid";
  const background =
    r.background === "followNotch" || r.background === "custom"
      ? r.background
      : "black";
  const iconSpacing =
    r.iconSpacing === "normal" || r.iconSpacing === "roomy"
      ? r.iconSpacing
      : "tight";

  const iconTheme: NavbarIconTheme =
    typeof r.iconTheme === "string" && VALID_NAVBAR_ICON_THEMES.has(r.iconTheme as NavbarIconTheme)
      ? (r.iconTheme as NavbarIconTheme)
      : "fluent";

  const moduleStyle: NavbarModuleStyle =
    r.moduleStyle === "followTaskbar" ||
    r.moduleStyle === "colorful" ||
    r.moduleStyle === "custom"
      ? r.moduleStyle
      : DEFAULT_NAVBAR_CONFIG.moduleStyle;

  const moduleCustomColor =
    typeof r.moduleCustomColor === "string" &&
    /^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6})$/.test(r.moduleCustomColor.trim())
      ? r.moduleCustomColor.trim()
      : null;

  const accent =
    typeof r.accent === "string" && /^#[0-9a-fA-F]{6}$/.test(r.accent)
      ? r.accent
      : NAVBAR_ACCENT_COLORS[0];

  const legacyDockHeight = clamp(
    (typeof r.iconSize === "number" && Number.isFinite(r.iconSize)
      ? r.iconSize
      : DEFAULT_NAVBAR_CONFIG.iconSize) + 8,
    36,
    64,
    DEFAULT_NAVBAR_CONFIG.taskbarHeight
  );
  const taskbarHeight =
    typeof r.taskbarHeight === "number" && Number.isFinite(r.taskbarHeight)
      ? clamp(r.taskbarHeight, 36, 64, DEFAULT_NAVBAR_CONFIG.taskbarHeight)
      : legacyDockHeight;
  const maxIconPx = Math.max(28, taskbarHeight - 6);
  const iconSize = clamp(
    r.iconSize,
    24,
    maxIconPx,
    Math.min(maxIconPx, DEFAULT_NAVBAR_CONFIG.iconSize)
  );

  return {
    enabled: typeof r.enabled === "boolean" ? r.enabled : DEFAULT_NAVBAR_CONFIG.enabled,
    shape,
    fullWidthAlign,
    position,
    monitorId:
      typeof r.monitorId === "string" && r.monitorId.trim()
        ? r.monitorId.trim()
        : DEFAULT_NAVBAR_CONFIG.monitorId,
    cornerRadius: clamp(r.cornerRadius, 0, 30, DEFAULT_NAVBAR_CONFIG.cornerRadius),
    distanceFromEdge: clamp(r.distanceFromEdge, 0, 40, DEFAULT_NAVBAR_CONFIG.distanceFromEdge),
    taskbarHeight,
    iconSize,
    iconSpacing,
    moduleGap: clamp(r.moduleGap, 0, 24, DEFAULT_NAVBAR_CONFIG.moduleGap),
    moduleAppsGap: clamp(r.moduleAppsGap, 0, 32, DEFAULT_NAVBAR_CONFIG.moduleAppsGap),
    iconTheme,
    style,
    moduleStyle,
    moduleCustomColor,
    background,
    customColor: typeof r.customColor === "string" ? r.customColor : null,
    accent,
    opacity: clamp(r.opacity, 20, 100, DEFAULT_NAVBAR_CONFIG.opacity),
    blur: clamp(r.blur, 0, 100, DEFAULT_NAVBAR_CONFIG.blur),
    autoHide: typeof r.autoHide === "boolean" ? r.autoHide : DEFAULT_NAVBAR_CONFIG.autoHide,
    autoHideMode: r.autoHideMode === "maxsize" ? "maxsize" : "normal",
    windowAnimation:
      r.windowAnimation === "normal"
        ? "normal"
        : DEFAULT_NAVBAR_CONFIG.windowAnimation,
    windowPreviews:
      typeof r.windowPreviews === "boolean" ? r.windowPreviews : DEFAULT_NAVBAR_CONFIG.windowPreviews,
    magnify: typeof r.magnify === "boolean" ? r.magnify : DEFAULT_NAVBAR_CONFIG.magnify,
    appLabels: typeof r.appLabels === "boolean" ? r.appLabels : DEFAULT_NAVBAR_CONFIG.appLabels,
    clock24h: typeof r.clock24h === "boolean" ? r.clock24h : DEFAULT_NAVBAR_CONFIG.clock24h,
    clockStyle:
      r.clockStyle === "inline" ||
      r.clockStyle === "clock_only" ||
      r.clockStyle === "pill" ||
      r.clockStyle === "analog_digital" ||
      r.clockStyle === "with_seconds" ||
      r.clockStyle === "split_badge" ||
      r.clockStyle === "analog_only" ||
      r.clockStyle === "flip_tiles" ||
      r.clockStyle === "day_pill" ||
      r.clockStyle === "editorial" ||
      r.clockStyle === "mono_code"
        ? r.clockStyle
        : "stacked",
    appIndicatorStyle:
      r.appIndicatorStyle === "dot" ||
      r.appIndicatorStyle === "glow_bar" ||
      r.appIndicatorStyle === "frame"
        ? r.appIndicatorStyle
        : "pill",
    groupSeparatorStyle:
      r.groupSeparatorStyle === "hairline" ||
      r.groupSeparatorStyle === "dot" ||
      r.groupSeparatorStyle === "accent_pill"
        ? r.groupSeparatorStyle
        : "none",
    hideWindowsTaskbar:
      typeof r.hideWindowsTaskbar === "boolean"
        ? r.hideWindowsTaskbar
        : DEFAULT_NAVBAR_CONFIG.hideWindowsTaskbar,
    useGiliStart: typeof r.useGiliStart === "boolean" ? r.useGiliStart : false,
    startMenuStyle:
      r.startMenuStyle === "launchpad" ||
      r.startMenuStyle === "dual_pane" ||
      r.startMenuStyle === "compact"
        ? r.startMenuStyle
        : "classic",
    startIconStyle:
      r.startIconStyle === "monochrome" ||
      r.startIconStyle === "classic" ||
      r.startIconStyle === "win7_orb" ||
      r.startIconStyle === "win_retro" ||
      r.startIconStyle === "win_accent" ||
      r.startIconStyle === "win_outline" ||
      r.startIconStyle === "aurora_tile" ||
      r.startIconStyle === "win_bloom" ||
      r.startIconStyle === "win_pearl" ||
      r.startIconStyle === "win_metro" ||
      r.startIconStyle === "grid"
        ? r.startIconStyle
        : r.startIconStyle === "orb"
          ? "win7_orb"
          : r.startIconStyle === "gili"
            ? "win_retro"
            : r.startIconStyle === "compass"
              ? "win_outline"
              : r.startIconStyle === "ribbon"
                ? "win_accent"
                : r.startIconStyle === "prism"
                  ? "win_bloom"
                  : r.startIconStyle === "rings"
                    ? "win_pearl"
                    : r.startIconStyle === "hex_core"
                      ? "win_metro"
                      : "windows11",
    searchButtonStyle:
      r.searchButtonStyle === "pill" ||
      r.searchButtonStyle === "spotlight" ||
      r.searchButtonStyle === "circle"
        ? r.searchButtonStyle
        : "icon",
    useGiliSearch: typeof r.useGiliSearch === "boolean" ? r.useGiliSearch : false,
    searchFlyoutStyle:
      r.searchFlyoutStyle === "spotlight" ||
      r.searchFlyoutStyle === "spotlight_split" ||
      r.searchFlyoutStyle === "compact"
        ? r.searchFlyoutStyle
        : "panel",
    useGiliQuickSettings: typeof r.useGiliQuickSettings === "boolean" ? r.useGiliQuickSettings : false,
    quickSettingsStyle:
      r.quickSettingsStyle === "bento" ||
      r.quickSettingsStyle === "compact" ||
      r.quickSettingsStyle === "deck"
        ? r.quickSettingsStyle
        : "classic",
    useGiliVolumeOutput: typeof r.useGiliVolumeOutput === "boolean" ? r.useGiliVolumeOutput : false,
    useGiliNotificationsCalendar:
      typeof r.useGiliNotificationsCalendar === "boolean"
        ? r.useGiliNotificationsCalendar
        : false,
    useGiliTray: typeof r.useGiliTray === "boolean" ? r.useGiliTray : false,
    modules: normalizeModules(r.modules),
  };
}

function syncTaskbarWindowSwitches(normalized: NavbarConfig): void {
  const isEnabled = !!normalized.enabled;
  const switchesHash = `${isEnabled}:${!!normalized.useGiliStart}:${!!normalized.useGiliSearch}:${!!normalized.useGiliQuickSettings}:${!!normalized.useGiliVolumeOutput}:${!!normalized.useGiliNotificationsCalendar}:${!!normalized.useGiliTray}`;
  if (switchesHash !== lastSavedSwitchesHash) {
    lastSavedSwitchesHash = switchesHash;
    try {
      invoke("set_taskbar_window_switches", {
        switches: {
          use_gili_start: isEnabled && !!normalized.useGiliStart,
          use_gili_search: isEnabled && !!normalized.useGiliSearch,
          use_gili_quick_settings: isEnabled && !!normalized.useGiliQuickSettings,
          use_gili_volume_output: isEnabled && !!normalized.useGiliVolumeOutput,
          use_gili_notif_cal: isEnabled && !!normalized.useGiliNotificationsCalendar,
          use_gili_tray: isEnabled && !!normalized.useGiliTray,
        },
      }).catch(() => {});
    } catch {}
  }

  const nextAnim: NavbarWindowAnimation =
    normalized.windowAnimation === "normal" ? "normal" : "genie";
  if (nextAnim !== lastSyncedWindowAnim) {
    lastSyncedWindowAnim = nextAnim;
    try {
      invoke("set_window_dock_animation", {
        enabled: nextAnim !== "normal",
      }).catch(() => {});
    } catch {}
  }
}

export function getCachedNavbarConfigSync(): NavbarConfig {
  if (typeof window !== "undefined") {
    try {
      const migratedLocal = localStorage.getItem(DEFAULT_OFF_MIGRATION_KEY) === "true";
      const migratedDualLocal = localStorage.getItem(DUAL_MONITOR_MIGRATION_KEY) === "true";
      const rawLocal = localStorage.getItem(LOCAL_STORAGE_KEY);
      if (rawLocal) {
        let normalized = normalizeNavbarConfig(JSON.parse(rawLocal));
        let dirty = false;
        if (!migratedLocal) {
          normalized = {
            ...normalized,
            enabled: false,
            hideWindowsTaskbar: false,
          };
          dirty = true;
        }
        if (!migratedDualLocal && normalized.monitorId === "primary") {
          normalized = {
            ...normalized,
            monitorId: "all",
          };
          dirty = true;
        }
        if (dirty || !migratedLocal || !migratedDualLocal) {
          try {
            localStorage.setItem(LOCAL_STORAGE_KEY, JSON.stringify(normalized));
            localStorage.setItem(DEFAULT_OFF_MIGRATION_KEY, "true");
            localStorage.setItem(DUAL_MONITOR_MIGRATION_KEY, "true");
          } catch {}
        }
        syncTaskbarWindowSwitches(normalized);
        return normalized;
      }
      if (!migratedLocal || !migratedDualLocal) {
        try {
          localStorage.setItem(DEFAULT_OFF_MIGRATION_KEY, "true");
          localStorage.setItem(DUAL_MONITOR_MIGRATION_KEY, "true");
        } catch {}
      }
    } catch { }
  }
  return {
    ...DEFAULT_NAVBAR_CONFIG,
    modules: DEFAULT_NAVBAR_MODULES.map((m) => ({ ...m })),
  };
}

export async function loadNavbarConfig(): Promise<NavbarConfig> {
  let loadedData: unknown = null;
  let store: Store | null = null;
  let migratedInStore = false;
  let migratedDualInStore = false;

  try {
    store = await getSettingsStore();
    if (store) {
      loadedData = await store.get<unknown>(STORE_KEY);
      migratedInStore = (await store.get<boolean>(STORE_DEFAULT_OFF_MIGRATION_KEY)) === true;
      migratedDualInStore = (await store.get<boolean>(STORE_DUAL_MONITOR_MIGRATION_KEY)) === true;
    }
  } catch (err) {
    console.error("Error loading navbar config from store:", err);
  }

  const migratedLocal =
    typeof window !== "undefined" &&
    localStorage.getItem(DEFAULT_OFF_MIGRATION_KEY) === "true";
  const migratedDualLocal =
    typeof window !== "undefined" &&
    localStorage.getItem(DUAL_MONITOR_MIGRATION_KEY) === "true";

  if (!loadedData && typeof window !== "undefined") {
    try {
      const rawLocal = localStorage.getItem(LOCAL_STORAGE_KEY);
      if (rawLocal) {
        loadedData = JSON.parse(rawLocal);
      }
    } catch { }
  }

  let normalized = normalizeNavbarConfig(loadedData);
  const needsDefaultOffMigration = store ? !migratedInStore : !migratedLocal;
  const needsDualMonitorMigration = store ? !migratedDualInStore : !migratedDualLocal;

  if (needsDefaultOffMigration) {
    normalized = {
      ...normalized,
      enabled: false,
      hideWindowsTaskbar: false,
    };
  }
  if (needsDualMonitorMigration && normalized.monitorId === "primary") {
    normalized = {
      ...normalized,
      monitorId: "all",
    };
  }
  if (store && (needsDefaultOffMigration || needsDualMonitorMigration)) {
    try {
      await store.set(STORE_KEY, normalized);
      await store.set(STORE_DEFAULT_OFF_MIGRATION_KEY, true);
      await store.set(STORE_DUAL_MONITOR_MIGRATION_KEY, true);
      await store.save();
    } catch (err) {
      console.error("Error saving navbar migration:", err);
    }
  }

  // Write through to localStorage for synchronous instant access on load
  if (typeof window !== "undefined") {
    try {
      localStorage.setItem(LOCAL_STORAGE_KEY, JSON.stringify(normalized));
      localStorage.setItem(DEFAULT_OFF_MIGRATION_KEY, "true");
      localStorage.setItem(DUAL_MONITOR_MIGRATION_KEY, "true");
    } catch { }
  }

  syncTaskbarWindowSwitches(normalized);

  return normalized;
}

export async function fetchLatestNavbarConfig(fallback: NavbarConfig): Promise<NavbarConfig> {
  try {
    const raw = await invoke<unknown>("get_navbar_config_snapshot");
    if (raw && typeof raw === "object") {
      return normalizeNavbarConfig(raw);
    }
  } catch {}
  return fallback;
}

export async function saveNavbarConfig(config: NavbarConfig): Promise<NavbarConfig> {
  const normalized = normalizeNavbarConfig(config);

  // 1. Instant synchronous write to localStorage
  if (typeof window !== "undefined") {
    try {
      localStorage.setItem(LOCAL_STORAGE_KEY, JSON.stringify(normalized));
      localStorage.setItem(DEFAULT_OFF_MIGRATION_KEY, "true");
      localStorage.setItem(DUAL_MONITOR_MIGRATION_KEY, "true");
    } catch { }
  }

  // 2. Instant cross-window broadcast via BroadcastChannel (zero latency)
  try {
    const ch = getSyncChannel();
    if (ch) ch.postMessage(normalized);
  } catch {}

  // 3. Same-window custom event dispatch
  if (typeof window !== "undefined") {
    try {
      window.dispatchEvent(
        new CustomEvent("gili-navbar-config-sync", { detail: normalized })
      );
    } catch {}
  }

  // 4. Tauri event broadcast (Rust + cross-window emit) - runs immediately without waiting for disk I/O
  try {
    invoke("broadcast_navbar_config_update", { config: normalized }).catch(() => {});
  } catch { }
  try {
    emit("navbar_config_updated", normalized).catch(() => {});
    emit("gili-navbar-config-sync", normalized).catch(() => {});
  } catch { }

  // 5. Only notify flyout switches if actual switch values changed (avoids spamming log during slider drag)
  syncTaskbarWindowSwitches(normalized);

  // 6. Debounced disk persistence to store (never blocks UI or IPC thread)
  pendingConfigToSave = normalized;
  if (debouncedSaveTimer) clearTimeout(debouncedSaveTimer);
  debouncedSaveTimer = setTimeout(() => {
    debouncedSaveTimer = null;
    if (pendingConfigToSave) {
      const toFlush = pendingConfigToSave;
      pendingConfigToSave = null;
      flushConfigToStore(toFlush);
    }
  }, 250);

  return normalized;
}

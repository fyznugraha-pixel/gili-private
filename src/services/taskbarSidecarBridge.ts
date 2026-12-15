import { invoke } from "@tauri-apps/api/core";
import { emit, listen } from "@tauri-apps/api/event";
import {
  getCachedNavbarConfigSync,
  loadNavbarConfig,
  saveNavbarConfig,
  subscribeToNavbarConfig,
} from "./navbarConfigService";
import { resolveCanonicalModuleId } from "../modules/moduleAliases";
import {
  collectAsyncOsModuleSnapshots,
  collectLocalStatefulSnapshots,
} from "./taskbarSidecarModuleSnapshots";
import {
  handleSidecarModuleNotchAction,
  type SidecarModuleActionPayload,
} from "./taskbarSidecarNotchSync";
import { listenCrossWindowEvent } from "../utils/crossWindowSync";
import { resolveThemedSidecarIcon } from "./taskbarSidecarIconResolver";
import { getLanguage } from "./languageStore";
import type { NavbarConfig } from "../types/navbar";

const APP_ORDER_STORAGE_KEY = "gili_sidecar_app_order_v1";

function loadPersistedAppOrder(): string[] {
  try {
    const raw = localStorage.getItem(APP_ORDER_STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    return Array.isArray(parsed)
      ? parsed.filter((id): id is string => typeof id === "string" && id.length > 0)
      : [];
  } catch {
    return [];
  }
}

function savePersistedAppOrder(order: string[]): void {
  try {
    localStorage.setItem(APP_ORDER_STORAGE_KEY, JSON.stringify(order));
  } catch {}
}

const GENERIC_HOST_EXES = new Set([
  "applicationframehost.exe",
  "cmd.exe",
  "powershell.exe",
  "pwsh.exe",
  "rundll32.exe",
  "svchost.exe",
  "wwahost.exe",
]);

function extractExeKey(raw?: string): string {
  if (!raw) return "";
  const cleaned = String(raw).trim().replace(/^"+|"+$/g, "");
  if (!cleaned || cleaned.startsWith("shell:") || cleaned.startsWith("uwp:")) return "";
  const base = cleaned.split(/[\\/]/).pop()?.toLowerCase() ?? "";
  return base.endsWith(".exe") ? base : "";
}

function stripExeSuffix(name: string): string {
  return name.replace(/\.exe$/i, "").trim();
}

let bridgeStarted = false;

export function startTaskbarSidecarBridge(): () => void {
  if (bridgeStarted || typeof window === "undefined") {
    return () => {};
  }
  bridgeStarted = true;

  let disposed = false;
  let active = false;
  let currentCfg: NavbarConfig = getCachedNavbarConfigSync();
  let customAppOrder: string[] = loadPersistedAppOrder();
  const windowIconCache = new Map<number, string>();
  const runningAppFirstSeen = new Map<string, number>();
  const windowFirstSeen = new Map<number, number>();
  let nextRunningSeq = 1;
  let nextWindowSeq = 1;
  let appsPushSeq = 0;
  let syncTick = 0;

  const pushConfig = async (cfg: NavbarConfig) => {
    if (!active || disposed) return;
    try {
      await invoke("push_taskbar_sidecar_config", {
        config: {
          ...cfg,
          language: getLanguage(),
        },
      });
    } catch {}
  };

  const pushModules = async (includeAsyncOs: boolean) => {
    if (!active || disposed) return;
    const { snapshots } = collectLocalStatefulSnapshots();
    const enabledIds = new Set(
      currentCfg.modules
        .filter((m) => m.enabled)
        .map((m) => resolveCanonicalModuleId(m.id))
    );
    const asyncSnaps = includeAsyncOs
      ? await collectAsyncOsModuleSnapshots(enabledIds)
      : [];
    const merged = [...snapshots, ...asyncSnaps];
    if (merged.length === 0) return;
    try {
      await invoke("push_taskbar_sidecar_modules", { modules: merged });
    } catch {}
  };

  const pushAppsAndTelemetry = async () => {
    if (!active || disposed) return;
    const mySeq = ++appsPushSeq;
    try {
      const [pinned, running] = await Promise.all([
        invoke<any[]>("get_windows_pinned_apps").catch(() => []),
        invoke<any[]>("get_running_windows", {
          knownHwnds: Array.from(windowIconCache.keys()),
        }).catch(() => []),
      ]);

      const activeHwnds = new Set<number>();
      for (const w of running) {
        if (typeof w.hwnd === "number") {
          activeHwnds.add(w.hwnd);
          if (!windowFirstSeen.has(w.hwnd)) {
            windowFirstSeen.set(w.hwnd, nextWindowSeq++);
          }
          const rawIc = w.icon_base64 || w.icon || "";
          if (rawIc) windowIconCache.set(w.hwnd, rawIc);
        }
      }
      for (const h of windowIconCache.keys()) {
        if (!activeHwnds.has(h)) windowIconCache.delete(h);
      }
      for (const h of windowFirstSeen.keys()) {
        if (!activeHwnds.has(h)) windowFirstSeen.delete(h);
      }

      const byKey = new Map<string, any>();
      const items: any[] = [];
      const pinnedRank = new Map<string, number>();

      const extractPwaKey = (exe: string, aumidRaw?: string, argsRaw?: string): string | null => {
        const aumid = String(aumidRaw || "").trim().toLowerCase();
        const crxFromAumid = aumid.match(/_crx_([a-z0-9]+)/i)?.[1];
        if (crxFromAumid) return `crx:${crxFromAumid.toLowerCase()}`;
        const args = String(argsRaw || "");
        const appIdMatch = args.match(/--app-id=["']?([^\s"']+)/i)?.[1];
        if (appIdMatch) return `crx:${appIdMatch.toLowerCase()}`;
        const appUrlMatch = args.match(/--app=["']?([^\s"']+)/i)?.[1];
        if (appUrlMatch) return `webapp:${appUrlMatch.toLowerCase()}`;
        const isBrowser = ["msedge.exe", "msedge_proxy.exe", "chrome.exe", "chrome_proxy.exe", "brave.exe", "vivaldi.exe", "opera.exe"].includes(exe);
        if (isBrowser && aumid && !/^(msedge|chrome|brave|vivaldi|opera)(beta|dev|canary)?(\.userdata\..*)?$/i.test(aumid)) {
          return `aumid:${aumid}`;
        }
        return null;
      };

      for (const p of pinned) {
        const targetPath = String(p.target_path || p.targetPath || "");
        const args = String(p.arguments || "");
        const exe = extractExeKey(p.exe_name || p.exeName || targetPath);
        const exeStem = stripExeSuffix(exe);
        const pwaKey = extractPwaKey(exe, p.aumid, args);
        const isWebAppShortcut = Boolean(pwaKey) || exe === "msedge_proxy.exe" || exe === "chrome_proxy.exe" || /--app(-id)?=/i.test(args);
        const nameKey = String(p.name || "").trim().toLowerCase();
        const iconData = p.icon_base64 || p.icon || p.iconPng || "";
        const item = {
          id: p.id || `pinned_${exe || nameKey}`,
          name: p.name || "App",
          exe: p.exe_name || p.exeName || exe,
          exeName: p.exe_name || p.exeName || exe,
          lnkPath: p.lnk_path || p.lnkPath || "",
          targetPath,
          arguments: args,
          iconDataUrl: iconData,
          isPinned: true,
          isRunning: false,
          isActive: false,
          windows: [] as any[],
        };
        pinnedRank.set(item.id, items.length);
        items.push(item);
        if (pwaKey && !byKey.has(pwaKey)) byKey.set(pwaKey, item);
        if (!isWebAppShortcut && exe && !GENERIC_HOST_EXES.has(exe) && !byKey.has(exe)) {
          byKey.set(exe, item);
        }
        if (!isWebAppShortcut && exeStem && !GENERIC_HOST_EXES.has(exe) && !byKey.has(exeStem)) {
          byKey.set(exeStem, item);
        }
        if (nameKey) {
          if (isWebAppShortcut && !byKey.has(`pwa_name:${nameKey}`)) byKey.set(`pwa_name:${nameKey}`, item);
          if (!byKey.has(nameKey)) byKey.set(nameKey, item);
        }
      }

      // Stabilize raw EnumWindows Z-order by first-seen hwnd before grouping
      const stableRunning = [...running].sort((a, b) => {
        const sa = typeof a.hwnd === "number" ? (windowFirstSeen.get(a.hwnd) ?? Number.MAX_SAFE_INTEGER) : Number.MAX_SAFE_INTEGER;
        const sb = typeof b.hwnd === "number" ? (windowFirstSeen.get(b.hwnd) ?? Number.MAX_SAFE_INTEGER) : Number.MAX_SAFE_INTEGER;
        return sa - sb;
      });

      const activeUnpinnedIds = new Set<string>();
      for (const w of stableRunning) {
        const procRaw = String(w.exe_name || w.exeName || w.process_name || w.processName || "");
        const exePath = String(w.exe_path || w.exePath || "");
        const exe = extractExeKey(procRaw) || extractExeKey(exePath);
        const procStem = stripExeSuffix(exe || procRaw).toLowerCase();
        const pwaKey = extractPwaKey(exe, w.app_user_model_id || w.aumid, "");
        const pwaNameKey = String(w.app_display_name || "").trim().toLowerCase();
        const appNameKey = String(w.app_display_name || w.app_name || w.appName || w.name || procStem || "").trim().toLowerCase();
        const cachedIc = typeof w.hwnd === "number" ? (windowIconCache.get(w.hwnd) || "") : "";
        const iconData = w.icon_base64 || w.icon || cachedIc;
        const winEntry = {
          hwnd: w.hwnd,
          title: w.title || w.app_display_name || w.app_name || w.name || stripExeSuffix(procRaw) || "",
          isActive: Boolean(w.is_active ?? w.isActive),
          isMinimized: Boolean(w.is_minimized ?? w.isMinimized),
        };
        const existing = pwaKey
          ? byKey.get(pwaKey) || (pwaNameKey ? byKey.get(`pwa_name:${pwaNameKey}`) : undefined)
          : (exe && !GENERIC_HOST_EXES.has(exe) && byKey.get(exe)) ||
            (procStem && !GENERIC_HOST_EXES.has(exe) && byKey.get(procStem)) ||
            (appNameKey && byKey.get(appNameKey)) ||
            undefined;
        if (existing) {
          existing.isRunning = true;
          if (winEntry.isActive) existing.isActive = true;
          if (!existing.iconDataUrl && iconData) existing.iconDataUrl = iconData;
          if (!existing.targetPath && exePath) existing.targetPath = exePath;
          existing.windows.push(winEntry);
          if (!existing.isPinned) {
            activeUnpinnedIds.add(existing.id);
          }
        } else {
          const itemId = pwaKey
            ? `run_pwa_${pwaKey.replace(/^crx:/, "").replace(/[^a-z0-9]/gi, "_").slice(0, 48)}`
            : `run_${exe || procStem || appNameKey || w.hwnd}`;
          if (!runningAppFirstSeen.has(itemId)) {
            runningAppFirstSeen.set(itemId, nextRunningSeq++);
          }
          activeUnpinnedIds.add(itemId);
          const displayName = pwaKey
            ? w.app_display_name || w.title || w.app_name || stripExeSuffix(procRaw) || "Web App"
            : w.app_name ||
              w.appName ||
              w.name ||
              stripExeSuffix(procRaw) ||
              w.title ||
              "Window";
          const item = {
            id: itemId,
            name: displayName,
            exe: exe || procRaw,
            exeName: exe || procRaw,
            targetPath: exePath,
            iconDataUrl: iconData,
            isPinned: false,
            isRunning: true,
            isActive: winEntry.isActive,
            windows: [winEntry],
          };
          items.push(item);
          if (pwaKey) {
            byKey.set(pwaKey, item);
          } else {
            if (exe && !GENERIC_HOST_EXES.has(exe)) byKey.set(exe, item);
            if (procStem && !GENERIC_HOST_EXES.has(exe) && !byKey.has(procStem)) byKey.set(procStem, item);
            if (appNameKey && !byKey.has(appNameKey)) byKey.set(appNameKey, item);
          }
        }
      }

      for (const id of runningAppFirstSeen.keys()) {
        if (!activeUnpinnedIds.has(id)) runningAppFirstSeen.delete(id);
      }

      const customRank = new Map(customAppOrder.map((id, idx) => [id, idx]));
      const customBase = customAppOrder.length;
      const pinnedBase = customBase + pinned.length + 1;
      const getOrderKey = (item: any): number => {
        const cr = customRank.get(item.id);
        if (cr !== undefined) return cr;
        if (item.isPinned) return customBase + (pinnedRank.get(item.id) ?? 0);
        return pinnedBase + (runningAppFirstSeen.get(item.id) ?? Number.MAX_SAFE_INTEGER);
      };
      items.sort((a, b) => getOrderKey(a) - getOrderKey(b));

      const activeIconTheme = currentCfg.iconTheme || "fluent";
      const themedItems = await Promise.all(
        items.map(async (item) => {
          const resolved = await resolveThemedSidecarIcon(item, activeIconTheme);
          return {
            ...item,
            iconDataUrl: resolved.iconDataUrl,
            isCuratedIcon: resolved.isCuratedIcon,
          };
        })
      );

      if (mySeq !== appsPushSeq || disposed || !active) return;
      await invoke("push_taskbar_sidecar_apps", { apps: themedItems });

      const [vol, bat, wifi] = await Promise.all([
        invoke<number>("get_master_volume").catch(() => 0.72),
        invoke<[boolean, number] | null>("get_battery_status").catch(() => null),
        invoke<{ connected?: boolean; enabled?: boolean } | null>("get_wifi_status").catch(() => null),
      ]);
      if (mySeq !== appsPushSeq || disposed || !active) return;
      const clampedVol = typeof vol === "number" && Number.isFinite(vol) ? Math.max(0, Math.min(1, vol)) : 0.72;
      await invoke("push_taskbar_sidecar_telemetry", {
        telemetry: {
          volume: clampedVol,
          muted: clampedVol <= 0.005,
          wifiConnected: wifi ? Boolean(wifi.connected ?? wifi.enabled ?? true) : true,
          batteryPresent: Array.isArray(bat),
          batteryPercent: Array.isArray(bat) ? bat[1] : 100,
          batteryCharging: Array.isArray(bat) ? Boolean(bat[0]) : false,
          unreadNotifs: 0,
        },
      }).catch(() => {});
    } catch {}
  };

  const refreshModeAndSync = async () => {
    try {
      const mode = await invoke<string>("get_taskbar_renderer_mode");
      const wasActive = active;
      active = mode === "cpp";
      if (active && !wasActive) {
        currentCfg = await loadNavbarConfig().catch(() => currentCfg);
        await pushConfig(currentCfg);
        await pushAppsAndTelemetry();
        await pushModules(true);
      }
    } catch {}
  };

  void refreshModeAndSync();

  const handleConfigSync = (nextCfg: NavbarConfig) => {
    const prevTheme = currentCfg.iconTheme;
    currentCfg = nextCfg;
    if (nextCfg.iconTheme !== prevTheme) {
      void pushAppsAndTelemetry();
    }
    void pushModules(false);
  };

  const unsubCfg = subscribeToNavbarConfig(handleConfigSync);

  const onStorage = (ev: StorageEvent) => {
    if (ev.key === "island_language") {
      void pushConfig(currentCfg);
      void pushModules(true);
      return;
    }
    void pushModules(false);
  };
  const onLanguageChanged = () => {
    void pushConfig(currentCfg);
    void pushModules(true);
  };
  const onShelfUpdated = () => {
    void pushModules(false);
  };
  window.addEventListener("storage", onStorage);
  window.addEventListener("island_language_changed", onLanguageChanged);
  window.addEventListener("gili_shelf_updated", onShelfUpdated);

  const cleanups: Array<() => void> = [
    listenCrossWindowEvent("gili_water_changed", () => void pushModules(false)),
    listenCrossWindowEvent("gili_notes_updated", () => void pushModules(false)),
    listenCrossWindowEvent("gili_habit_updated", () => void pushModules(false)),
    listenCrossWindowEvent("gili_clipboard_updated", () => void pushModules(false)),
    listenCrossWindowEvent("gili_shelf_updated", () => void pushModules(false)),
  ];
  const track = (p: Promise<() => void>) => {
    p.then((fn) => {
      if (disposed) fn();
      else cleanups.push(fn);
    }).catch(() => {});
  };

  track(
    listen<NavbarConfig>("navbar_config_updated", (ev) => {
      if (ev.payload && typeof ev.payload === "object") {
        handleConfigSync(ev.payload);
      }
    })
  );

  track(
    listen<NavbarConfig>("gili-navbar-config-sync", (ev) => {
      if (ev.payload && typeof ev.payload === "object") {
        handleConfigSync(ev.payload);
      }
    })
  );

  track(
    listen("gili-pomodoro-sync", () => {
      void pushModules(false);
    })
  );

  track(
    listen<SidecarModuleActionPayload>("sidecar-module-action", async (ev) => {
      const handled = await handleSidecarModuleNotchAction(ev.payload);
      if (handled) {
        void pushModules(false);
      }
    })
  );

  track(
    listen<{ id?: string; moduleId?: string; action?: string }>("taskbar-sidecar-module-action", async (ev) => {
      const p = ev.payload;
      const rawId = p?.moduleId || p?.id;
      if (!rawId) return;
      const canon = resolveCanonicalModuleId(rawId);
      if (canon === "pomodoro" && p.action === "toggle_play_pause") {
        emit("gili-pomodoro-action", "toggle").catch(() => {});
      } else if (p.action === "context") {
        const nextModules = currentCfg.modules.map((m) =>
          resolveCanonicalModuleId(m.id) === canon
            ? { ...m, view: (m.view === "full" ? "compact" : "full") as "full" | "compact" }
            : m
        );
        const nextCfg: NavbarConfig = { ...currentCfg, modules: nextModules };
        currentCfg = nextCfg;
        await saveNavbarConfig(nextCfg).catch(() => {});
        await emit("navbar_config_updated", nextCfg).catch(() => {});
        await emit("gili-navbar-config-sync", nextCfg).catch(() => {});
      }
    })
  );

  track(
    listen<{ orderedIds?: string[] }>("taskbar-sidecar-reorder-apps", (ev) => {
      const order = ev.payload?.orderedIds;
      if (Array.isArray(order) && order.length > 0) {
        customAppOrder = order.filter((id) => typeof id === "string" && id.length > 0);
        savePersistedAppOrder(customAppOrder);
      }
    })
  );

  track(
    listen<{ modules?: Array<{ id: string; group?: number; fwZone?: string }> }>(
      "taskbar-sidecar-reorder-modules",
      async (ev) => {
        const order = ev.payload?.modules;
        if (!Array.isArray(order) || order.length === 0) return;
        const byId = new Map(currentCfg.modules.map((m) => [resolveCanonicalModuleId(m.id), m]));
        const nextList: NavbarConfig["modules"] = [];
        const seen = new Set<string>();
        for (const entry of order) {
          const cid = resolveCanonicalModuleId(entry.id);
          const orig = byId.get(cid);
          if (!orig || seen.has(cid)) continue;
          seen.add(cid);
          nextList.push({
            ...orig,
            group: (entry.group === 1 || entry.group === 2 || entry.group === 3 ? entry.group : orig.group) as 1 | 2 | 3,
            ...(entry.fwZone ? { fwZone: entry.fwZone as "left" | "center" | "right" } : {}),
          });
        }
        for (const orig of currentCfg.modules) {
          const cid = resolveCanonicalModuleId(orig.id);
          if (!seen.has(cid)) nextList.push(orig);
        }
        const nextCfg: NavbarConfig = { ...currentCfg, modules: nextList };
        currentCfg = nextCfg;
        await saveNavbarConfig(nextCfg).catch(() => {});
        await emit("navbar_config_updated", nextCfg).catch(() => {});
        await emit("gili-navbar-config-sync", nextCfg).catch(() => {});
        await pushConfig(nextCfg);
      }
    )
  );

  const timer = window.setInterval(() => {
    if (disposed) return;
    syncTick += 1;
    if (!active) {
      if (syncTick % 4 === 0) void refreshModeAndSync();
      return;
    }
    void pushModules(syncTick % 4 === 0);
    if (syncTick % 2 === 0) {
      void pushAppsAndTelemetry();
    }
  }, 1500);

  return () => {
    disposed = true;
    bridgeStarted = false;
    window.clearInterval(timer);
    window.removeEventListener("storage", onStorage);
    window.removeEventListener("island_language_changed", onLanguageChanged);
    window.removeEventListener("gili_shelf_updated", onShelfUpdated);
    unsubCfg();
    for (const fn of cleanups) {
      try {
        fn();
      } catch {}
    }
  };
}

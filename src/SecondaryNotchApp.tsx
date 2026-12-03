import React, { useState, useEffect, useRef, useMemo, useCallback } from "react";
import { motion, AnimatePresence } from "framer-motion";
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { load } from "@tauri-apps/plugin-store";
import { getCurrentWebviewWindow } from "@tauri-apps/api/webviewWindow";
import { MediaPayload } from "./types";
import { NotchSurface } from "./components/ui/NotchSurface";
import {
  IdleContentStyle,
  IdleSlotView,
  IdleLayoutConfig,
  IdleRuntimeData,
  getSavedIdleContentStyle,
  parseIdleContentStyle,
  parseIdleLayout,
  getSavedIdleLayout,
  saveIdleContentStyleLocal,
  measureIdleLayoutWidth,
} from "./components/ui/IdleLayoutSetting";
import { MediaThumbnail } from "./components/ui/MediaThumbnail";
import { AudioVisualizer } from "./components/ui/AudioVisualizer";
import { ScrollingText } from "./components/ui/ScrollingText";
import { IdleMascot } from "./components/ui/IdleMascot";
import {
  computeNotchGlassCssVars,
  getDefaultBlurForOpacity,
  resolveNotchThemeMode,
} from "./components/ui/settings/TransparencyControlSection";
import { getLanguage, setLanguage, Language } from "./services/i18n";
import { getCachedWeather, startWeatherAutoSync } from "./services/weatherService";
import { getTextWidth } from "./utils/text";
import { getPerceivedLuminance } from "./utils/colorUtils";
import {
  isStandbyDeepEcoPaused,
  subscribeStandbyDeepEcoPaused,
} from "./utils/standbyDeepEcoGuard";
import {
  NotchPosition,
  isValidNotchPosition,
  isBottomNotchPosition,
  isSideCenterNotchPosition,
  isLeftNotchPosition,
  isRightNotchPosition,
  isTopNotchPosition,
} from "./utils/notchGeometry";

export type NotchShape = "notch" | "island";

interface SystemMetricsPayload {
  cpu_usage: number;
  mem_usage: number;
  mem_used_gb: number;
  mem_total_gb: number;
  wifi_down_mbps: number;
  wifi_up_mbps: number;
}

function normalizeBatteryPayload(raw: unknown): { is_charging: boolean; percent: number } | null {
  if (!raw) return null;
  if (Array.isArray(raw) && raw.length >= 2) {
    const percent = Number(raw[1]);
    if (!Number.isNaN(percent) && percent <= 100) {
      return { is_charging: Boolean(raw[0]), percent };
    }
    return null;
  }
  if (typeof raw === "object") {
    const obj = raw as { is_charging?: unknown; percent?: unknown };
    const percent = Number(obj.percent);
    if (!Number.isNaN(percent) && percent <= 100) {
      return { is_charging: Boolean(obj.is_charging), percent };
    }
  }
  return null;
}

const smoothSpring = {
  type: "spring" as const,
  stiffness: 440,
  damping: 34,
  mass: 0.8,
};

export const SecondaryNotchApp: React.FC = () => {
  const notchRef = useRef<HTMLDivElement>(null);

  const [optTheme, setOptTheme] = useState<"dark" | "light" | "auto">(() => {
    return (localStorage.getItem("island_theme") as any) || "dark";
  });
  const [notchShape, setNotchShape] = useState<NotchShape>(() => {
    return (localStorage.getItem("island_notch_shape") as NotchShape) || "notch";
  });
  const [islandTopOffset, setIslandTopOffset] = useState<number>(() => {
    const v = localStorage.getItem("island_top_offset");
    return v ? Math.max(6, Math.min(16, Number(v))) : 10;
  });
  const [optPosition, setOptPosition] = useState<NotchPosition>(() => {
    return (localStorage.getItem("island_position") as NotchPosition) || "top";
  });
  const [optEars, setOptEars] = useState<boolean>(() => {
    const v = localStorage.getItem("island_ears");
    return v !== null ? v === "true" : true;
  });
  const [optIdleSize, setOptIdleSize] = useState<"compact" | "default" | "large">(() => {
    return (localStorage.getItem("island_idle_size") as any) || "default";
  });
  const [optFontSize, setOptFontSize] = useState<"small" | "default" | "large">(() => {
    return (localStorage.getItem("island_font_size") as any) || "default";
  });
  const [optOpacity, setOptOpacity] = useState<number>(() => {
    const v = localStorage.getItem("island_opacity");
    const parsed = v !== null ? Number(v) : NaN;
    return Number.isFinite(parsed) ? parsed : 1.0;
  });
  const [optBlur, setOptBlur] = useState<number>(() => {
    const v = localStorage.getItem("island_blur");
    const parsed = v !== null ? Number(v) : NaN;
    return Number.isFinite(parsed) ? parsed : 0;
  });
  const [isHidden, setIsHidden] = useState(false);
  const [optIdleColorEnabled, setOptIdleColorEnabled] = useState<boolean>(() => {
    return localStorage.getItem("island_idle_color_enabled") === "true";
  });
  const [optIdleColor, setOptIdleColor] = useState<string>(() => {
    return localStorage.getItem("island_idle_color") || "#1e1e24";
  });
  const [optIdleTextColorEnabled, setOptIdleTextColorEnabled] = useState<boolean>(() => {
    return localStorage.getItem("island_idle_text_color_enabled") === "true";
  });
  const [optIdleTextColor, setOptIdleTextColor] = useState<string>(() => {
    return localStorage.getItem("island_idle_text_color") || "#ffffff";
  });
  const [idleLayout, setIdleLayout] = useState<IdleLayoutConfig>(() => getSavedIdleLayout());
  const [optIdleStyle, setOptIdleStyle] = useState<IdleContentStyle>(() => getSavedIdleContentStyle());
  const [optLanguage, setOptLanguage] = useState<Language>(() => getLanguage());
  const [optMedia, setOptMedia] = useState<boolean>(true);

  const [time, setTime] = useState<Date>(() => new Date());
  const [battery, setBattery] = useState<{ is_charging: boolean; percent: number } | null>(null);
  const [weather, setWeather] = useState<{ temp: string; code: number; locationName?: string } | null>(() => {
    const cached = getCachedWeather();
    return cached
      ? { temp: cached.temp, code: cached.code, locationName: cached.locationName }
      : null;
  });
  const [media, setMedia] = useState<MediaPayload | null>(null);
  const [isPlaying, setIsPlaying] = useState<boolean>(false);
  const [networkPing, setNetworkPing] = useState<number | null>(null);
  const [sysMetrics, setSysMetrics] = useState<SystemMetricsPayload | null>(null);
  const [pendingTodosCount, setPendingTodosCount] = useState<number>(() => {
    try {
      const todos = JSON.parse(localStorage.getItem("island_todo_list") || "[]");
      return todos.filter((t: any) => !t.completed).length;
    } catch {
      return 0;
    }
  });
  const [stashedFilesCount, setStashedFilesCount] = useState<number>(() => {
    try {
      const shelf = JSON.parse(localStorage.getItem("island_shelf_files") || "[]");
      return shelf.length;
    } catch {
      return 0;
    }
  });

  useEffect(() => {
    const timer = setInterval(() => {
      if (isStandbyDeepEcoPaused()) return;
      setTime((prev) => {
        const now = new Date();
        return prev.getMinutes() === now.getMinutes() && prev.getHours() === now.getHours()
          ? prev
          : now;
      });
    }, 5000);
    const unsubDeepEco = subscribeStandbyDeepEcoPaused((paused) => {
      if (!paused) setTime(new Date());
    });
    return () => {
      clearInterval(timer);
      unsubDeepEco();
    };
  }, []);

  useEffect(() => {
    return startWeatherAutoSync((data) => {
      setWeather({
        temp: data.temp,
        code: data.code,
        locationName: data.locationName,
      });
    });
  }, []);

  const needsSystemMetrics =
    idleLayout.left === "cpu" ||
    idleLayout.left === "ram" ||
    idleLayout.left === "netspeed" ||
    idleLayout.center === "cpu" ||
    idleLayout.center === "ram" ||
    idleLayout.center === "netspeed" ||
    idleLayout.right === "cpu" ||
    idleLayout.right === "ram" ||
    idleLayout.right === "netspeed";

  useEffect(() => {
    if (!needsSystemMetrics) return;
    let mounted = true;
    const fetchMetrics = async () => {
      try {
        const res = await invoke<SystemMetricsPayload>("get_system_metrics");
        if (mounted && res) setSysMetrics(res);
      } catch {}
    };

    fetchMetrics();
    const interval = setInterval(() => {
      if (!isStandbyDeepEcoPaused()) fetchMetrics();
    }, 1500);
    const unsubDeepEco = subscribeStandbyDeepEcoPaused((paused) => {
      if (!paused) fetchMetrics();
    });
    return () => {
      mounted = false;
      clearInterval(interval);
      unsubDeepEco();
    };
  }, [needsSystemMetrics]);

  useEffect(() => {
    load("settings.json", { autoSave: false })
      .then(async (s) => {
        const mediaPref = await s.get("opt_media");
        if (typeof mediaPref === "boolean") setOptMedia(mediaPref);

        const pos = await s.get("opt_position");
        if (isValidNotchPosition(pos)) {
          setOptPosition(pos);
          try { localStorage.setItem("island_position", pos); } catch {}
        }
        const op = await s.get("opt_opacity");
        if (op !== null && op !== undefined && Number.isFinite(Number(op))) {
          setOptOpacity(Number(op));
          try { localStorage.setItem("island_opacity", String(op)); } catch {}
        }
        const bl = await s.get("opt_blur");
        if (bl !== null && bl !== undefined && Number.isFinite(Number(bl))) {
          setOptBlur(Number(bl));
          try { localStorage.setItem("island_blur", String(bl)); } catch {}
        } else if (op !== null && op !== undefined && Number.isFinite(Number(op))) {
          const defBlur = getDefaultBlurForOpacity(Number(op));
          setOptBlur(defBlur);
          try { localStorage.setItem("island_blur", String(defBlur)); } catch {}
        }
        const shape = await s.get("notch_shape");
        if (shape === "notch" || shape === "island") {
          setNotchShape(shape);
          try { localStorage.setItem("island_notch_shape", shape); } catch {}
        }
        const topOff = await s.get("island_top_offset");
        if (typeof topOff === "number" && topOff >= 6 && topOff <= 16) {
          setIslandTopOffset(topOff);
          try { localStorage.setItem("island_top_offset", String(topOff)); } catch {}
        }
        const ears = await s.get("opt_ears");
        if (typeof ears === "boolean") {
          setOptEars(ears);
          try { localStorage.setItem("island_ears", String(ears)); } catch {}
        }
        const theme = await s.get("opt_theme");
        if (theme === "dark" || theme === "light" || theme === "auto") {
          setOptTheme(theme);
          try { localStorage.setItem("island_theme", theme); } catch {}
        }
        const isz = await s.get("opt_idle_size");
        if (isz === "compact" || isz === "default" || isz === "large") {
          setOptIdleSize(isz);
          try { localStorage.setItem("island_idle_size", isz); } catch {}
        }
        const fsz = await s.get("opt_font_size");
        if (fsz === "small" || fsz === "default" || fsz === "large") {
          setOptFontSize(fsz);
          try { localStorage.setItem("island_font_size", fsz); } catch {}
        }
        const lang = await s.get("opt_language");
        if (lang === "en" || lang === "id") {
          setLanguage(lang as Language, false);
          setOptLanguage(lang as Language);
        }
        const idleColEnabled = await s.get("opt_idle_color_enabled");
        if (typeof idleColEnabled === "boolean") {
          setOptIdleColorEnabled(idleColEnabled);
          try { localStorage.setItem("island_idle_color_enabled", String(idleColEnabled)); } catch {}
        }
        const idleCol = await s.get("opt_idle_color");
        if (typeof idleCol === "string" && /^#[0-9a-fA-F]{3,8}$/.test(idleCol.trim())) {
          const hex = idleCol.trim();
          setOptIdleColor(hex);
          try { localStorage.setItem("island_idle_color", hex); } catch {}
        }
        const idleTextColEnabled = await s.get("opt_idle_text_color_enabled");
        if (typeof idleTextColEnabled === "boolean") {
          setOptIdleTextColorEnabled(idleTextColEnabled);
          try { localStorage.setItem("island_idle_text_color_enabled", String(idleTextColEnabled)); } catch {}
        }
        const idleTextCol = await s.get("opt_idle_text_color");
        if (typeof idleTextCol === "string" && /^#[0-9a-fA-F]{3,8}$/.test(idleTextCol.trim())) {
          const hex = idleTextCol.trim();
          setOptIdleTextColor(hex);
          try { localStorage.setItem("island_idle_text_color", hex); } catch {}
        }
        const savedLayout = await s.get("opt_idle_layout");
        if (savedLayout) {
          const parsedLayout = parseIdleLayout(savedLayout);
          setIdleLayout(parsedLayout);
          try { localStorage.setItem("island_idle_layout", JSON.stringify(parsedLayout)); } catch {}
        }
        const savedStyle = await s.get("opt_idle_style");
        if (typeof savedStyle === "string") {
          const parsed = parseIdleContentStyle(savedStyle);
          setOptIdleStyle(parsed);
          saveIdleContentStyleLocal(parsed);
        }
      })
      .catch(() => {});

    const unlistenTrayToggle = getCurrentWebviewWindow().listen("tray-toggle-visibility", () => {
      setIsHidden((prev) => !prev);
    });

    invoke<unknown>("get_battery_status")
      .then((res) => {
        setBattery(normalizeBatteryPayload(res));
      })
      .catch(() => {});

    const unlistenBattery = listen<unknown>("battery-update", (e) => {
      const parsed = normalizeBatteryPayload(e.payload);
      if (parsed) setBattery(parsed);
    });

    const unlistenMedia = listen<MediaPayload>("media-update", (e) => {
      const p = e.payload;
      if (p && (p.title || p.artist)) {
        setMedia(p);
        setIsPlaying(Boolean(p.is_playing));
      } else {
        setMedia(null);
        setIsPlaying(false);
      }
    });

    const unlistenPing = listen<number>("network-ping", (e) => {
      setNetworkPing(typeof e.payload === "number" ? e.payload : null);
    });

    const unlistenSettings = listen<any>("gili-settings-sync", (e) => {
      const payload = e.payload;
      if (!payload || typeof payload !== "object") return;
      if (payload.type === "settings_reset") {
        window.location.reload();
        return;
      }
      const syncKey = payload.type === "setting_key" ? payload.key : payload.type;
      const value = payload.value;
      if (syncKey === "notch_shape") setNotchShape(value);
      else if (syncKey === "island_top_offset") setIslandTopOffset(Number(value));
      else if (syncKey === "opt_position") setOptPosition(value);
      else if (syncKey === "opt_ears") setOptEars(Boolean(value));
      else if (syncKey === "opt_theme") setOptTheme(value);
      else if (syncKey === "opt_opacity") setOptOpacity(Number(value));
      else if (syncKey === "opt_blur") setOptBlur(Number(value));
      else if (syncKey === "opt_idle_layout") setIdleLayout(parseIdleLayout(value));
      else if (syncKey === "opt_idle_style") {
        const parsed = parseIdleContentStyle(value);
        setOptIdleStyle(parsed);
        saveIdleContentStyleLocal(parsed);
      }
      else if (syncKey === "opt_idle_size") setOptIdleSize(value);
      else if (syncKey === "opt_font_size") setOptFontSize(value);
      else if (syncKey === "opt_idle_color_enabled") setOptIdleColorEnabled(Boolean(value));
      else if (syncKey === "opt_idle_color") setOptIdleColor(value);
      else if (syncKey === "opt_idle_text_color_enabled") setOptIdleTextColorEnabled(Boolean(value));
      else if (syncKey === "opt_idle_text_color") setOptIdleTextColor(value);
      else if (syncKey === "opt_media") setOptMedia(Boolean(value));
      else if (syncKey === "opt_language") {
        setLanguage(value, false);
        setOptLanguage(value);
      }
    });

    const handleStorage = () => {
      try {
        setIdleLayout(getSavedIdleLayout());
        setOptIdleStyle(getSavedIdleContentStyle());
        const todos = JSON.parse(localStorage.getItem("island_todo_list") || "[]");
        setPendingTodosCount(todos.filter((t: any) => !t.completed).length);
        const shelf = JSON.parse(localStorage.getItem("island_shelf_files") || "[]");
        setStashedFilesCount(shelf.length);
        const cached = getCachedWeather();
        if (cached) {
          setWeather({
            temp: cached.temp,
            code: cached.code,
            locationName: cached.locationName,
          });
        }
      } catch {}
    };
    window.addEventListener("storage", handleStorage);

    return () => {
      unlistenTrayToggle.then((f) => f());
      unlistenBattery.then((f) => f());
      unlistenMedia.then((f) => f());
      unlistenPing.then((f) => f());
      unlistenSettings.then((f) => f());
      window.removeEventListener("storage", handleStorage);
    };
  }, []);

  const [isSystemDark, setIsSystemDark] = useState<boolean>(() => {
    return typeof window !== "undefined" && window.matchMedia
      ? window.matchMedia("(prefers-color-scheme: dark)").matches
      : true;
  });

  useEffect(() => {
    if (typeof window === "undefined" || !window.matchMedia) return;
    const mq = window.matchMedia("(prefers-color-scheme: dark)");
    const onChange = (e: MediaQueryListEvent) => setIsSystemDark(e.matches);
    mq.addEventListener("change", onChange);
    return () => mq.removeEventListener("change", onChange);
  }, []);

  const isLightMode = useMemo(() => {
    if (optTheme === "auto") return !isSystemDark;
    return optTheme === "light";
  }, [optTheme, isSystemDark]);

  const effectiveIsLight = useMemo(() => {
    if (optIdleColorEnabled) {
      return getPerceivedLuminance(optIdleColor) >= 0.55;
    }
    return isLightMode;
  }, [isLightMode, optIdleColorEnabled, optIdleColor]);

  const dateDisplay = useMemo(() => {
    return time.toLocaleDateString(optLanguage === "id" ? "id-ID" : "en-US", {
      weekday: "short",
      day: "numeric",
      month: "short",
    });
  }, [time, optLanguage]);

  const fullDateTitle = useMemo(() => {
    return time.toLocaleDateString(optLanguage === "id" ? "id-ID" : "en-US", {
      weekday: "long",
      day: "numeric",
      month: "long",
      year: "numeric",
    });
  }, [time, optLanguage]);

  const handleOpenTab = useCallback((tab: string) => {
    invoke("trigger_notch_action", { action: `open_tab:${tab}` }).catch(() => {});
  }, []);

  const idleRuntimeData: IdleRuntimeData = useMemo(() => {
    return {
      battery,
      time,
      dateDisplay,
      fullDateTitle,
      weather,
      networkPing,
      pendingTodosCount,
      stashedFilesCount,
      fps: undefined,
      cpuUsage: sysMetrics?.cpu_usage,
      ramUsage: sysMetrics?.mem_usage,
      ramUsedGb: sysMetrics?.mem_used_gb,
      ramTotalGb: sysMetrics?.mem_total_gb,
      netDownMbps: sysMetrics?.wifi_down_mbps,
      netUpMbps: sysMetrics?.wifi_up_mbps,
      focusMode: "Normal",
      optLanguage,
      isLightMode: effectiveIsLight,
      customTextColor: optIdleTextColorEnabled && optIdleTextColor ? optIdleTextColor : null,
      idleStyle: optIdleStyle,
      onOpenTab: handleOpenTab as any,
    };
  }, [
    battery,
    time,
    dateDisplay,
    fullDateTitle,
    weather,
    networkPing,
    pendingTodosCount,
    stashedFilesCount,
    sysMetrics,
    optLanguage,
    effectiveIsLight,
    optIdleTextColorEnabled,
    optIdleTextColor,
    optIdleStyle,
    handleOpenTab,
  ]);

  const statFont = useMemo(() => {
    return optFontSize === "small"
      ? "bold 9px 'SF Pro Display', sans-serif"
      : optFontSize === "large"
      ? "bold 11.5px 'SF Pro Display', sans-serif"
      : "bold 10px 'SF Pro Display', sans-serif";
  }, [optFontSize]);

  const [pixelFontReadyTick, setPixelFontReadyTick] = useState(0);
  useEffect(() => {
    if (optIdleStyle !== "pixel" || typeof document === "undefined" || !("fonts" in document)) return;
    let active = true;
    document.fonts.ready.then(() => {
      if (active) setPixelFontReadyTick((n) => n + 1);
    }).catch(() => {});
    return () => { active = false; };
  }, [optIdleStyle]);

  const idleWidth = useMemo(() => {
    void pixelFontReadyTick;
    return measureIdleLayoutWidth(idleLayout, idleRuntimeData, statFont, false, false, optIdleSize, optIdleStyle);
  }, [idleLayout, idleRuntimeData, statFont, optIdleSize, optIdleStyle, pixelFontReadyTick]);

  const mediaPillWidth = useMemo(() => {
    if (!media) return idleWidth;
    const titleFont =
      optFontSize === "small"
        ? "600 12.5px 'Inter', sans-serif"
        : optFontSize === "large"
        ? "600 15.5px 'Inter', sans-serif"
        : "600 14px 'Inter', sans-serif";
    const artistFont =
      optFontSize === "small"
        ? "500 10px 'Inter', sans-serif"
        : optFontSize === "large"
        ? "500 12.5px 'Inter', sans-serif"
        : "500 11px 'Inter', sans-serif";
    const titleWidth = getTextWidth(media.title || "", titleFont);
    const artistWidth = getTextWidth(media.artist || "", artistFont);
    const maxTextWidth = Math.max(titleWidth, artistWidth);
    const baseWidth = Math.min(300, Math.max(175, Math.ceil(108 + maxTextWidth)));
    return Math.round(baseWidth * (optIdleSize === "compact" ? 0.96 : optIdleSize === "large" ? 1.08 : 1.0));
  }, [media, optFontSize, optIdleSize, idleWidth]);

  const idleHeight = optIdleSize === "compact" ? 28 : optIdleSize === "large" ? 36 : 32;
  const isMediaActive = Boolean(optMedia && media && isPlaying);

  const currentWidth = isMediaActive ? mediaPillWidth : idleWidth;
  const currentHeight = isMediaActive ? Math.round(48 * (idleHeight / 32)) : idleHeight;

  useEffect(() => {
    invoke("update_pill_size", {
      width: isHidden ? 0 : currentWidth,
      height: isHidden ? 0 : currentHeight,
      isBottom: isBottomNotchPosition(optPosition),
      position: optPosition,
      topOffset: islandTopOffset,
      isIsland: notchShape === "island",
      dpr: window.devicePixelRatio || 1.0,
    }).catch(() => {});
  }, [isHidden, currentWidth, currentHeight, optPosition, islandTopOffset, notchShape]);

  const isIsland = notchShape === "island";
  const isBot = isBottomNotchPosition(optPosition);
  const isLeftPos = isLeftNotchPosition(optPosition);
  const isRightPos = isRightNotchPosition(optPosition);
  const isTopPos = isTopNotchPosition(optPosition);
  const isSideCenter = isSideCenterNotchPosition(optPosition);

  const cornerRadius = isMediaActive ? "16px" : idleHeight >= 36 ? "14px" : "12px";
  const pillBorderRadius = isIsland
    ? `${Math.round(currentHeight / 2)}px`
    : optPosition === "left"
    ? `0px ${cornerRadius} ${cornerRadius} 0px`
    : optPosition === "right"
    ? `${cornerRadius} 0px 0px ${cornerRadius}`
    : isBot
    ? `${cornerRadius} ${cornerRadius} 0px 0px`
    : `0px 0px ${cornerRadius} ${cornerRadius}`;

  const activeIdleSlotCount =
    (idleLayout.left !== "none" ? 1 : 0) +
    (idleLayout.center !== "none" ? 1 : 0) +
    (idleLayout.right !== "none" ? 1 : 0);
  const isIdleEmpty = activeIdleSlotCount === 0;

  const handleMediaToggle = useCallback(() => {
    invoke("smtc_action", { action: "toggle" }).catch(() => {});
  }, []);

  const handleNotchClick = useCallback(() => {
    if (isHidden) return;
    invoke("trigger_notch_action", { action: "open_tab:preferred" }).catch(() => {});
  }, [isHidden]);

  const activeEffectiveThemeMode = resolveNotchThemeMode(Number(optOpacity), Number(optBlur));

  return (
    <div
      className={`w-screen h-screen flex bg-transparent pointer-events-none ${
        isLeftPos ? "justify-start" : isRightPos ? "justify-end" : "justify-center"
      } ${isTopPos ? "items-start" : isBot ? "items-end" : "items-center"}`}
    >
      <motion.div
        ref={notchRef}
        id="notch-pill"
        data-font-size={optFontSize}
        onClick={handleNotchClick}
        layout
        transition={smoothSpring}
        style={
          {
            width: isHidden ? 0 : currentWidth,
            height: isHidden ? 0 : currentHeight,
            opacity: isHidden ? 0 : 1,
            borderRadius: pillBorderRadius,
            "--shape-radius-top": isIsland
              ? `${Math.round(currentHeight / 2)}px`
              : isBot
              ? "32px"
              : "0px",
            "--shape-radius-bottom": `${Math.round(currentHeight / 2)}px`,
            "--top-offset": isIsland ? `${islandTopOffset}px` : "0px",
            ...computeNotchGlassCssVars(Number(optOpacity), Number(optBlur), effectiveIsLight, false),
          } as React.CSSProperties
        }
        className={`${
          effectiveIsLight ? "light" : "text-white"
        } relative shrink-0 bg-transparent ${isHidden ? "pointer-events-none" : "pointer-events-auto cursor-pointer"} select-none`}
      >
        <NotchSurface
          containerRef={notchRef}
          position={optPosition}
          notchShape={notchShape}
          withEars={Boolean(optEars && !isHidden)}
          isExpanded={false}
          themeMode={activeEffectiveThemeMode}
          opacity={Number(optOpacity)}
          blur={Number(optBlur)}
          isLightMode={effectiveIsLight}
          customColor={optIdleColorEnabled ? optIdleColor : null}
        />

        <div className={`absolute inset-0 z-10 overflow-hidden rounded-[inherit] ${isHidden ? "pointer-events-none" : "pointer-events-auto"} flex items-center justify-center`}>
          <AnimatePresence mode="wait">
            {isMediaActive && media ? (
              <motion.div
                key="secondary-media"
                initial={{ opacity: 0, scale: 0.96 }}
                animate={{ opacity: 1, scale: 1 }}
                exit={{ opacity: 0, scale: 0.96 }}
                transition={{ duration: 0.16 }}
                className="w-full h-full flex items-center justify-between gap-2.5 px-3 overflow-hidden"
              >
                <div className="w-full flex items-center justify-between gap-2.5 overflow-hidden">
                  <div
                    className={`${
                      optIdleSize === "compact" ? "w-[26px] h-[26px] rounded-[7px]" : "w-8 h-8 rounded-[9px]"
                    } bg-neutral-800/80 border border-white/10 shadow-sm flex items-center justify-center shrink-0 overflow-hidden relative`}
                  >
                    <MediaThumbnail media={media} />
                  </div>
                  <div className="flex flex-col justify-center overflow-hidden whitespace-nowrap flex-1 min-w-0">
                    <ScrollingText
                      text={media.title}
                      style={
                        optIdleTextColorEnabled && optIdleTextColor ? { color: optIdleTextColor } : undefined
                      }
                      className={`${
                        optFontSize === "small"
                          ? "text-[12px]"
                          : optFontSize === "large"
                          ? "text-[14.5px]"
                          : "text-[13px]"
                      } font-semibold tracking-tight leading-[1.2] translate-y-[3.5px] ${
                        effectiveIsLight ? "text-[#1d1d1f]" : "text-white"
                      }`}
                    />
                    <ScrollingText
                      text={media.artist}
                      style={
                        optIdleTextColorEnabled && optIdleTextColor
                          ? { color: optIdleTextColor, opacity: 0.75 }
                          : undefined
                      }
                      className={`${
                        optFontSize === "small"
                          ? "text-[9.5px]"
                          : optFontSize === "large"
                          ? "text-[11.5px]"
                          : "text-[10.5px]"
                      } font-medium leading-[1.2] mt-[1px] ${
                        effectiveIsLight ? "text-neutral-600" : "text-white/55"
                      }`}
                    />
                  </div>
                  <div className="flex items-center shrink-0">
                    <AudioVisualizer isPlaying={isPlaying} onToggle={handleMediaToggle} />
                  </div>
                </div>
              </motion.div>
            ) : (
              <motion.div
                key="secondary-idle"
                initial={{ opacity: 0, scale: 0.96 }}
                animate={{ opacity: 1, scale: 1 }}
                exit={{ opacity: 0, scale: 0.96 }}
                transition={{ duration: 0.16 }}
                className={`w-full h-full flex items-center justify-center overflow-hidden ${
                  isSideCenter
                    ? "px-1.5 py-2"
                    : optIdleStyle === "split_wing"
                    ? optIdleSize === "compact"
                      ? "px-2"
                      : optIdleSize === "large"
                      ? "px-3"
                      : "px-2.5"
                    : optIdleStyle === "compact_badge"
                    ? optIdleSize === "compact"
                      ? "px-[11px]"
                      : optIdleSize === "large"
                      ? "px-4"
                      : "px-[13px]"
                    : optIdleSize === "compact"
                    ? "px-[14px]"
                    : optIdleSize === "large"
                    ? "px-5"
                    : "px-4"
                }`}
              >
                {isIdleEmpty && !isSideCenter && (
                  <IdleMascot
                    idleHeight={idleHeight}
                    notchColor={optIdleColorEnabled ? optIdleColor : null}
                    isLightMode={effectiveIsLight}
                  />
                )}
                <div
                  className={`flex ${
                    isSideCenter
                      ? "flex-col gap-1"
                      : optIdleStyle === "split_wing"
                      ? optIdleSize === "compact"
                        ? "gap-[7px]"
                        : optIdleSize === "large"
                        ? "gap-[11px]"
                        : "gap-[9px]"
                      : optIdleStyle === "compact_badge"
                      ? optIdleSize === "compact"
                        ? "gap-2"
                        : optIdleSize === "large"
                        ? "gap-[13px]"
                        : "gap-[10px]"
                      : optIdleSize === "compact"
                      ? "gap-[10px]"
                      : optIdleSize === "large"
                      ? "gap-4"
                      : "gap-[13px]"
                  } items-center justify-center w-full relative z-10`}
                >
                  {idleLayout.left !== "none" && (
                    <motion.div
                      key={`idle-left-${idleLayout.left}`}
                      layout
                      transition={smoothSpring}
                      className="flex items-center shrink-0"
                    >
                      <IdleSlotView
                        item={idleLayout.left}
                        data={idleRuntimeData}
                        slotPosition="left"
                        isSideCenter={isSideCenter}
                        activeSlotCount={activeIdleSlotCount}
                      />
                    </motion.div>
                  )}
                  {idleLayout.center !== "none" && (
                    <motion.div
                      key={`idle-center-${idleLayout.center}`}
                      layout
                      transition={smoothSpring}
                      className="flex items-center shrink-0"
                    >
                      <IdleSlotView
                        item={idleLayout.center}
                        data={idleRuntimeData}
                        slotPosition="center"
                        isSideCenter={isSideCenter}
                        activeSlotCount={activeIdleSlotCount}
                      />
                    </motion.div>
                  )}
                  {idleLayout.right !== "none" && (
                    <motion.div
                      key={`idle-right-${idleLayout.right}`}
                      layout
                      transition={smoothSpring}
                      className="flex items-center shrink-0"
                    >
                      <IdleSlotView
                        item={idleLayout.right}
                        data={idleRuntimeData}
                        slotPosition="right"
                        isSideCenter={isSideCenter}
                        activeSlotCount={activeIdleSlotCount}
                      />
                    </motion.div>
                  )}
                </div>
              </motion.div>
            )}
          </AnimatePresence>
        </div>
      </motion.div>
    </div>
  );
};

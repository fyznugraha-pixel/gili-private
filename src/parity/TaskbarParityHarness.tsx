import React, { useEffect } from "react";
import { NavbarDock } from "../components/navbar/NavbarDock";
import { WindowPreviewCard, type WindowPreviewItem } from "../components/navbar/WindowPreviewCard";
import type { NavbarAppItem } from "../components/navbar/groups/PinnedAppsGroup";
import { setLanguage } from "../services/i18n";
import { DEFAULT_NAVBAR_CONFIG, type NavbarConfig } from "../types/navbar";
import { TaskbarFlyoutParityView } from "./TaskbarFlyoutParityView";

// Deterministic frozen fixture matching crates/gili-taskbar/src/model.rs::parity_apps 1:1
const FIXED_NOW = new Date(2026, 10, 23, 9, 41, 0);
const FIXED_BATTERY = { percent: 84, is_charging: true };

const FIXED_APPS: NavbarAppItem[] = [
  {
    id: "explorer",
    name: "File Explorer",
    iconType: "folder",
    isRunning: true,
    isActive: true,
    hwnd: 1001,
  },
  {
    id: "vscode",
    name: "VS Code",
    iconType: "code",
    isRunning: true,
    isActive: false,
    hwnd: 1002,
  },
  {
    id: "terminal",
    name: "Terminal",
    iconType: "terminal",
    isRunning: false,
    isActive: false,
  },
  {
    id: "settings",
    name: "Settings",
    iconType: "settings",
    isRunning: false,
    isActive: false,
  },
];

const FIXED_PREVIEW_WINDOWS: WindowPreviewItem[] = [
  {
    id: "win-1",
    title: "NavbarDock.tsx — island",
    isMinimized: false,
  },
  {
    id: "win-2",
    title: "gili-taskbar — Cargo.toml",
    isMinimized: true,
  },
];

function buildConfigForTarget(target: string): {
  config: NavbarConfig;
  isLight: boolean;
  richBg: boolean;
} {
  const base: NavbarConfig = {
    ...DEFAULT_NAVBAR_CONFIG,
    enabled: true,
    shape: "floating",
    position: "bottom",
    cornerRadius: 15,
    distanceFromEdge: 14,
    taskbarHeight: 48,
    iconSize: 40,
    iconSpacing: "tight",
    iconTheme: "fluent",
    style: "solid",
    background: "black",
    customColor: null,
    accent: "#3882F6",
    opacity: 100,
    blur: 68,
    clock24h: true,
  };

  switch (target) {
    case "taskbar-floating-liquid":
      return {
        config: { ...base, style: "liquid", opacity: 78, blur: 68 },
        isLight: false,
        richBg: true,
      };
    case "taskbar-anchored-solid":
      return {
        config: { ...base, shape: "anchored", distanceFromEdge: 0 },
        isLight: false,
        richBg: false,
      };
    case "taskbar-floating-light":
      return {
        config: {
          ...base,
          style: "solid",
          background: "custom",
          customColor: "#f4f4f8",
          opacity: 100,
        },
        isLight: true,
        richBg: false,
      };
    case "taskbar-vertical-left":
      return {
        config: { ...base, position: "left" },
        isLight: false,
        richBg: false,
      };
    case "taskbar-theme-glass":
      return {
        config: { ...base, style: "liquid", opacity: 78, blur: 68, iconTheme: "glass" },
        isLight: false,
        richBg: true,
      };
    case "taskbar-theme-neon-labels":
      return {
        config: { ...base, iconTheme: "neon", appLabels: true },
        isLight: false,
        richBg: false,
      };
    case "taskbar-theme-ios":
      return {
        config: { ...base, iconTheme: "ios" },
        isLight: false,
        richBg: false,
      };
    case "taskbar-mods-b1-compact": {
      const ids = [
        "sedang_diputar",
        "kontrol_media",
        "cuaca",
        "pantau_sistem",
        "jaringan",
        "pomodoro",
        "waktu_sholat",
        "water_tracker",
        "mode_fokus",
        "to_do_fokus",
      ];
      return {
        config: {
          ...base,
          modules: [
            { id: "startSearch", group: 1, enabled: true, view: "compact" },
            ...ids.map((id) => ({ id, group: 2 as const, enabled: true, view: "compact" as const })),
            { id: "clockDate", group: 3, enabled: true, view: "compact" },
          ],
        },
        isLight: false,
        richBg: false,
      };
    }
    case "taskbar-mods-b1-pills-a":
      return {
        config: {
          ...base,
          modules: [
            { id: "sedang_diputar", group: 2, enabled: true, view: "full" },
            { id: "kontrol_media", group: 2, enabled: true, view: "full" },
            { id: "cuaca", group: 2, enabled: true, view: "full" },
            { id: "pantau_sistem", group: 2, enabled: true, view: "full" },
            { id: "jaringan", group: 2, enabled: true, view: "full" },
          ],
        },
        isLight: false,
        richBg: false,
      };
    case "taskbar-mods-b1-pills-b":
      return {
        config: {
          ...base,
          modules: [
            { id: "pomodoro", group: 2, enabled: true, view: "full" },
            { id: "water_tracker", group: 2, enabled: true, view: "full" },
            { id: "mode_fokus", group: 2, enabled: true, view: "full" },
            { id: "to_do_fokus", group: 2, enabled: true, view: "full" },
            { id: "waktu_sholat", group: 2, enabled: true, view: "compact" },
          ],
        },
        isLight: false,
        richBg: false,
      };
    case "taskbar-mods-b2-sys":
      return {
        config: {
          ...base,
          modules: [
            "gpu_suhu",
            "penyimpanan",
            "desktop_virtual",
            "output_audio",
            "mixer_suara",
            "privasi_kamera_mic",
            "hotspot_vpn",
          ].map((id) => ({ id, group: 2 as const, enabled: true, view: "full" as const })),
        },
        isLight: false,
        richBg: false,
      };
    case "taskbar-mods-b2-life":
      return {
        config: {
          ...base,
          modules: [
            "visualizer",
            "suara_ambient",
            "kualitas_udara",
            "check_in_mood",
            "kalkulator_konverter",
            "peluncur_cepat",
            "tangkap_layar",
          ].map((id) => ({ id, group: 2 as const, enabled: true, view: "full" as const })),
        },
        isLight: false,
        richBg: false,
      };
    case "taskbar-mods-b2-compact":
      return {
        config: {
          ...base,
          modules: [
            "baterai_daya",
            "baterai_perangkat",
            "drop_zone_mini",
            "catat_cepat",
            "clipboard",
            "streak_kebiasaan",
            "waktu_layar",
            "jadwal_kelas",
            "text_snippet",
            "kutipan_harian",
            "jam_dunia",
            "visualizer",
            "check_in_mood",
            "gpu_suhu",
            "penyimpanan",
          ].map((id) => ({ id, group: 2 as const, enabled: true, view: "compact" as const })),
        },
        isLight: false,
        richBg: false,
      };
    case "taskbar-floating-solid":
    default:
      return { config: base, isLight: false, richBg: false };
  }
}

function seedBatch1LocalStorage() {
  try {
    localStorage.setItem(
      "gili_live_media_v1",
      JSON.stringify({ title: "Midnight City", artist: "M83", is_playing: false })
    );
    localStorage.setItem(
      "gili_weather_cache_v3",
      JSON.stringify({ city: "Bandung", temp: 27, condition: "Cerah", isRain: false, humidity: 68 })
    );
    localStorage.setItem(
      "gili_water_data",
      JSON.stringify({
        records: [{ id: "parity_w1", timestamp: Date.now(), amountMl: 1500, isManual: true }],
        settings: { dailyTargetMl: 3000 },
      })
    );
    localStorage.setItem(
      "island_todo_list",
      JSON.stringify([
        { id: "p1", text: "Ship native taskbar", completed: false, createdAt: 1700000000000 },
        { id: "p2", text: "Verify flyouts 1:1", completed: false, createdAt: 1700000001000 },
        { id: "p3", text: "Migrate Dynamic Island", completed: false, createdAt: 1700000002000 },
      ])
    );
  } catch {}
}

export const TaskbarParityHarness: React.FC<{ target: string }> = ({ target }) => {
  setLanguage("en");
  try {
    localStorage.setItem("gili_language", "en");
    localStorage.setItem("island_language", "en");
  } catch {}

  if (target.startsWith("taskbar-flyout-")) {
    return <TaskbarFlyoutParityView target={target} />;
  }

  if (target.startsWith("taskbar-mods-")) {
    seedBatch1LocalStorage();
  }

  const { config, isLight, richBg } = buildConfigForTarget(target);

  useEffect(() => {
    document.documentElement.classList.add("navbar-window");
    document.body.classList.add("navbar-window");
    document.documentElement.classList.toggle("light", isLight);
    document.documentElement.setAttribute("data-taskbar-light", isLight ? "true" : "false");
  }, [isLight]);

  if (target === "taskbar-window-preview") {
    return (
      <div
        style={{ background: "rgb(18, 22, 32)" }}
        className="relative w-screen h-screen overflow-hidden select-none"
      >
        <div style={{ position: "absolute", left: "50%", top: "194px", width: 0, height: 0 }}>
          <WindowPreviewCard
            appName="VS Code"
            windows={FIXED_PREVIEW_WINDOWS}
            position="bottom"
            accentColor="#3882F6"
            isLightMode={false}
          />
        </div>
      </div>
    );
  }

  const isVertical = config.position === "left" || config.position === "right";
  const alignClass =
    config.position === "left"
      ? "flex-row items-center justify-start"
      : config.position === "right"
      ? "flex-row items-center justify-end"
      : config.position === "top"
      ? "flex-col items-center justify-start"
      : "flex-col items-center justify-end";

  return (
    <div
      style={{
        background: richBg
          ? "linear-gradient(135deg, rgb(30, 58, 138) 0%, rgb(88, 28, 135) 50%, rgb(15, 118, 110) 100%)"
          : "rgb(18, 22, 32)",
      }}
      className={`w-screen h-screen overflow-hidden select-none flex ${alignClass}`}
    >
      <div className={isVertical ? "flex items-center" : "flex justify-center"}>
        <NavbarDock
          config={config}
          isPreview={false}
          isHidden={false}
          parityApps={FIXED_APPS}
          parityNow={FIXED_NOW}
          parityBattery={FIXED_BATTERY}
        />
      </div>
    </div>
  );
};

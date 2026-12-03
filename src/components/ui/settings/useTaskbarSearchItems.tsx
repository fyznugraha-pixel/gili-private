import React, { useCallback, useEffect, useRef, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import {
  AlignCenterHorizontal,
  AlignCenterVertical,
  AppWindow,
  ArrowLeftRight,
  EyeOff,
  Layers,
  Monitor,
  PanelBottom,
  Shield,
  SlidersHorizontal,
} from "lucide-react";
import { Language } from "../../../services/i18n";
import {
  DEFAULT_NAVBAR_CONFIG,
  NavbarConfig,
  NavbarFullWidthAlign,
  NavbarModuleStyle,
  NavbarPosition,
  NavbarShape,
} from "../../../types/navbar";
import {
  loadNavbarConfig,
  saveNavbarConfig,
  subscribeToNavbarConfig,
} from "../../../services/navbarConfigService";
import { IosSwitch } from "../../ios/IosSwitch";
import { IosSegmentedControl } from "../../ios/IosSegmentedControl";
import { SettingsSubtab } from "./SettingsSubnav";

export type SearchTargetTab = SettingsSubtab | "navbar";

export interface SearchableSettingItem {
  id: string;
  tab: SearchTargetTab;
  tabLabel: string;
  title: string;
  subtitle?: string;
  keywords: string[];
  icon: React.ReactNode;
  iconBgClass: string;
  iconColorClass: string;
  control: React.ReactNode;
}

interface UseTaskbarSearchItemsOptions {
  optLanguage: Language;
  isTaskbarProLocked?: boolean;
  onOpenTaskbarSection: () => void;
}

export function useTaskbarSearchItems({
  optLanguage,
  isTaskbarProLocked = false,
  onOpenTaskbarSection,
}: UseTaskbarSearchItemsOptions): SearchableSettingItem[] {
  const isId = optLanguage === "id";
  const [config, setConfig] = useState<NavbarConfig>(DEFAULT_NAVBAR_CONFIG);
  const configRef = useRef<NavbarConfig>(DEFAULT_NAVBAR_CONFIG);
  configRef.current = config;

  useEffect(() => {
    let active = true;
    loadNavbarConfig().then((loaded) => {
      if (active) {
        configRef.current = loaded;
        setConfig(loaded);
      }
    });
    const unsubscribe = subscribeToNavbarConfig((synced) => {
      if (active) {
        configRef.current = synced;
        setConfig(synced);
      }
    });
    return () => {
      active = false;
      unsubscribe();
    };
  }, []);

  const patchConfig = useCallback(
    async (patch: Partial<NavbarConfig>) => {
      if (
        isTaskbarProLocked &&
        (patch.enabled !== undefined || patch.hideWindowsTaskbar !== undefined)
      ) {
        onOpenTaskbarSection();
        return;
      }

      const nextConfig: NavbarConfig = { ...configRef.current, ...patch };
      configRef.current = nextConfig;
      setConfig(nextConfig);
      await saveNavbarConfig(nextConfig);

      if (isTaskbarProLocked) {
        return;
      }

      if (patch.enabled !== undefined) {
        try {
          await invoke("toggle_navbar", { enabled: patch.enabled });
          if (patch.enabled && nextConfig.hideWindowsTaskbar) {
            await invoke("set_windows_taskbar_visible", { visible: false });
          } else if (!patch.enabled) {
            await invoke("set_windows_taskbar_visible", { visible: true });
          }
        } catch {}
      }

      if (patch.hideWindowsTaskbar !== undefined && nextConfig.enabled) {
        try {
          await invoke("set_windows_taskbar_visible", {
            visible: !patch.hideWindowsTaskbar,
          });
        } catch {}
      }
    },
    [isTaskbarProLocked, onOpenTaskbarSection]
  );

  const tabLabel = "Taskbar";
  const isVerticalEdge = config.position === "left" || config.position === "right";
  const fullWidthAlign: NavbarFullWidthAlign =
    config.fullWidthAlign === "left" || config.fullWidthAlign === "right"
      ? config.fullWidthAlign
      : "center";
  const effectiveEnabled = !isTaskbarProLocked && config.enabled;
  const effectiveHideNative = !isTaskbarProLocked && config.hideWindowsTaskbar;

  return [
    {
      id: "taskbar_enable",
      tab: "navbar",
      tabLabel,
      title: isId ? "Aktifkan Taskbar Gili" : "Enable Gili Taskbar",
      subtitle: isTaskbarProLocked
        ? isId
          ? "Memerlukan lisensi Gili Pro untuk menjalankan taskbar live"
          : "Requires Gili Pro license to run the live taskbar"
        : isId
        ? "Tampilkan dock & taskbar kustom Gili di tepi layar"
        : "Show Gili custom dock & taskbar along the screen edge",
      keywords: [
        "taskbar",
        "dock",
        "navbar",
        "gili taskbar",
        "aktifkan",
        "enable",
        "bar",
        "pro",
      ],
      icon: <Shield size={18} />,
      iconBgClass: "bg-[#122238]",
      iconColorClass: "text-[#0a84ff]",
      control: (
        <IosSwitch
          checked={effectiveEnabled}
          onChange={(enabled) => {
            void patchConfig({ enabled });
          }}
          activeColor="blue"
        />
      ),
    },
    {
      id: "taskbar_shape",
      tab: "navbar",
      tabLabel,
      title: isId ? "Bentuk Taskbar (Shape)" : "Taskbar Dock Shape",
      subtitle: isId
        ? "Pilih Nempel, Melayang, atau Penuh ujung-ke-ujung ala Windows"
        : "Choose Anchored, Floating, or edge-to-edge Full Width",
      keywords: [
        "taskbar",
        "dock",
        "shape",
        "bentuk",
        "bingkai",
        "full width",
        "fullwidth",
        "lebar penuh",
        "penuh",
        "anchored",
        "nempel",
        "floating",
        "melayang",
        "windows taskbar",
        "edge to edge",
      ],
      icon: <PanelBottom size={18} />,
      iconBgClass: "bg-[#161c33]",
      iconColorClass: "text-[#3882f6]",
      control: (
        <IosSegmentedControl<NavbarShape>
          value={config.shape}
          onChange={(shape) => {
            void patchConfig({ shape });
          }}
          options={[
            { value: "anchored", label: isId ? "Nempel" : "Anchored" },
            { value: "floating", label: isId ? "Melayang" : "Floating" },
            { value: "fullWidth", label: isId ? "Penuh" : "Full Width" },
          ]}
        />
      ),
    },
    {
      id: "taskbar_full_width_align",
      tab: "navbar",
      tabLabel,
      title: isId ? "Posisi Isi Taskbar Full Width" : "Full-Width Taskbar Alignment",
      subtitle:
        config.shape === "fullWidth"
          ? isVerticalEdge
            ? isId
              ? "Atas, Tengah (3 zona), atau Bawah"
              : "Top, Center (3 zones), or Bottom"
            : isId
            ? "Kiri, Tengah (3 zona), atau Kanan"
            : "Left, Center (3 zones), or Right"
          : isId
          ? "Berlaku saat bentuk Taskbar diatur ke Penuh (Full Width)"
          : "Applies when Taskbar shape is set to Full Width",
      keywords: [
        "taskbar",
        "dock",
        "full width",
        "fullwidth",
        "lebar penuh",
        "penuh",
        "alignment",
        "align",
        "posisi ikon",
        "posisi isi",
        "rata tengah",
        "rata kiri",
        "rata kanan",
        "center",
        "left",
        "right",
        "top",
        "bottom",
        "tengah",
        "kiri",
        "kanan",
        "atas",
        "bawah",
        "zona",
        "windows 11",
        "windows 10",
      ],
      icon: isVerticalEdge ? (
        <AlignCenterHorizontal size={18} />
      ) : (
        <AlignCenterVertical size={18} />
      ),
      iconBgClass: "bg-[#13262d]",
      iconColorClass: "text-[#64d2ff]",
      control: (
        <IosSegmentedControl<NavbarFullWidthAlign>
          value={fullWidthAlign}
          onChange={(align) => {
            void patchConfig({
              fullWidthAlign: align,
              modules: configRef.current.modules.map(({ fwZone: _drop, ...rest }) => rest),
            });
          }}
          options={[
            {
              value: "left",
              label: isVerticalEdge
                ? isId
                  ? "Atas"
                  : "Top"
                : isId
                ? "Kiri"
                : "Left",
            },
            { value: "center", label: isId ? "Tengah" : "Center" },
            {
              value: "right",
              label: isVerticalEdge
                ? isId
                  ? "Bawah"
                  : "Bottom"
                : isId
                ? "Kanan"
                : "Right",
            },
          ]}
        />
      ),
    },
    {
      id: "taskbar_position",
      tab: "navbar",
      tabLabel,
      title: isId ? "Posisi Taskbar di Layar" : "Taskbar Screen Edge",
      subtitle: isId
        ? "Pilih sisi layar tempat taskbar ditampilkan"
        : "Choose which screen edge the taskbar sits on",
      keywords: [
        "taskbar",
        "dock",
        "position",
        "posisi",
        "tepi",
        "edge",
        "bottom",
        "top",
        "left",
        "right",
        "bawah",
        "atas",
        "kiri",
        "kanan",
      ],
      icon: <Monitor size={18} />,
      iconBgClass: "bg-[#1c1b33]",
      iconColorClass: "text-[#818cf8]",
      control: (
        <IosSegmentedControl<NavbarPosition>
          value={config.position}
          onChange={(position) => {
            void patchConfig({ position });
          }}
          options={[
            { value: "bottom", label: isId ? "Bawah" : "Bottom" },
            { value: "top", label: isId ? "Atas" : "Top" },
            { value: "left", label: isId ? "Kiri" : "Left" },
            { value: "right", label: isId ? "Kanan" : "Right" },
          ]}
        />
      ),
    },
    {
      id: "taskbar_autohide",
      tab: "navbar",
      tabLabel,
      title: isId ? "Sembunyikan Otomatis Taskbar" : "Taskbar Auto-Hide",
      subtitle: isId
        ? "Sembunyikan taskbar otomatis dan munculkan saat kursor ke tepi layar"
        : "Hide taskbar automatically and reveal when cursor hits the screen edge",
      keywords: [
        "taskbar",
        "dock",
        "auto hide",
        "autohide",
        "sembunyi",
        "otomatis",
        "intellihide",
        "ngumpet",
      ],
      icon: <EyeOff size={18} />,
      iconBgClass: "bg-[#14261d]",
      iconColorClass: "text-[#30d158]",
      control: (
        <IosSwitch
          checked={config.autoHide}
          onChange={(autoHide) => {
            void patchConfig({ autoHide });
          }}
        />
      ),
    },
    {
      id: "taskbar_hide_native",
      tab: "navbar",
      tabLabel,
      title: isId
        ? "Sembunyikan Taskbar Windows Asli"
        : "Hide Native Windows Taskbar",
      subtitle: isId
        ? "Sembunyikan taskbar bawaan Windows saat Gili Taskbar aktif"
        : "Hide the built-in Windows taskbar while Gili Taskbar is active",
      keywords: [
        "taskbar",
        "windows",
        "native",
        "asli",
        "ori",
        "hide",
        "sembunyikan",
        "ganti",
        "replace",
      ],
      icon: <AppWindow size={18} />,
      iconBgClass: "bg-[#2d2115]",
      iconColorClass: "text-[#ff9f0a]",
      control: (
        <IosSwitch
          checked={effectiveHideNative}
          onChange={(hideWindowsTaskbar) => {
            void patchConfig({ hideWindowsTaskbar });
          }}
        />
      ),
    },
    {
      id: "taskbar_module_style",
      tab: "navbar",
      tabLabel,
      title: isId ? "Gaya Bingkai Modul Taskbar" : "Taskbar Module Frame Style",
      subtitle: isId
        ? "Gunakan kartu warna khas modul atau ikuti gaya Liquid, Solid, dan Notch taskbar"
        : "Use per-module colorful cards or follow Liquid, Solid, and Notch taskbar style",
      keywords: [
        "taskbar",
        "modul",
        "module",
        "frame",
        "bingkai",
        "card",
        "kartu",
        "style",
        "gaya",
        "liquid",
        "solid",
        "notch",
        "ikut",
        "follow",
      ],
      icon: <Layers size={18} />,
      iconBgClass: "bg-[#192038]",
      iconColorClass: "text-[#60a5fa]",
      control: (
        <div className="flex items-center gap-2">
          {config.moduleStyle === "custom" && (
            <input
              type="color"
              aria-label={isId ? "Pilih warna latar modul" : "Pick module background color"}
              value={config.moduleCustomColor || "#1d4ed8"}
              onChange={(e) => {
                void patchConfig({ moduleCustomColor: e.target.value });
              }}
              className="w-7 h-7 rounded-[7px] border border-white/15 bg-transparent cursor-pointer p-0.5 shrink-0"
            />
          )}
          <IosSegmentedControl<NavbarModuleStyle>
            value={
              config.moduleStyle === "followTaskbar" || config.moduleStyle === "custom"
                ? config.moduleStyle
                : "colorful"
            }
            onChange={(moduleStyle) => {
              void patchConfig({
                moduleStyle,
                ...(moduleStyle === "custom" && !config.moduleCustomColor
                  ? { moduleCustomColor: "#1d4ed8" }
                  : {}),
              });
            }}
            options={[
              { value: "colorful", label: isId ? "Warna" : "Colorful" },
              { value: "followTaskbar", label: isId ? "Ikut Bar" : "Follow Bar" },
              { value: "custom", label: isId ? "Kustom" : "Custom" },
            ]}
          />
        </div>
      ),
    },
    {
      id: "taskbar_module_gap",
      tab: "navbar",
      tabLabel,
      title: isId ? "Jarak Antar Modul Taskbar" : "Taskbar Module Spacing",
      subtitle: isId
        ? "Atur jarak piksel antar kartu modul di taskbar"
        : "Set pixel spacing between taskbar module cards",
      keywords: [
        "taskbar",
        "modul",
        "module",
        "jarak",
        "gap",
        "spacing",
        "spasi",
        "antar modul",
      ],
      icon: <SlidersHorizontal size={18} />,
      iconBgClass: "bg-[#142333]",
      iconColorClass: "text-[#3882F6]",
      control: (
        <div className="flex items-center gap-2">
          <input
            type="range"
            min={0}
            max={24}
            value={Math.max(0, Math.min(24, Math.round(config.moduleGap ?? 4)))}
            onChange={(e) => {
              void patchConfig({ moduleGap: Number(e.target.value) });
            }}
            aria-label={isId ? "Jarak Antar Modul Taskbar" : "Taskbar Module Spacing"}
            className="w-[86px] h-1.5 bg-zinc-500/25 rounded-full appearance-none cursor-pointer accent-[#0a84ff]"
          />
          <span className="text-[11.5px] font-mono tabular-nums min-w-[30px] text-right opacity-85">
            {Math.max(0, Math.min(24, Math.round(config.moduleGap ?? 4)))}px
          </span>
        </div>
      ),
    },
    {
      id: "taskbar_module_apps_gap",
      tab: "navbar",
      tabLabel,
      title: isId ? "Jarak Modul ke Apps Taskbar" : "Module-to-Apps Taskbar Spacing",
      subtitle: isId
        ? "Atur jarak piksel pemisah antara modul dan ikon aplikasi"
        : "Set pixel spacing between taskbar modules and app icons",
      keywords: [
        "taskbar",
        "modul",
        "module",
        "apps",
        "aplikasi",
        "jarak",
        "gap",
        "spacing",
        "spasi",
        "pemisah",
      ],
      icon: <ArrowLeftRight size={18} />,
      iconBgClass: "bg-[#14262c]",
      iconColorClass: "text-[#38bdf8]",
      control: (
        <div className="flex items-center gap-2">
          <input
            type="range"
            min={0}
            max={32}
            value={Math.max(0, Math.min(32, Math.round(config.moduleAppsGap ?? 8)))}
            onChange={(e) => {
              void patchConfig({ moduleAppsGap: Number(e.target.value) });
            }}
            aria-label={isId ? "Jarak Modul ke Apps Taskbar" : "Module-to-Apps Taskbar Spacing"}
            className="w-[86px] h-1.5 bg-zinc-500/25 rounded-full appearance-none cursor-pointer accent-[#0a84ff]"
          />
          <span className="text-[11.5px] font-mono tabular-nums min-w-[30px] text-right opacity-85">
            {Math.max(0, Math.min(32, Math.round(config.moduleAppsGap ?? 8)))}px
          </span>
        </div>
      ),
    },
  ];
}

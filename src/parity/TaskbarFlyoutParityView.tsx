import React, { useEffect } from "react";
import "../styles/taskbarTheme.css";
import { StartMenuView } from "../components/taskbarFlyout/views/StartMenuView";
import { SearchView } from "../components/taskbarFlyout/views/SearchView";
import { QuickSettingsView } from "../components/taskbarFlyout/views/QuickSettingsView";
import { SoundOutputMixerView } from "../components/taskbarFlyout/views/SoundOutputMixerView";
import { NotificationsCalendarView } from "../components/taskbarFlyout/views/NotificationsCalendarView";
import { TrayFlyoutView } from "../components/taskbarFlyout/views/TrayFlyoutView";

const FIXED_DATE_MS = new Date(2026, 10, 23, 9, 41, 0).getTime();

function installFrozenDateForFlyout() {
  const RealDate = window.Date;
  if ((RealDate as any).__GILI_FROZEN__) return;
  class FrozenDate extends RealDate {
    constructor(...args: any[]) {
      if (args.length === 0) {
        super(FIXED_DATE_MS);
      } else {
        super(...(args as [any]));
      }
    }
    static now() {
      return FIXED_DATE_MS;
    }
  }
  (FrozenDate as any).__GILI_FROZEN__ = true;
  (window as any).Date = FrozenDate;
}

function installFlyoutParityMocks() {
  const nowSec = Math.floor(FIXED_DATE_MS / 1000);
  const pinnedNames = [
    "File Explorer", "VS Code", "Terminal", "Chrome", "Spotify", "Settings",
    "Discord", "Notepad", "Calculator", "Figma", "Notion", "Slack",
  ];
  const pinnedApps = pinnedNames.map((name, i) => ({
    id: `app-${i}`,
    name,
    target_path: `C:\\Program Files\\${name}\\${name}.exe`,
    arguments: "",
    icon_base64: null,
    icon_type: null,
    lnk_path: `C:\\ProgramData\\Start\\${name}.lnk`,
  }));
  const recentFiles = [
    {
      id: "f1",
      name: "gili-taskbar.rs",
      path: "D:\\kerjaan\\projek-ndiri\\island\\src-tauri\\crates\\gili-taskbar\\src\\lib.rs",
      lnk_path: "",
      folder: "island",
      modified_ts: nowSec - 300,
      icon_base64: null,
      kind: "code",
    },
    {
      id: "f2",
      name: "Architecture Plan.md",
      path: "C:\\Users\\faiz\\Documents\\Architecture Plan.md",
      lnk_path: "",
      folder: "Documents",
      modified_ts: nowSec - 3600,
      icon_base64: null,
      kind: "doc",
    },
    {
      id: "f3",
      name: "Design Tokens",
      path: "C:\\Users\\faiz\\Desktop\\Design Tokens",
      lnk_path: "",
      folder: "Desktop",
      modified_ts: nowSec - 10800,
      icon_base64: null,
      kind: "folder",
    },
    {
      id: "f4",
      name: "dock-preview.png",
      path: "C:\\Users\\faiz\\Pictures\\dock-preview.png",
      lnk_path: "",
      folder: "Pictures",
      modified_ts: nowSec - 86400,
      icon_base64: null,
      kind: "image",
    },
  ];

  const trayItems = [
    ["NVIDIA", true, false],
    ["Discord", true, true],
    ["Spotify", false, true],
    ["Steam", true, true],
    ["Bluetooth", true, false],
    ["OneDrive", true, false],
    ["Gili", true, false],
    ["Docker", false, true],
  ] as const;

  const tauriMock = {
    invoke: async (cmd: string) => {
      switch (cmd) {
        case "get_username":
          return "Faiz";
        case "get_windows_pinned_apps":
          return pinnedApps;
        case "get_start_menu_apps":
          return pinnedApps;
        case "get_start_app_icons":
          return {};
        case "get_recent_files":
          return recentFiles;
        case "get_wifi_status":
          return { enabled: true, connected_ssid: "Gili_5G", networks: [] };
        case "get_bluetooth_status":
          return { enabled: false, connected_name: "", devices: [] };
        case "get_brightness":
          return 64;
        case "get_master_volume":
          return 0.72;
        case "get_master_mute":
          return false;
        case "get_system_power_info":
          return { is_charging: false, percent: 100 };
        case "get_quick_toggles_state":
          return {
            airplane_mode: false,
            battery_saver: false,
            night_light: false,
            hotspot_enabled: false,
            dnd_enabled: false,
          };
        case "get_accessibility_state":
          return {
            magnifier: false,
            colorFilter: false,
            narrator: false,
            monoAudio: false,
            liveCaptions: false,
          };
        case "get_current_media_state":
          return null;
        case "get_audio_endpoints":
          return [
            {
              id: "ep-1",
              name: "Speakers (Realtek High Definition Audio)",
              desc: "Realtek Audio",
              is_default: true,
              device_type: "speaker",
            },
            {
              id: "ep-2",
              name: "WH-1000XM5 Stereo",
              desc: "Bluetooth Headphones",
              is_default: false,
              device_type: "headphones",
            },
          ];
        case "get_audio_sessions":
          return [
            { pid: 101, name: "Music App", volume: 0.8, muted: false },
            { pid: 102, name: "Audio Stream", volume: 0.6, muted: false },
          ];
        case "get_spatial_audio_status":
          return {
            format_name: "Windows Sonic for Headphones",
            is_enabled: false,
            supported: true,
          };
        case "get_windows_dnd":
          return false;
        case "get_tray_background_apps":
          return trayItems.map(([name, isSys, canClose], i) => ({
            pid: 1000 + i,
            name,
            process_name: `${name.toLowerCase()}.exe`,
            exe_path: "",
            hwnd: null,
            is_minimized: false,
            is_system_tray: isSys,
            is_background_tray: !isSys,
            can_close: canClose,
            icon_base64: null,
          }));
        default:
          return null;
      }
    },
    transformCallback: () => 1,
    unregisterCallback: () => {},
  };

  (window as any).__TAURI_INTERNALS__ = tauriMock;

  try {
    localStorage.setItem("island_language", "en");
    localStorage.setItem(
      "gili_search_history_v1",
      JSON.stringify(["Settings", "Terminal", "Display"])
    );
    localStorage.setItem(
      "island_notification_history",
      JSON.stringify([
        {
          id: "n1",
          appName: "Gili",
          title: "Native Direct2D Taskbar Ready",
          body: "All 40 taskbar modules verified at 1:1 parity against WebView2.",
          category: "system",
          timestamp: new Date(2026, 10, 23, 9, 40, 0).getTime(),
          read: false,
        },
        {
          id: "n2",
          appName: "Calendar",
          title: "Team sync starts in 25 minutes",
          body: "Weekly architecture review in Meeting Room A.",
          category: "reminder",
          timestamp: new Date(2026, 10, 23, 9, 15, 0).getTime(),
          read: false,
        },
      ])
    );
  } catch {}
}

export const TaskbarFlyoutParityView: React.FC<{ target: string }> = ({ target }) => {
  installFrozenDateForFlyout();
  installFlyoutParityMocks();

  // QuickSettings parity fixture uses volume 50% (SoundMixer uses 72%)
  if (target === "taskbar-flyout-quick") {
    const prevInvoke = (window as any).__TAURI_INTERNALS__.invoke;
    (window as any).__TAURI_INTERNALS__.invoke = async (cmd: string) =>
      cmd === "get_master_volume" ? 0.5 : prevInvoke(cmd);
  }

  useEffect(() => {
    document.documentElement.setAttribute("data-taskbar-light", "false");
    document.documentElement.classList.remove("light");
  }, []);

  const noop = () => {};

  return (
    <div
      data-taskbar-theme="solid"
      data-taskbar-light="false"
      style={{ background: "rgb(18, 22, 32)" }}
      className="w-screen h-screen overflow-hidden flex flex-col select-none"
    >
      <div className="gili-flyout-container w-full h-full flex flex-col relative p-3.5 box-border overflow-hidden">
        <div className="relative z-10 w-full h-full flex flex-col">
          {target === "taskbar-flyout-start" ? (
            <StartMenuView onClose={noop} onOpenSearch={noop} />
          ) : target === "taskbar-flyout-search" ? (
            <SearchView onClose={noop} initialTab="all" />
          ) : target === "taskbar-flyout-quick" ? (
            <QuickSettingsView onClose={noop} onSwitchToVolumeMixer={noop} />
          ) : target === "taskbar-flyout-sound" ? (
            <SoundOutputMixerView onClose={noop} onBack={noop} />
          ) : target === "taskbar-flyout-notif-cal" ? (
            <NotificationsCalendarView onClose={noop} />
          ) : (
            <TrayFlyoutView onClose={noop} />
          )}
        </div>
      </div>
    </div>
  );
};

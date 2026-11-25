import React, { useEffect, useRef } from "react";
import { PanelLeftClose, PanelLeftOpen, Minus, Maximize2, Minimize2, X, Clock, Volume2, Send } from "lucide-react";
import {
  SettingsSidebar,
  SIDEBAR_SECTIONS,
  type SettingsWindowSection,
} from "../components/settingsWindow/SettingsSidebar";
import { GeneralTab } from "../components/ui/settings/GeneralTab";
import { AppearanceTab } from "../components/ui/settings/AppearanceTab";
import { ModulesTab } from "../components/ui/settings/ModulesTab";
import { KeyboardShortcutsCard } from "../components/ui/settings/KeyboardShortcutsCard";
import { AdvancedTab } from "../components/ui/settings/AdvancedTab";
import { TabsManagerView } from "../components/settingsWindow/TabsManagerView";
import { IdleTab } from "../components/ui/settings/IdleTab";
import { NavbarSettingsTab } from "../components/settingsWindow/navbar/NavbarSettingsTab";
import { StandbyTab } from "../components/ui/settings/StandbyTab";
import { DesktopWidgetsTab } from "../components/ui/settings/desktopWidgets/DesktopWidgetsTab";
import { AboutView } from "../components/settingsWindow/AboutView";
import { SupportView } from "../components/settingsWindow/SupportView";
import { SettingRow } from "../components/ui/settings/SettingRow";
import { IosSegmentedControl } from "../components/ios/IosSegmentedControl";
import { NotifSoundPicker } from "../components/ui/settings/NotifSoundPicker";
import { WindowsBannerRow } from "../components/ui/settings/WindowsBannerRow";
import { DEFAULT_IDLE_LAYOUT, IdleRuntimeData } from "../components/ui/IdleLayoutSetting";
import { DEFAULT_TABS_PREFERENCES } from "../services/tabConfigService";
import { setLanguage, t } from "../services/i18n";
import { SHORTCUT_ACTIONS, ShortcutActionId, ShortcutStatus } from "../services/shortcuts";

function installSettingsParityMocks() {
  if (typeof window === "undefined") return;
  const w = window as any;
  if (!w.__TAURI_INTERNALS__) {
    w.__TAURI_INTERNALS__ = {
      invoke: async (cmd: string) => {
        if (cmd.startsWith("plugin:event|")) return 0;
        if (cmd === "plugin:app|version") return "5.2.1";
        if (cmd === "is_autostart_enabled") return false;
        if (cmd === "get_windows_banners_hidden") return false;
        if (cmd === "check_shortcuts_status") return {};
        if (cmd === "get_taskbar_pro_status") {
          return {
            isPackagedMsix: true,
            hasPro: false,
            isLocked: true,
            source: "ms_store_locked",
            offerToken: "gili_taskbar_pro",
            storeId: null,
            productTitle: "Gili Pro",
            formattedPrice: null,
            checking: false,
            lastError: null,
          };
        }
        if (cmd === "get_pinned_apps" || cmd === "get_running_apps") return [];
        if (cmd === "get_available_monitors") {
          return [{ id: "primary", name: "Display 1", width: 1920, height: 1080, scale_factor: 1.0, is_primary: true, is_current: true }];
        }
        if (cmd === "is_standby_open" || cmd === "is_standby_deep_eco_active") return false;
        if (cmd === "get_desktop_widgets_config") {
          return {
            schema_version: 1,
            enabled: false,
            display_mode: "desktop_attached",
            board_hotkey: "Control+Alt+W",
            grid_scale: 1.0,
            positions_locked: false,
            auto_pause_fullscreen: true,
            auto_pause_power_saver: true,
            global_theme: {
              background_mode: "glass",
              tint_opacity: 0.42,
              text_primary: { mode: "auto_contrast" },
              text_secondary: { mode: "auto_contrast" },
              accent: { mode: "wallpaper_dominant" },
              card_color: { mode: "custom", color: { r: 22, g: 24, b: 32, a: 1 } },
              shadow_color: { r: 0, g: 0, b: 0, a: 0.6 },
              shadow_enabled: true,
              halo_enabled: true,
              font_family: "Segoe UI",
            },
            presets: [],
            recent_colors: ["#0A84FF", "#34C759", "#FF9F0A", "#FF453A", "#5E5CE6", "#FFFFFF", "#161820"],
            slots: [
              {
                slot_id: "slot_clock",
                monitor_id: "primary",
                size: "medium",
                grid_col: 0,
                grid_row: 0,
                active_index: 0,
                auto_rotate_minutes: 0,
                widgets: [{ instance_id: "inst_clock", widget_type: "styled_clock", style_override: null, settings: {} }],
              },
              {
                slot_id: "slot_sys",
                monitor_id: "primary",
                size: "medium",
                grid_col: 2,
                grid_row: 0,
                active_index: 0,
                auto_rotate_minutes: 0,
                widgets: [{ instance_id: "inst_sys", widget_type: "system_performance", style_override: null, settings: {} }],
              },
              {
                slot_id: "slot_media",
                monitor_id: "primary",
                size: "medium",
                grid_col: 0,
                grid_row: 2,
                active_index: 0,
                auto_rotate_minutes: 0,
                widgets: [{ instance_id: "inst_media", widget_type: "now_playing", style_override: null, settings: {} }],
              },
            ],
          };
        }
        if (cmd === "get_desktop_widgets_catalog") {
          const base = [
            { widget_type: "styled_clock", group: "time", group_label: "Time", name: "Styled Clock", description: "Desk clock", supported_sizes: ["small", "medium", "large"], default_size: "medium", data_source: "System", requires_setup: false, deep_link_feature: null },
            { widget_type: "system_performance", group: "system", group_label: "System", name: "System Performance", description: "CPU & RAM", supported_sizes: ["small", "medium", "large"], default_size: "medium", data_source: "Native", requires_setup: false, deep_link_feature: null },
            { widget_type: "now_playing", group: "media", group_label: "Media", name: "Now Playing", description: "SMTC media", supported_sizes: ["small", "medium", "large"], default_size: "medium", data_source: "SMTC", requires_setup: false, deep_link_feature: null },
          ];
          return Array.from({ length: 34 }, (_, idx) => base[idx] ?? { ...base[0], widget_type: `widget_${idx}`, name: `Widget ${idx}` });
        }
        if (cmd === "get_desktop_widgets_runtime_metrics") {
          return {
            running: false,
            edit_mode: false,
            board_visible: false,
            monitor_count: 1,
            active_widget_count: 3,
            gpu_adapter: "NVIDIA Direct2D",
            target_fps: 60,
            last_dirty_rects: 0,
            paused_reason: null,
            working_set_mb: 14.2,
            power_saver: false,
            high_contrast: false,
            reduced_motion: false,
            text_scale_factor: 1.0,
          };
        }
        if (cmd === "analyze_widget_wallpaper_contrast") {
          return {
            avg_luminance: 0.12,
            recommended_text_primary: { r: 255, g: 255, b: 255, a: 1 },
            recommended_text_secondary: { r: 212, g: 212, b: 216, a: 1 },
            dominant_accent: { r: 56, g: 130, b: 246, a: 1 },
            palette: ["#3882F6", "#34C3A0", "#8B5CF6"],
            low_contrast_warning: false,
            measured_contrast_ratio: 11.4,
            wallpaper_available: true,
          };
        }
        if (cmd === "get_widget_ical_status") return { configured: false, synced_count: 0, updated_label: "", error: null };
        if (cmd === "get_widget_photo_folder_status") return { folder_path: null, photo_count: 0 };
        if (cmd === "get_widget_storage_status") return { root_path: "", is_custom: false, total_scanned_bytes: 0, item_count: 0, scanning: false };
        if (cmd === "get_widget_kanban_board") return { todo: [], doing: [], done: [] };
        if (cmd === "get_widget_expenses") return { monthly_budget_idr: 0, entries: [] };
        return null;
      },
      transformCallback: () => 0,
      unregisterCallback: () => {},
      metadata: { currentWindow: { label: "settings" } },
    };
  }
}

interface ParitySceneConfig {
  section: SettingsWindowSection;
  isLightMode: boolean;
  isCollapsed: boolean;
  isMaximized?: boolean;
  shellOnly?: boolean;
  isTaskbarProLocked?: boolean;
  scrollY?: number;
}

function getScene(target: string): ParitySceneConfig {
  switch (target) {
    case "settings-shell-light":
      return { section: "general", isLightMode: true, isCollapsed: false, shellOnly: true, isTaskbarProLocked: true };
    case "settings-sidebar-collapsed":
      return { section: "appearance", isLightMode: false, isCollapsed: true, shellOnly: true, isTaskbarProLocked: true };
    case "settings-shell-dark":
      return { section: "general", isLightMode: false, isCollapsed: false, shellOnly: true, isTaskbarProLocked: true };
    case "settings-tab-appearance":
      return { section: "appearance", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-appearance-lower":
      return { section: "appearance", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 720 };
    case "settings-tab-notifications":
      return { section: "notifications", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-shortcuts":
      return { section: "shortcuts", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-system":
      return { section: "system", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-tabs":
      return { section: "tabs", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-tabs-lower":
      return { section: "tabs", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 560 };
    case "settings-tab-idle":
      return { section: "idle", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-taskbar":
      return { section: "navbar", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-taskbar-cards":
      return { section: "navbar", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 900 };
    case "settings-tab-taskbar-lower":
      return { section: "navbar", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 1920 };
    case "settings-tab-standby":
      return { section: "standby", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-standby-lower":
      return { section: "standby", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 640 };
    case "settings-tab-widgets":
      return { section: "widgets", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-widgets-lower":
      return { section: "widgets", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 900 };
    case "settings-tab-about":
      return { section: "about", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-about-lower":
      return { section: "about", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true, scrollY: 640 };
    case "settings-tab-support":
      return { section: "support", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
    case "settings-tab-general":
    default:
      return { section: "general", isLightMode: false, isCollapsed: false, shellOnly: false, isTaskbarProLocked: true };
  }
}

const DEFAULT_SHORTCUTS = Object.fromEntries(
  SHORTCUT_ACTIONS.map((a) => [a.id, a.defaultShortcut])
) as Record<ShortcutActionId, string | null>;

const DEFAULT_STATUSES = Object.fromEntries(
  SHORTCUT_ACTIONS.map((a) => [a.id, a.defaultShortcut ? "ok" : "inactive"])
) as Record<ShortcutActionId, ShortcutStatus>;

export const SettingsParityHarness: React.FC<{ target: string }> = ({ target }) => {
  installSettingsParityMocks();
  const scene = getScene(target);
  const { section, isLightMode, isCollapsed, isMaximized = false, shellOnly = false, scrollY = 0 } = scene;
  const mainRef = useRef<HTMLElement | null>(null);

  useEffect(() => {
    setLanguage("en");
    document.documentElement.classList.add("settings-window");
    document.body.classList.add("settings-window");
    if (isLightMode) {
      document.documentElement.classList.add("light");
    } else {
      document.documentElement.classList.remove("light");
    }
    document.body.style.margin = "0";
    document.body.style.overflow = "hidden";
    const syncScroll = () => {
      if (mainRef.current) {
        mainRef.current.scrollTop = scrollY;
      }
    };
    syncScroll();
    let observer: ResizeObserver | null = null;
    if (scrollY > 0 && mainRef.current?.firstElementChild) {
      observer = new ResizeObserver(syncScroll);
      observer.observe(mainRef.current.firstElementChild);
    }
    const raf = requestAnimationFrame(syncScroll);
    const tmr = window.setTimeout(syncScroll, 120);
    return () => {
      cancelAnimationFrame(raf);
      window.clearTimeout(tmr);
      observer?.disconnect();
    };
  }, [target, isLightMode, scrollY]);

  const currentSectionMeta =
    SIDEBAR_SECTIONS.find((s) => s.id === section) || SIDEBAR_SECTIONS[0];

  return (
    <div
      className={`w-screen h-screen overflow-hidden flex flex-col select-none ${
        isLightMode ? "light bg-[#f5f5f7] text-[#1d1d1f]" : "bg-[#0c0c10] text-white"
      }`}
    >
      <header
        data-tauri-drag-region
        className={`h-[44px] shrink-0 w-full flex items-center justify-between pl-4 pr-2.5 border-b ${
          isLightMode
            ? "bg-[#ebebef]/95 border-black/[0.08]"
            : "bg-[#141419]/95 border-white/[0.07]"
        }`}
      >
        <div data-tauri-drag-region className="flex items-center gap-2 pointer-events-auto">
          <button
            type="button"
            className={`w-7 h-7 rounded-[7px] flex items-center justify-center ${
              isLightMode ? "text-neutral-600" : "text-zinc-400"
            }`}
          >
            {isCollapsed ? (
              <PanelLeftOpen size={16} strokeWidth={2} />
            ) : (
              <PanelLeftClose size={16} strokeWidth={2} />
            )}
          </button>
          <div data-tauri-drag-region className="flex items-center gap-2">
            <img
              src="/logo/LOGO-GILI.png"
              alt="Gili"
              draggable={false}
              className="w-5 h-5 rounded-[5px] object-contain shrink-0 pointer-events-none"
            />
            <span
              className={`text-[13px] font-semibold tracking-tight ${
                isLightMode ? "text-neutral-800" : "text-zinc-100"
              }`}
            >
              Gili Settings
            </span>
          </div>
        </div>

        <div className="flex items-center gap-1 pointer-events-auto">
          <button type="button" className={`w-8 h-7 rounded-[8px] flex items-center justify-center ${isLightMode ? "text-neutral-600" : "text-zinc-400"}`}>
            <Minus size={15} strokeWidth={2} />
          </button>
          <button type="button" className={`w-8 h-7 rounded-[8px] flex items-center justify-center ${isLightMode ? "text-neutral-600" : "text-zinc-400"}`}>
            {isMaximized ? <Minimize2 size={13} strokeWidth={2} /> : <Maximize2 size={13} strokeWidth={2} />}
          </button>
          <button type="button" className={`w-8 h-7 rounded-[8px] flex items-center justify-center ${isLightMode ? "text-neutral-600" : "text-zinc-400"}`}>
            <X size={15} strokeWidth={2} />
          </button>
        </div>
      </header>

      <div className="flex-1 flex min-h-0 w-full overflow-hidden">
        <SettingsSidebar
          activeSection={section}
          onSelectSection={() => {}}
          searchQuery=""
          onSearchChange={() => {}}
          optLanguage="en"
          isLightMode={isLightMode}
          appVersion="5.2.1"
          hasUpdate={false}
          isTaskbarProLocked={scene.isTaskbarProLocked}
          isCollapsed={isCollapsed}
          onToggleCollapse={() => {}}
        />

        <main
          ref={mainRef}
          className={`flex-1 h-full overflow-y-auto overflow-x-hidden settings-scroll px-6 py-5 ${
            isLightMode ? "bg-[#f5f5f7]" : "bg-[#0c0c10]"
          }`}
        >
          <div className="w-full flex flex-col gap-4">
            <div
              className={`flex items-center justify-between pb-3.5 mb-0.5 border-b ${
                isLightMode ? "border-black/[0.08]" : "border-white/[0.07]"
              }`}
            >
              <div className="flex items-center gap-3.5">
                <div
                  className={`w-10 h-10 rounded-[12px] flex items-center justify-center text-white shadow-md shrink-0 ${currentSectionMeta.bgClass}`}
                >
                  {currentSectionMeta.icon}
                </div>
                <div className="flex flex-col">
                  <h1
                    className={`text-[19px] font-bold tracking-tight leading-tight ${
                      isLightMode ? "text-neutral-900" : "text-white"
                    }`}
                  >
                    {currentSectionMeta.labelEn}
                  </h1>
                  <p
                    className={`text-[12px] mt-0.5 ${
                      isLightMode ? "text-neutral-500" : "text-zinc-400"
                    }`}
                  >
                    {currentSectionMeta.subEn}
                  </p>
                </div>
              </div>
            </div>

            {!shellOnly && section === "general" && (
              <GeneralTab
                optLanguage="en"
                onChangeLanguage={() => {}}
                isAutostart={false}
                onToggleAutostart={() => {}}
                showGreeting={true}
                onToggleGreeting={() => {}}
                greetingNameMode="auto"
                onChangeGreetingNameMode={() => {}}
                customGreetingName=""
                onChangeCustomGreetingName={() => {}}
                optAutoCompact={true}
                onToggleAutoCompact={() => {}}
                optAutoCompactMode="browser"
                onChangeAutoCompactMode={() => {}}
                optNotifTime={5}
                onChangeNotifTime={() => {}}
                optNotifSound="glass"
                onChangeNotifSound={() => {}}
                optCloseDelay={1}
                onChangeCloseDelay={() => {}}
                shortcuts={DEFAULT_SHORTCUTS}
                shortcutsEnabled={true}
                shortcutStatuses={DEFAULT_STATUSES}
                onUpdateShortcut={async () => ({ success: true })}
                onResetShortcut={async () => {}}
                onToggleShortcutsEnabled={() => {}}
                isLightMode={isLightMode}
              />
            )}

            {!shellOnly && section === "appearance" && (
              <AppearanceTab
                optTheme="dark"
                onChangeTheme={() => {}}
                notchShape="notch"
                onChangeNotchShape={() => {}}
                islandTopOffset={10}
                onChangeIslandTopOffset={() => {}}
                optPosition="top"
                onChangePosition={() => {}}
                targetMonitor="primary"
                onChangeTargetMonitor={() => {}}
                showPositionSetting={true}
                isLightMode={isLightMode}
                optLanguage="en"
                optFontSize="default"
                onChangeFontSize={() => {}}
                optIdleSize="default"
                onChangeIdleSize={() => {}}
                optTabSize="default"
                onChangeTabSize={() => {}}
                optEars={true}
                onToggleEars={() => {}}
                optOpacity={1.0}
                onChangeOpacity={() => {}}
                optBlur={0}
                onChangeBlur={() => {}}
                optIdleColorEnabled={false}
                onChangeIdleColorEnabled={() => {}}
                optIdleColor="#0f172a"
                onChangeIdleColor={() => {}}
                optIdleTextColorEnabled={false}
                onChangeIdleTextColorEnabled={() => {}}
                optIdleTextColor="#ffffff"
                onChangeIdleTextColor={() => {}}
                optAnimSpeed="snappy"
                onChangeAnimSpeed={() => {}}
              />
            )}

            {!shellOnly && section === "notifications" && (
              <div className="flex flex-col gap-5 w-full">
                <div className="flex flex-col gap-2">
                  <span className="px-1 text-[11px] font-semibold uppercase tracking-[0.06em] text-zinc-500">
                    Notification Banner & Sound
                  </span>
                  <div className="w-full rounded-[18px] p-3 flex flex-col gap-0.5 bg-[#121318] border border-white/[0.07] shadow-[0_4px_20px_rgba(0,0,0,0.28)]">
                    <SettingRow
                      isLightMode={isLightMode}
                      icon={<Clock size={18} />}
                      iconBgClass="bg-[#2e161c]"
                      iconColorClass="text-[#ff375f]"
                      title={t("settings_notif_duration")}
                      subtitle={t("settings_notif_duration_desc")}
                      control={
                        <IosSegmentedControl
                          value={5}
                          onChange={() => {}}
                          options={[
                            { value: 3, label: "3s" },
                            { value: 5, label: "5s" },
                            { value: 7, label: "7s" },
                          ]}
                        />
                      }
                    />
                    <SettingRow
                      isLightMode={isLightMode}
                      icon={<Volume2 size={18} />}
                      iconBgClass="bg-[#26182e]"
                      iconColorClass="text-[#af52de]"
                      title={t("settings_notif_sound")}
                      subtitle={t("settings_notif_sound_desc")}
                      control={<NotifSoundPicker value="glass" onChange={() => {}} />}
                    />
                    <WindowsBannerRow isLightMode={isLightMode} />
                    <SettingRow
                      isLightMode={isLightMode}
                      icon={<Send size={18} />}
                      iconBgClass="bg-[#241c30]"
                      iconColorClass="text-[#bf5af2]"
                      title={t("settings_adv_test_notif")}
                      subtitle={t("settings_adv_test_notif_desc")}
                      control={
                        <button
                          type="button"
                          className="px-3.5 py-1.5 rounded-full text-[12px] font-medium bg-white/[0.08] text-white"
                        >
                          {t("settings_adv_test_notif_btn")}
                        </button>
                      }
                    />
                  </div>
                </div>
                <div className="flex flex-col gap-2">
                  <span className="px-1 text-[11px] font-semibold uppercase tracking-[0.06em] text-zinc-500">
                    Smart Modules & Monitors
                  </span>
                  <ModulesTab
                    optVolume={true}
                    onToggleVolume={() => {}}
                    optClipboard={true}
                    onToggleClipboard={() => {}}
                    optOcr={true}
                    onToggleOcr={() => {}}
                    optMedia={true}
                    onToggleMedia={() => {}}
                    optSoundFx={true}
                    onToggleSoundFx={() => {}}
                    isLightMode={isLightMode}
                  />
                </div>
              </div>
            )}

            {!shellOnly && section === "shortcuts" && (
              <KeyboardShortcutsCard
                shortcuts={DEFAULT_SHORTCUTS}
                shortcutsEnabled={true}
                shortcutStatuses={DEFAULT_STATUSES}
                onUpdateShortcut={async () => ({ success: true })}
                onResetShortcut={async () => {}}
                onToggleShortcutsEnabled={() => {}}
                isLightMode={isLightMode}
              />
            )}

            {!shellOnly && section === "tabs" && (
              <TabsManagerView
                prefs={DEFAULT_TABS_PREFERENCES}
                onChangePrefs={() => {}}
                optLanguage="en"
                isLightMode={isLightMode}
              />
            )}

            {!shellOnly && section === "idle" && (
              <IdleTab
                layout={DEFAULT_IDLE_LAYOUT}
                onChangeLayout={() => {}}
                runtimeData={{
                  battery: { percent: 85, is_charging: false },
                  time: new Date(2026, 2, 25, 9, 41, 0),
                  dateDisplay: "Wed, Mar 25",
                  fullDateTitle: "Wednesday, March 25, 2026",
                  weather: { temp: "28°C", code: 1, locationName: "Jakarta" },
                  networkPing: 18,
                  pendingTodosCount: 2,
                  stashedFilesCount: 2,
                  unreadNotifCount: 3,
                  fps: 60,
                  cpuUsage: 14,
                  ramUsage: 48,
                  ramUsedGb: 7.6,
                  ramTotalGb: 16,
                  netDownMbps: 12.4,
                  netUpMbps: 3.2,
                  focusMode: "Normal",
                  optLanguage: "en",
                  isLightMode,
                } satisfies IdleRuntimeData}
              />
            )}

            {!shellOnly && section === "navbar" && (
              <NavbarSettingsTab
                isLightMode={isLightMode}
                optLanguage="en"
              />
            )}

            {!shellOnly && section === "standby" && (
              <StandbyTab
                isLightMode={isLightMode}
                optLanguage="en"
              />
            )}

            {!shellOnly && section === "widgets" && (
              <DesktopWidgetsTab
                isLightMode={isLightMode}
                optLanguage="en"
              />
            )}

            {!shellOnly && section === "about" && (
              <AboutView
                appVersion="5.2.1"
                isLightMode={isLightMode}
                optLanguage="en"
              />
            )}

            {!shellOnly && section === "support" && (
              <SupportView
                isLightMode={isLightMode}
                optLanguage="en"
              />
            )}

            {!shellOnly && section === "system" && (
              <AdvancedTab
                currentAppVersion="5.2.1"
                updateStatus="idle"
                updateInfo={null}
                downloadProgress={0}
                onCheckUpdate={() => {}}
                onInstallUpdate={() => {}}
                clearTempStatus="idle"
                clearedResult={null}
                onClearTempFiles={() => {}}
                onTestNotification={() => {}}
                onClose={() => {}}
                isLightMode={isLightMode}
              />
            )}
          </div>
        </main>
      </div>
    </div>
  );
};

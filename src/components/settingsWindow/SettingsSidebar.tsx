import React, { useEffect, useRef } from "react";
import { motion, useReducedMotion } from "framer-motion";
import { MagnifyingGlass } from "@phosphor-icons/react/MagnifyingGlass";
import { X } from "@phosphor-icons/react/X";
import { Language } from "../../services/i18n";
import { Tooltip } from "../ui/Tooltip";
import {
  TactileAboutIcon,
  TactileAppearanceIcon,
  TactileGeneralIcon,
  TactileIconWell,
  TactileIconTone,
  TactileIdleIcon,
  TactileNotificationsIcon,
  TactileShortcutsIcon,
  TactileStandbyIcon,
  TactileSupportIcon,
  TactileSystemIcon,
  TactileTabsIcon,
  TactileTaskbarIcon,
  TactileWidgetsIcon,
} from "./SettingsTactileIcons";

export type SettingsWindowSection =
  | "about"
  | "tabs"
  | "general"
  | "appearance"
  | "navbar"
  | "widgets"
  | "idle"
  | "standby"
  | "notifications"
  | "shortcuts"
  | "system"
  | "support";

type SidebarGroupId = "island" | "taskbar" | "preferences" | "info";

interface SettingsSidebarProps {
  activeSection: SettingsWindowSection;
  onSelectSection: (section: SettingsWindowSection) => void;
  searchQuery: string;
  onSearchChange: (q: string) => void;
  optLanguage: Language;
  isLightMode: boolean;
  appVersion: string;
  hasUpdate?: boolean;
  updateVersion?: string;
  isTaskbarProLocked?: boolean;
  isCollapsed?: boolean;
  onToggleCollapse?: () => void;
}

interface SidebarItemMeta {
  id: SettingsWindowSection;
  group: SidebarGroupId;
  labelId: string;
  labelEn: string;
  subId: string;
  subEn: string;
  icon: React.ReactNode;
  tone: TactileIconTone;
}

const PRO_SECTION_IDS = new Set<SettingsWindowSection>(["navbar", "standby", "widgets"]);

const SIDEBAR_GROUPS: { id: SidebarGroupId; titleId: string; titleEn: string }[] = [
  { id: "info", titleId: "Informasi", titleEn: "Information" },
  { id: "island", titleId: "Notch & Island", titleEn: "Notch & Island" },
  { id: "taskbar", titleId: "Taskbar & Dock", titleEn: "Taskbar & Dock" },
  { id: "preferences", titleId: "Sistem & Preferensi", titleEn: "System & Preferences" },
];

export const SIDEBAR_SECTIONS: SidebarItemMeta[] = [
  {
    id: "about",
    group: "info",
    labelId: "Tentang & Berita",
    labelEn: "About & News",
    subId: "Info app, pembuat & berita",
    subEn: "App info, author & news",
    icon: <TactileAboutIcon size={17} />,
    tone: "teal",
  },
  {
    id: "support",
    group: "info",
    labelId: "Dukungan (Support)",
    labelEn: "Support & Donate",
    subId: "Saweria, SociaBuzz & QRIS",
    subEn: "Saweria, SociaBuzz & QRIS",
    icon: <TactileSupportIcon size={17} />,
    tone: "amber",
  },
  {
    id: "tabs",
    group: "island",
    labelId: "Tab & Navigasi",
    labelEn: "Tabs & Navigation",
    subId: "Urutan & visibilitas tab",
    subEn: "Reorder & toggle tabs",
    icon: <TactileTabsIcon size={17} />,
    tone: "cobalt",
  },
  {
    id: "appearance",
    group: "island",
    labelId: "Tampilan & Gaya",
    labelEn: "Appearance & Style",
    subId: "Bentuk, tema & ukuran",
    subEn: "Shape, theme & sizing",
    icon: <TactileAppearanceIcon size={17} />,
    tone: "cobalt",
  },
  {
    id: "idle",
    group: "island",
    labelId: "Layar Diam (Idle)",
    labelEn: "Idle Bar Layout",
    subId: "Widget kiri, tengah, kanan",
    subEn: "Left, center & right slots",
    icon: <TactileIdleIcon size={17} />,
    tone: "amber",
  },
  {
    id: "standby",
    group: "island",
    labelId: "StandBy",
    labelEn: "StandBy",
    subId: "Jam meja & layar idle penuh",
    subEn: "Desk display & idle screensaver",
    icon: <TactileStandbyIcon size={17} />,
    tone: "amber",
  },
  {
    id: "navbar",
    group: "taskbar",
    labelId: "Taskbar",
    labelEn: "Taskbar",
    subId: "Bentuk dock, modul & perilaku",
    subEn: "Dock shape, modules & behavior",
    icon: <TactileTaskbarIcon size={17} />,
    tone: "cobalt",
  },
  {
    id: "widgets",
    group: "taskbar",
    labelId: "Widget Desktop",
    labelEn: "Desktop Widgets",
    subId: "34 widget desktop & 18 tema",
    subEn: "34 desktop widgets & 18 themes",
    icon: <TactileWidgetsIcon size={17} />,
    tone: "teal",
  },
  {
    id: "general",
    group: "preferences",
    labelId: "Umum & Perilaku",
    labelEn: "General & Behavior",
    subId: "Bahasa, startup & respon",
    subEn: "Language, startup & delay",
    icon: <TactileGeneralIcon size={17} />,
    tone: "neutral",
  },
  {
    id: "notifications",
    group: "preferences",
    labelId: "Notifikasi & Modul",
    labelEn: "Notifications & Modules",
    subId: "Suara, durasi & listener",
    subEn: "Sounds, duration & modules",
    icon: <TactileNotificationsIcon size={17} />,
    tone: "amber",
  },
  {
    id: "shortcuts",
    group: "preferences",
    labelId: "Pintasan Keyboard",
    labelEn: "Keyboard Shortcuts",
    subId: "Hotkey global cepat",
    subEn: "Global quick hotkeys",
    icon: <TactileShortcutsIcon size={17} />,
    tone: "teal",
  },
  {
    id: "system",
    group: "preferences",
    labelId: "Sistem",
    labelEn: "System",
    subId: "Update, cache & reset",
    subEn: "Updates, cache & reset",
    icon: <TactileSystemIcon size={17} />,
    tone: "teal",
  },
];

export const SettingsSidebar: React.FC<SettingsSidebarProps> = ({
  activeSection,
  onSelectSection,
  searchQuery,
  onSearchChange,
  optLanguage,
  isLightMode,
  appVersion,
  hasUpdate = false,
  updateVersion,
  isTaskbarProLocked = false,
  isCollapsed = false,
  onToggleCollapse,
}) => {
  const isId = optLanguage === "id";
  const prefersReducedMotion = useReducedMotion();
  const searchInputRef = useRef<HTMLInputElement>(null);
  const pendingSearchFocusRef = useRef(false);

  useEffect(() => {
    if (!isCollapsed && pendingSearchFocusRef.current) {
      pendingSearchFocusRef.current = false;
      const frame = window.requestAnimationFrame(() => {
        searchInputRef.current?.focus();
      });
      return () => window.cancelAnimationFrame(frame);
    }
  }, [isCollapsed]);

  const focusRing =
    "focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6]";

  const railTransition = prefersReducedMotion
    ? { duration: 0 }
    : { type: "spring" as const, stiffness: 460, damping: 34 };

  const renderCollapsedItem = (item: SidebarItemMeta) => {
    const isActive = activeSection === item.id && !searchQuery.trim();
    const showUpdateDot = item.id === "system" && hasUpdate;
    const showProBadge = PRO_SECTION_IDS.has(item.id) && isTaskbarProLocked;
    const label = isId ? item.labelId : item.labelEn;

    const tooltipContent = (
      <div className="flex flex-col gap-0.5 text-left py-0.5 px-0.5 whitespace-normal max-w-[210px]">
        <div className="flex items-center gap-1.5 font-semibold text-[12px]">
          <span className={isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]"}>
            {label}
          </span>
          {showProBadge && (
            <span
              className={`text-[9.5px] font-bold px-1.5 py-0.5 rounded-[5px] shrink-0 ${
                isLightMode
                  ? "bg-[#EBF2FE] text-[#1D4ED8]"
                  : "bg-[#1A2740] text-[#93C5FD]"
              }`}
            >
              PRO
            </span>
          )}
          {showUpdateDot && (
            <span className="text-[9.5px] font-semibold px-1.5 py-0.5 rounded-[5px] bg-[#ffd60a] text-[#14171F] shrink-0">
              Update
            </span>
          )}
        </div>
        <span
          className={`text-[10.5px] leading-tight font-normal ${
            isLightMode ? "text-[#50586A]" : "text-[#9CA3B4]"
          }`}
        >
          {showUpdateDot && updateVersion
            ? isId
              ? `Update v${updateVersion} tersedia`
              : `Update v${updateVersion} available`
            : isId
            ? item.subId
            : item.subEn}
        </span>
      </div>
    );

    return (
      <Tooltip
        key={item.id}
        side="right"
        delay={80}
        isLightMode={isLightMode}
        wrapperClassName="w-full"
        content={tooltipContent}
      >
        <button
          type="button"
          aria-label={label}
          aria-current={isActive ? "page" : undefined}
          onClick={() => {
            onSearchChange("");
            onSelectSection(item.id);
          }}
          className={`relative w-full flex items-center justify-center py-1 rounded-[10px] border transition-colors active:scale-[0.97] cursor-pointer ${focusRing} ${
            isActive
              ? isLightMode
                ? "bg-white border-black/[0.1] shadow-[0_1px_2px_rgba(15,23,42,0.07)]"
                : "bg-[#1C202B] border-white/[0.1] shadow-[inset_0_1px_0_rgba(255,255,255,0.06)]"
              : isLightMode
              ? "border-transparent hover:bg-black/[0.045]"
              : "border-transparent hover:bg-white/[0.045]"
          }`}
        >
          {isActive && (
            <motion.span
              layoutId="settings-sidebar-active-rail"
              transition={railTransition}
              aria-hidden="true"
              className={`absolute left-0.5 top-2 bottom-2 w-[3px] rounded-full ${
                isLightMode ? "bg-[#1D64E0]" : "bg-[#3B82F6]"
              }`}
            />
          )}
          <TactileIconWell isLightMode={isLightMode} isActive={isActive} tone={item.tone} size="sm">
            {item.icon}
            {showUpdateDot && (
              <span
                aria-hidden="true"
                className={`absolute -top-0.5 -right-0.5 w-2.5 h-2.5 rounded-full bg-[#ffd60a] ring-2 ${
                  isActive
                    ? isLightMode
                      ? "ring-white"
                      : "ring-[#1C202B]"
                    : isLightMode
                    ? "ring-[#ECEEF2]"
                    : "ring-[#12141A]"
                }`}
              />
            )}
          </TactileIconWell>
        </button>
      </Tooltip>
    );
  };

  return (
    <aside
      className={`shrink-0 h-full flex flex-col justify-between gap-2.5 border-r select-none transition-[width,padding] duration-200 ease-out ${
        isCollapsed ? "w-[60px] px-2 pb-2.5 pt-2.5" : "w-[236px] px-2.5 pb-2.5 pt-2.5"
      } ${
        isLightMode
          ? "bg-[#ECEEF2] border-black/[0.08]"
          : "bg-[#12141A] border-white/[0.08]"
      }`}
    >
      <div className="flex flex-col gap-3 flex-1 min-h-0">
        {/* Search Bar */}
        {isCollapsed ? (
          <div className="flex flex-col items-center w-full shrink-0">
            <Tooltip
              side="right"
              delay={120}
              allowFlip
              isLightMode={isLightMode}
              wrapperClassName="w-full"
              content={isId ? "Cari pengaturan" : "Search settings"}
            >
              <button
                type="button"
                aria-label={isId ? "Cari pengaturan" : "Search settings"}
                onClick={() => {
                  pendingSearchFocusRef.current = true;
                  onToggleCollapse?.();
                }}
                className={`w-full h-8 rounded-[9px] border flex items-center justify-center transition-colors active:scale-[0.97] cursor-pointer ${focusRing} ${
                  isLightMode
                    ? "bg-[#E6E9F0] border-black/[0.08] hover:bg-[#DCE0E9]"
                    : "bg-[#1B1E26] border-white/[0.08] hover:bg-[#232733]"
                } ${
                  searchQuery
                    ? isLightMode
                      ? "text-[#1D4ED8]"
                      : "text-[#60A5FA]"
                    : isLightMode
                    ? "text-[#4A5264] hover:text-[#14171F]"
                    : "text-[#9CA3B4] hover:text-[#F3F4F8]"
                }`}
              >
                <MagnifyingGlass size={16} weight="fill" aria-hidden="true" />
              </button>
            </Tooltip>
          </div>
        ) : (
          <div
            className={`flex items-center gap-2 px-2.5 py-1.5 rounded-[10px] border transition-colors shrink-0 ${
              isLightMode
                ? "bg-white border-black/[0.1] shadow-[inset_0_1px_2px_rgba(15,23,42,0.05)] focus-within:border-[#1D64E0]"
                : "bg-[#0D0E13] border-white/[0.09] shadow-[inset_0_1px_2px_rgba(0,0,0,0.4)] focus-within:border-[#3B82F6]"
            }`}
          >
            <MagnifyingGlass
              size={15}
              weight="fill"
              aria-hidden="true"
              className={isLightMode ? "text-[#50586A] shrink-0" : "text-[#9CA3B4] shrink-0"}
            />
            <input
              ref={searchInputRef}
              type="text"
              aria-label={isId ? "Cari pengaturan" : "Search settings"}
              value={searchQuery}
              onChange={(e) => onSearchChange(e.target.value)}
              onKeyDown={(e) => {
                if (e.key === "Escape" && searchQuery) {
                  e.stopPropagation();
                  onSearchChange("");
                }
              }}
              placeholder={isId ? "Cari pengaturan..." : "Search settings..."}
              className={`w-full bg-transparent text-[12.5px] focus:outline-none ${
                isLightMode
                  ? "text-[#14171F] placeholder-[#6B7280]"
                  : "text-[#F3F4F8] placeholder-[#8A92A6]"
              }`}
            />
            {searchQuery && (
              <button
                type="button"
                aria-label={isId ? "Hapus pencarian" : "Clear search"}
                onClick={() => onSearchChange("")}
                className={`rounded-[6px] p-0.5 cursor-pointer transition-colors ${focusRing} ${
                  isLightMode
                    ? "text-[#50586A] hover:text-[#14171F] hover:bg-black/[0.06]"
                    : "text-[#9CA3B4] hover:text-[#F3F4F8] hover:bg-white/[0.08]"
                }`}
              >
                <X size={12} aria-hidden="true" />
              </button>
            )}
          </div>
        )}

        {/* Grouped Navigation Items */}
        <nav
          aria-label={isId ? "Navigasi pengaturan" : "Settings navigation"}
          className="flex flex-col gap-3.5 flex-1 overflow-y-auto min-h-0 no-scrollbar pr-0.5"
        >
          {isCollapsed ? (
            <div className="flex flex-col gap-1 w-full">
              {SIDEBAR_SECTIONS.map(renderCollapsedItem)}
            </div>
          ) : (
            SIDEBAR_GROUPS.map((group) => {
              const items = SIDEBAR_SECTIONS.filter((item) => item.group === group.id);
              return (
                <div key={group.id} className="flex flex-col gap-1 w-full">
                  <span
                    className={`px-2.5 text-[11px] font-medium select-none ${
                      isLightMode ? "text-[#50586A]" : "text-[#9CA3B4]"
                    }`}
                  >
                    {isId ? group.titleId : group.titleEn}
                  </span>
                  <div className="flex flex-col gap-0.5">
                    {items.map((item) => {
                      const isActive = activeSection === item.id && !searchQuery.trim();
                      const showUpdateDot = item.id === "system" && hasUpdate;
                      const showProBadge = PRO_SECTION_IDS.has(item.id) && isTaskbarProLocked;

                      return (
                        <button
                          key={item.id}
                          type="button"
                          aria-current={isActive ? "page" : undefined}
                          onClick={() => {
                            onSearchChange("");
                            onSelectSection(item.id);
                          }}
                          className={`group relative w-full flex items-center gap-2.5 pl-3 pr-2.5 py-1.5 rounded-[10px] border text-left transition-colors active:scale-[0.985] cursor-pointer ${focusRing} ${
                            isActive
                              ? isLightMode
                                ? "bg-white text-[#14171F] border-black/[0.1] shadow-[0_1px_2px_rgba(15,23,42,0.07)]"
                                : "bg-[#1C202B] text-[#F3F4F8] border-white/[0.1] shadow-[inset_0_1px_0_rgba(255,255,255,0.06)]"
                              : isLightMode
                              ? "border-transparent text-[#2B3140] hover:bg-black/[0.045] hover:text-[#14171F]"
                              : "border-transparent text-[#D4D8E2] hover:bg-white/[0.045] hover:text-[#F3F4F8]"
                          }`}
                        >
                          {isActive && (
                            <motion.span
                              layoutId="settings-sidebar-active-rail"
                              transition={railTransition}
                              aria-hidden="true"
                              className={`absolute left-1 top-2 bottom-2 w-[3px] rounded-full ${
                                isLightMode ? "bg-[#1D64E0]" : "bg-[#3B82F6]"
                              }`}
                            />
                          )}
                          <TactileIconWell isLightMode={isLightMode} isActive={isActive} tone={item.tone} size="sm">
                            {item.icon}
                            {showUpdateDot && (
                              <span
                                aria-hidden="true"
                                className={`absolute -top-0.5 -right-0.5 w-2.5 h-2.5 rounded-full bg-[#ffd60a] ring-2 ${
                                  isActive
                                    ? isLightMode
                                      ? "ring-white"
                                      : "ring-[#1C202B]"
                                    : isLightMode
                                    ? "ring-[#ECEEF2]"
                                    : "ring-[#12141A]"
                                }`}
                              />
                            )}
                          </TactileIconWell>
                          <span
                            className={`text-[12.5px] leading-tight truncate flex-1 ${
                              isActive ? "font-semibold" : "font-medium"
                            }`}
                          >
                            {isId ? item.labelId : item.labelEn}
                          </span>
                          {showProBadge && (
                            <span
                              className={`text-[9.5px] font-bold px-1.5 py-0.5 rounded-[5px] shrink-0 tracking-wide ${
                                isLightMode
                                  ? "bg-[#EBF2FE] text-[#1D4ED8]"
                                  : "bg-[#1A2740] text-[#93C5FD]"
                              }`}
                            >
                              PRO
                            </span>
                          )}
                          {showUpdateDot && (
                            <span
                              className={`text-[10px] font-semibold px-1.5 py-0.5 rounded-[6px] shrink-0 ${
                                isLightMode
                                  ? "bg-[#FEF3C7] text-[#92400E]"
                                  : "bg-[#332A12] text-[#FCD34D]"
                              }`}
                            >
                              {updateVersion ? `v${updateVersion}` : "Update"}
                            </span>
                          )}
                        </button>
                      );
                    })}
                  </div>
                </div>
              );
            })
          )}
        </nav>
      </div>

      {/* Footer Identity Plate */}
      {isCollapsed ? (
        <Tooltip
          side="right"
          delay={120}
          allowFlip
          isLightMode={isLightMode}
          wrapperClassName="w-full shrink-0"
          content={
            <div className="flex flex-col gap-0.5 text-left py-0.5 px-0.5 whitespace-normal">
              <span className={`text-[11.5px] font-semibold ${isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]"}`}>
                Gili Island v{appVersion}
              </span>
              {hasUpdate && (
                <span className={`text-[10px] font-medium ${isLightMode ? "text-[#92400E]" : "text-[#FCD34D]"}`}>
                  {updateVersion
                    ? isId
                      ? `Update v${updateVersion} tersedia`
                      : `Update v${updateVersion} available`
                    : isId
                    ? "Pembaruan tersedia"
                    : "Update available"}
                </span>
              )}
            </div>
          }
        >
          <button
            type="button"
            aria-label={`Gili Island v${appVersion}`}
            onClick={() => {
              onSearchChange("");
              onSelectSection(hasUpdate ? "system" : "about");
            }}
            className={`w-full flex items-center justify-center p-2 rounded-[11px] border transition-colors active:scale-[0.97] cursor-pointer ${focusRing} ${
              isLightMode
                ? "bg-white border-black/[0.08] hover:border-black/[0.15]"
                : "bg-[#171921] border-white/[0.08] hover:border-white/[0.15]"
            }`}
          >
            <img
              src="/logo/LOGO-GILI.png"
              alt=""
              width={26}
              height={26}
              draggable={false}
              className="w-[26px] h-[26px] rounded-[7px] object-contain shrink-0"
            />
          </button>
        </Tooltip>
      ) : (
        <button
          type="button"
          onClick={() => {
            onSearchChange("");
            onSelectSection(hasUpdate ? "system" : "about");
          }}
          className={`w-full flex items-center justify-between px-2.5 py-2 rounded-[11px] border text-left transition-colors active:scale-[0.985] shrink-0 cursor-pointer ${focusRing} ${
            isLightMode
              ? "bg-white border-black/[0.08] hover:border-black/[0.15] shadow-[inset_0_1px_0_rgba(255,255,255,0.9)]"
              : "bg-[#171921] border-white/[0.08] hover:border-white/[0.15] shadow-[inset_0_1px_0_rgba(255,255,255,0.05)]"
          }`}
        >
          <div className="flex items-center gap-2.5 min-w-0">
            <img
              src="/logo/LOGO-GILI.png"
              alt="Gili"
              width={28}
              height={28}
              draggable={false}
              className="w-7 h-7 rounded-[7px] object-contain shrink-0"
            />
            <div className="flex flex-col min-w-0">
              <span
                className={`text-[12px] font-semibold leading-tight truncate ${
                  isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]"
                }`}
              >
                Gili Island
              </span>
              <span
                className={`text-[10.5px] leading-tight ${
                  isLightMode ? "text-[#50586A]" : "text-[#9CA3B4]"
                }`}
              >
                v{appVersion}
              </span>
            </div>
          </div>
          {hasUpdate && (
            <span
              className={`text-[10px] font-semibold px-1.5 py-0.5 rounded-[6px] shrink-0 ${
                isLightMode
                  ? "bg-[#FEF3C7] text-[#92400E]"
                  : "bg-[#332A12] text-[#FCD34D]"
              }`}
            >
              {updateVersion ? `v${updateVersion}` : "Update"}
            </span>
          )}
        </button>
      )}
    </aside>
  );
};

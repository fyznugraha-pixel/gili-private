import React, { useState } from "react";
import { Search } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import type { NavbarSearchButtonStyle, NavbarStartIconStyle } from "../../../types/navbar";
import { StartButtonGlyphSvg } from "../../settingsWindow/navbar/StartIconStylePicker";
import { Tooltip } from "../../ui/Tooltip";
import {
  useTaskbarLang,
  tx,
  getNavbarTooltipSide,
  type DockPosition,
} from "../../../services/taskbarI18n";

interface StartSearchGroupProps {
  iconSize?: number;
  appIconSize?: number;
  baseGapPx?: number;
  accentColor?: string;
  isVertical?: boolean;
  position?: DockPosition;
  showStart?: boolean;
  showSearch?: boolean;
  startIconStyle?: NavbarStartIconStyle;
  searchButtonStyle?: NavbarSearchButtonStyle;
  isLightSurface?: boolean;
  onStartClick?: () => void;
  onSearchClick?: () => void;
}

export const StartSearchGroup: React.FC<StartSearchGroupProps> = ({
  iconSize = 40,
  appIconSize,
  baseGapPx = 2,
  accentColor = "#3882F6",
  isVertical = false,
  position = "bottom",
  showStart = true,
  showSearch = true,
  startIconStyle = "windows11",
  searchButtonStyle = "icon",
  isLightSurface = false,
  onStartClick,
  onSearchClick,
}) => {
  const startGlyphSize = Math.round(
    Math.max(16, Math.min(Math.max(16, iconSize - 8), (appIconSize ?? iconSize) * 0.78))
  );
  const lang = useTaskbarLang();
  const tooltipSide = getNavbarTooltipSide(position);
  const startLabel = tx(lang, "Start", "Mulai");
  const searchLabel = tx(lang, "Search", "Cari");
  const [isStartHovered, setIsStartHovered] = useState(false);
  const [isSearchHovered, setIsSearchHovered] = useState(false);

  const hoverTransform =
    position === "top"
      ? "translate3d(0, 2px, 0) scale(1.07)"
      : position === "left"
      ? "translate3d(2px, 0, 0) scale(1.07)"
      : position === "right"
      ? "translate3d(-2px, 0, 0) scale(1.07)"
      : "translate3d(0, -2px, 0) scale(1.07)";

  const handleStart = async () => {
    if (onStartClick) {
      onStartClick();
      return;
    }
    try {
      await invoke("trigger_start_menu");
    } catch {}
  };

  const handleSearch = async () => {
    if (onSearchClick) {
      onSearchClick();
      return;
    }
    try {
      await invoke("trigger_windows_search");
    } catch {}
  };

  const btnStyle: React.CSSProperties = {
    width: `${iconSize}px`,
    height: `${iconSize}px`,
    transition:
      "transform 260ms cubic-bezier(0.22, 1, 0.36, 1), background-color 180ms ease, color 180ms ease",
  };

  return (
    <div
      style={{ gap: `${Math.max(2, baseGapPx)}px` }}
      className={`flex ${
        isVertical ? "flex-col w-full min-w-0 max-w-full" : "flex-row"
      } items-center shrink-0`}
    >
      {showStart && (
      <Tooltip side={tooltipSide} delay={150} content={startLabel}>
        <button
          type="button"
          data-flyout-trigger="start"
          onClick={handleStart}
          onMouseEnter={() => setIsStartHovered(true)}
          onMouseLeave={() => setIsStartHovered(false)}
          aria-label={startLabel}
          style={{
            ...btnStyle,
            transform: isStartHovered ? hoverTransform : undefined,
          }}
          className="rounded-[12px] bg-transparent hover:bg-white/[0.09] flex items-center justify-center p-0 cursor-pointer shrink-0 active:scale-95"
        >
          <StartButtonGlyphSvg
            style={startIconStyle}
            accentColor={accentColor}
            isLightMode={isLightSurface}
            size={startGlyphSize}
          />
        </button>
      </Tooltip>
      )}

      {showSearch && (
      <Tooltip side={tooltipSide} delay={150} content={searchLabel}>
        <button
          type="button"
          data-flyout-trigger="search"
          onClick={handleSearch}
          onMouseEnter={() => setIsSearchHovered(true)}
          onMouseLeave={() => setIsSearchHovered(false)}
          aria-label={searchLabel}
          style={{
            ...btnStyle,
            width:
              !isVertical && searchButtonStyle === "spotlight"
                ? "164px"
                : !isVertical && searchButtonStyle === "pill"
                ? "136px"
                : `${iconSize}px`,
            borderColor: searchButtonStyle === "circle" ? accentColor : undefined,
            transform: isSearchHovered ? hoverTransform : undefined,
          }}
          className={`${
            !isVertical && (searchButtonStyle === "pill" || searchButtonStyle === "spotlight")
              ? `rounded-full px-3 justify-between border ${
                  isLightSurface
                    ? "bg-black/[0.06] hover:bg-black/[0.10] border-black/[0.10] text-slate-700"
                    : "bg-white/[0.08] hover:bg-white/[0.13] border-white/[0.12] text-white/80"
                }`
              : searchButtonStyle === "circle"
              ? `rounded-full justify-center border ${
                  isLightSurface
                    ? "bg-black/[0.05] hover:bg-black/[0.09] text-slate-800"
                    : "bg-white/[0.08] hover:bg-white/[0.13] text-white/90"
                }`
              : `rounded-[12px] bg-transparent justify-center ${
                  isLightSurface
                    ? "hover:bg-black/[0.08] text-slate-700 hover:text-slate-950"
                    : "hover:bg-white/[0.09] text-white/65 hover:text-white"
                }`
          } flex items-center p-0 cursor-pointer shrink-0 active:scale-95`}
        >
          {!isVertical && (searchButtonStyle === "pill" || searchButtonStyle === "spotlight") ? (
            <>
              <span className="flex items-center gap-2 min-w-0">
                <Search size={14} strokeWidth={1.9} className="shrink-0" />
                <span className="text-[12px] font-medium truncate opacity-75">
                  {searchButtonStyle === "pill" ? `${searchLabel}...` : searchLabel}
                </span>
              </span>
              {searchButtonStyle === "spotlight" && (
                <span
                  className={`px-1.5 py-0.5 rounded-[5px] text-[9.5px] font-semibold border shrink-0 ${
                    isLightSurface
                      ? "bg-black/[0.05] border-black/[0.08] text-slate-600"
                      : "bg-white/[0.08] border-white/[0.10] text-white/65"
                  }`}
                >
                  Win+S
                </span>
              )}
            </>
          ) : (
            <Search size={searchButtonStyle === "circle" ? 15 : 17} strokeWidth={1.85} />
          )}
        </button>
      </Tooltip>
      )}
    </div>
  );
};

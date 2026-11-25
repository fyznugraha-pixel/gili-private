import React from "react";
import { Clock, CloudSun, LayoutGrid, Moon, Music, Settings, Sun, X } from "lucide-react";
import { Language } from "../../services/i18n";
import { StandbyLaunchContext, StandbyScreen } from "../../services/standbyService";
import { StandbyPalette } from "./standbyTheme";

const SCREENS: StandbyScreen[] = ["widgets", "clock", "media", "weather"];

interface StandbyHudChromeProps {
  language: Language;
  palette: StandbyPalette;
  activeScreen: StandbyScreen;
  launchContext: StandbyLaunchContext;
  nightActive: boolean;
  deepEcoActive: boolean;
  hudVisible: boolean;
  hudPhaseHidden: boolean;
  onSelectScreen: (screen: StandbyScreen) => void;
  onToggleNight: () => void;
  onOpenSettings: () => void;
  onDismiss: () => void;
}

export const StandbyHudChrome: React.FC<StandbyHudChromeProps> = ({
  language,
  palette,
  activeScreen,
  launchContext,
  nightActive,
  deepEcoActive,
  hudVisible,
  hudPhaseHidden,
  onSelectScreen,
  onToggleNight,
  onOpenSettings,
  onDismiss,
}) => {
  const isId = language === "id";
  const topHudVisible = !hudPhaseHidden && (launchContext.close_on_activity || hudVisible);
  const bottomHudVisible = !hudPhaseHidden && hudVisible && !launchContext.close_on_activity;

  const makeHudSurfaceStyle = (visible: boolean): React.CSSProperties => ({
    backgroundColor: palette.hudBg,
    borderColor: palette.cardBorder,
    backdropFilter:
      !palette.night && !deepEcoActive && visible ? "blur(26px) saturate(180%)" : "none",
    boxShadow:
      !palette.night && visible
        ? "0 14px 34px rgba(0,0,0,0.42), inset 0 1px 0 rgba(255,255,255,0.16)"
        : "none",
  });

  const topHudSurfaceStyle = makeHudSurfaceStyle(topHudVisible);
  const bottomHudSurfaceStyle = makeHudSurfaceStyle(bottomHudVisible);

  return (
    <>
      <header
        className={`absolute inset-x-0 top-0 z-30 flex items-center justify-between px-6 pt-5 transition-all duration-300 ${
          hudPhaseHidden
            ? "opacity-0 -translate-y-2 pointer-events-none"
            : launchContext.close_on_activity
            ? "opacity-90 pointer-events-none"
            : hudVisible
            ? "opacity-100 translate-y-0"
            : "opacity-0 pointer-events-none"
        }`}
      >
        <div
          className="px-3.5 py-1.5 rounded-full border text-[12px] font-semibold flex items-center gap-2"
          style={{ ...topHudSurfaceStyle, color: palette.textSecondary }}
        >
          <span
            className="w-2 h-2 rounded-full"
            style={{ backgroundColor: palette.night ? palette.textPrimary : "#30d158" }}
          />
          <span>
            {launchContext.close_on_activity
              ? deepEcoActive
                ? isId
                  ? "Screensaver Hemat Daya · Gerakkan mouse untuk keluar"
                  : "Screensaver Eco · Move mouse to exit"
                : isId
                ? "StandBy Idle · Gerakkan mouse untuk keluar"
                : "StandBy Idle · Move mouse to exit"
              : launchContext.trigger === "secondary_permanent"
              ? deepEcoActive
                ? isId
                  ? "Monitor Ke-2 · Mode Screensaver Hemat Daya"
                  : "2nd Display · Screensaver Eco Mode"
                : isId
                ? "Monitor Ke-2 · Always-On"
                : "2nd Display · Always-On"
              : deepEcoActive
              ? isId
                ? "StandBy · Mode Screensaver Hemat Daya · Tekan Esc"
                : "StandBy · Screensaver Eco Mode · Press Esc"
              : isId
              ? "StandBy · Tekan Esc untuk keluar"
              : "StandBy · Press Esc to exit"}
          </span>
        </div>

        {!launchContext.close_on_activity && (
          <nav
            aria-label={isId ? "Mode Layar StandBy" : "StandBy Screen Modes"}
            className="flex items-center gap-1 p-1 rounded-full border"
            style={topHudSurfaceStyle}
          >
            {(
              [
                { id: "widgets", icon: <LayoutGrid size={14} />, label: isId ? "Widget" : "Widgets" },
                { id: "clock", icon: <Clock size={14} />, label: isId ? "Jam" : "Clock" },
                { id: "media", icon: <Music size={14} />, label: "Media" },
                { id: "weather", icon: <CloudSun size={14} />, label: isId ? "Cuaca" : "Weather" },
              ] as const
            ).map((item) => {
              const active = activeScreen === item.id;
              return (
                <button
                  key={item.id}
                  type="button"
                  onClick={() => onSelectScreen(item.id)}
                  className="px-3.5 py-1.5 rounded-full text-[12px] font-semibold flex items-center gap-1.5 transition-all cursor-pointer focus-visible:outline focus-visible:outline-2 focus-visible:outline-[#0a84ff]"
                  style={{
                    backgroundColor: active
                      ? palette.night
                        ? palette.textPrimary
                        : "#ffffff"
                      : "transparent",
                    color: active ? "#000000" : palette.textSecondary,
                  }}
                >
                  {item.icon}
                  <span>{item.label}</span>
                </button>
              );
            })}
          </nav>
        )}

        {!launchContext.close_on_activity && (
          <div className="flex items-center gap-2">
            <button
              type="button"
              title={isId ? "Ubah Mode Malam" : "Toggle Night Mode"}
              aria-label={isId ? "Ubah Mode Malam" : "Toggle Night Mode"}
              onClick={onToggleNight}
              className="w-9 h-9 rounded-full border flex items-center justify-center cursor-pointer transition-transform hover:scale-105 focus-visible:outline focus-visible:outline-2 focus-visible:outline-[#0a84ff]"
              style={{ ...topHudSurfaceStyle, color: palette.textPrimary }}
            >
              {nightActive ? <Sun size={16} /> : <Moon size={16} />}
            </button>

            <button
              type="button"
              title={isId ? "Pengaturan StandBy" : "StandBy Settings"}
              aria-label={isId ? "Pengaturan StandBy" : "StandBy Settings"}
              onClick={onOpenSettings}
              className="w-9 h-9 rounded-full border flex items-center justify-center cursor-pointer transition-transform hover:scale-105 focus-visible:outline focus-visible:outline-2 focus-visible:outline-[#0a84ff]"
              style={{ ...topHudSurfaceStyle, color: palette.textPrimary }}
            >
              <Settings size={16} />
            </button>

            <button
              type="button"
              aria-label={isId ? "Tutup StandBy" : "Exit StandBy"}
              onClick={onDismiss}
              className="px-3.5 h-9 rounded-full border flex items-center gap-1.5 text-[12px] font-semibold cursor-pointer transition-transform hover:scale-105 focus-visible:outline focus-visible:outline-2 focus-visible:outline-[#0a84ff]"
              style={{ ...topHudSurfaceStyle, color: palette.textPrimary }}
            >
              <X size={15} />
              <span>{isId ? "Keluar" : "Exit"}</span>
            </button>
          </div>
        )}
      </header>

      <footer
        className={`absolute inset-x-0 bottom-0 z-30 flex items-center justify-center pb-5 pointer-events-none transition-all duration-300 ${
          hudPhaseHidden || !hudVisible || launchContext.close_on_activity
            ? "opacity-0 translate-y-2"
            : "opacity-100 translate-y-0"
        }`}
      >
        <div
          className={`px-3 py-1.5 rounded-full border flex items-center gap-2 ${
            hudPhaseHidden || !hudVisible || launchContext.close_on_activity
              ? "pointer-events-none"
              : "pointer-events-auto"
          }`}
          style={bottomHudSurfaceStyle}
        >
          {SCREENS.map((scr) => {
            const active = activeScreen === scr;
            const scrLabel =
              scr === "widgets"
                ? isId
                  ? "Widget"
                  : "Widgets"
                : scr === "clock"
                ? isId
                  ? "Jam"
                  : "Clock"
                : scr === "media"
                ? "Media"
                : isId
                ? "Cuaca"
                : "Weather";
            return (
              <button
                key={scr}
                type="button"
                aria-label={scrLabel}
                disabled={launchContext.close_on_activity}
                onClick={() => onSelectScreen(scr)}
                className={`h-1.5 rounded-full transition-all ${
                  launchContext.close_on_activity ? "cursor-default" : "cursor-pointer"
                } focus-visible:outline focus-visible:outline-2 focus-visible:outline-[#0a84ff]`}
                style={{
                  width: active ? 22 : 6,
                  backgroundColor: active ? palette.textPrimary : palette.textSecondary,
                  opacity: active ? 0.95 : 0.36,
                }}
              />
            );
          })}
        </div>
      </footer>
    </>
  );
};

import React, { useState, useRef } from "react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { useMinuteTick } from "../../utils/dateTime";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { dateLocale, getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosAnalogMiniClock } from "./iosFancyVisuals";
import { isUniformModuleSurface, useNavbarModuleAppearance } from "./navbarModuleThemeContext";

const ZONES = [
  { code: "JKT", name: "Jakarta", tz: "Asia/Jakarta" },
  { code: "TYO", name: "Tokyo", tz: "Asia/Tokyo" },
  { code: "LON", name: "London", tz: "Europe/London" },
  { code: "NYC", name: "New York", tz: "America/New_York" },
  { code: "SYD", name: "Sydney", tz: "Australia/Sydney" },
];

const WORLD_CLOCK_KEY = "gili_world_clock_idx_v1";

export const JamDuniaNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const locale = dateLocale(lang);
  const isLight = useNavbarIsLightSurface(config);
  const appearance = useNavbarModuleAppearance();
  const isFollowTaskbar = isUniformModuleSurface(appearance);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const now = useMinuteTick(15000);
  const [pairIdx, setPairIdx] = useState<number>(() => {
    const saved = Number(localStorage.getItem(WORLD_CLOCK_KEY));
    return Number.isInteger(saved) && saved >= 0 ? saved % ZONES.length : 0;
  });

  const handleSelectZone = (idx: number) => {
    setPairIdx(idx);
    try {
      localStorage.setItem(WORLD_CLOCK_KEY, String(idx));
    } catch {}
  };

  const fmt = (tz: string) => {
    try {
      return now
        .toLocaleTimeString(locale, {
          timeZone: tz,
          hour: "2-digit",
          minute: "2-digit",
          hour12: config?.clock24h === false,
        })
        .replace(".", ":");
    } catch {
      return "--:--";
    }
  };

  const z1 = ZONES[pairIdx % ZONES.length];
  const z2 = ZONES[(pairIdx + 1) % ZONES.length];
  const handleToggle = () => setIsOpen((v) => !v);
  const worldClockTitle = tx(lang, "World Clock", "Jam Dunia");

  const getClockParts = (tz: string) => {
    try {
      const parts = new Intl.DateTimeFormat("en-US", {
        timeZone: tz,
        hour: "numeric",
        minute: "numeric",
        hour12: false,
      }).formatToParts(now);
      const h = Number(parts.find((p) => p.type === "hour")?.value ?? now.getHours());
      const m = Number(parts.find((p) => p.type === "minute")?.value ?? now.getMinutes());
      return { hours: Number.isFinite(h) ? h : 0, minutes: Number.isFinite(m) ? m : 0 };
    } catch {
      return { hours: now.getHours(), minutes: now.getMinutes() };
    }
  };

  const z1Parts = getClockParts(z1.tz);

  return (
    <>
      <Tooltip
        content={`${worldClockTitle}: ${z1.name} ${fmt(z1.tz)} · ${z2.name} ${fmt(z2.tz)}`}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="jam_dunia"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={`${worldClockTitle}: ${z1.name} ${fmt(z1.tz)}, ${z2.name} ${fmt(z2.tz)}`}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
          backdrop={
            isCompact ? (
              <span
                className="absolute -right-2 -bottom-2 w-7 h-7 rounded-full opacity-55 blur-[4px]"
                style={{ background: "#fb923c" }}
              />
            ) : isFollowTaskbar ? (
              <span className="absolute inset-0 flex items-center pointer-events-none">
                <span
                  className="h-[1px] w-full opacity-35"
                  style={{
                    background:
                      "linear-gradient(90deg, #94a3b8 0%, #fbbf24 65%, #fb923c 100%)",
                  }}
                />
              </span>
            ) : (
              <span className="absolute inset-0 flex flex-col">
                <span
                  className="h-1/2 w-full"
                  style={{
                    background: "linear-gradient(180deg, #0b132b 0%, #1c315e 100%)",
                  }}
                />
                <span
                  className="h-[1px] w-full opacity-65"
                  style={{ background: "linear-gradient(90deg, #94a3b8 0%, #fbbf24 65%, #fb923c 100%)" }}
                />
                <span
                  className="flex-1 w-full"
                  style={{
                    background: "linear-gradient(180deg, #1f2937 0%, #111827 100%)",
                  }}
                />
              </span>
            )
          }
        >
          {isCompact ? (
            <span className="relative z-[1] flex items-center justify-center">
              <IosAnalogMiniClock
                hours={z1Parts.hours}
                minutes={z1Parts.minutes}
                size={31}
              />
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2.5">
              <IosAnalogMiniClock
                hours={z1Parts.hours}
                minutes={z1Parts.minutes}
                size={27}
              />
              <div className="flex flex-col leading-[1.08] min-w-0 max-w-[96px] text-left">
                <span className="text-[13.5px] font-bold text-white tabular-nums truncate">
                  {fmt(z1.tz)}
                </span>
                <span className="text-[9.5px] font-medium text-amber-100/85 truncate">
                  {z1.name} · {z2.code}
                </span>
              </div>
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={worldClockTitle}
        moduleId="jam_dunia"
        currentView={view}
        config={config}
        width={256}
      >
        <div className="flex flex-col gap-1.5">
          {ZONES.map((z, idx) => (
            <button
              key={z.code}
              type="button"
              onClick={() => handleSelectZone(idx)}
              className={`w-full min-w-0 flex items-center justify-between gap-2 px-2.5 py-1.5 rounded-[8px] text-[11.5px] text-left cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
                idx === pairIdx % ZONES.length ||
                idx === (pairIdx + 1) % ZONES.length
                  ? "bg-[#3882F6]/15 text-white border border-[#3882F6]/35"
                  : "bg-white/[0.04] text-zinc-200 hover:bg-white/[0.08]"
              }`}
            >
              <span className="truncate min-w-0 flex-1">
                <strong className="text-sky-400 mr-1.5">{z.code}</strong>
                {z.name}
              </span>
              <span className="font-mono font-bold tabular-nums shrink-0">
                {fmt(z.tz)}
              </span>
            </button>
          ))}
        </div>
      </NavbarPopoverShell>
    </>
  );
};

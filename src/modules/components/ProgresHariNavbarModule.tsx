import React, { useRef, useState } from "react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { getDaysInYear, useMinuteTick } from "../../utils/dateTime";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { dateLocale, getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosProgressRing } from "./iosFancyVisuals";

export const ProgresHariNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const now = useMinuteTick(60_000);

  const secsToday = now.getHours() * 3600 + now.getMinutes() * 60 + now.getSeconds();
  const dayPct = Math.min(100, Math.max(0, (secsToday / 86_400) * 100));
  const remMinsTotal = Math.max(0, Math.floor((86_400 - secsToday) / 60));
  const remHours = Math.floor(remMinsTotal / 60);
  const remMins = remMinsTotal % 60;

  const year = now.getFullYear();
  const daysInYear = getDaysInYear(year);
  const startOfYear = new Date(year, 0, 1);
  const todayLocal = new Date(year, now.getMonth(), now.getDate());
  const dayOfYear = Math.floor((todayLocal.getTime() - startOfYear.getTime()) / 86_400_000) + 1;
  const yearPct = Math.min(100, (dayOfYear / daysInYear) * 100);

  const daysInMonth = new Date(year, now.getMonth() + 1, 0).getDate();
  const monthPct = Math.min(100, (now.getDate() / daysInMonth) * 100);

  const dayPctRounded = Math.round(dayPct);
  const handleToggle = () => setIsOpen((v) => !v);

  return (
    <>
      <Tooltip
        content={tx(
          lang,
          `Today's progress ${dayPct.toFixed(1)}% · Year ${yearPct.toFixed(1)}%`,
          `Progres hari ini ${dayPct.toFixed(1)}% · Tahun ${yearPct.toFixed(1)}%`
        )}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="progres_hari"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={tx(lang, `Day progress ${dayPctRounded}%`, `Progres hari ${dayPctRounded}%`)}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex items-center justify-center">
              <IosProgressRing
                pct={dayPct}
                size={28}
                strokeWidth={2.5}
                color="#fbbf24"
              >
                <span className="text-[8.5px] font-bold text-white tabular-nums">
                  {dayPctRounded}%
                </span>
              </IosProgressRing>
            </span>
          ) : (
            <span className="relative z-[1] flex flex-col justify-center gap-1 min-w-[104px]">
              <span className="flex items-baseline justify-between gap-3 leading-none">
                <span className="text-[11.5px] font-bold text-white tabular-nums">
                  {dayPctRounded}%
                </span>
                <span className="text-[9px] font-medium text-amber-100/85 tabular-nums">
                  {tx(lang, `${remHours}h left`, `Sisa ${remHours}j`)}
                </span>
              </span>
              <span className="relative w-full h-[3.5px] rounded-full bg-white/20">
                <span
                  className="block h-full rounded-full"
                  style={{
                    width: `${dayPct}%`,
                    background: "linear-gradient(90deg, #93c5fd 0%, #fbbf24 100%)",
                  }}
                />
                <span
                  className="absolute top-1/2 -translate-y-1/2 -translate-x-1/2 w-[7px] h-[7px] rounded-full bg-[#fde047] shadow-[0_0_8px_#fbbf24]"
                  style={{ left: `${dayPct}%` }}
                />
              </span>
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Time Progress", "Progres Waktu")}
        moduleId="progres_hari"
        currentView={view}
        config={config}
        width={260}
      >
        <div className="flex flex-col gap-2.5">
          {[
            {
              label: tx(lang, "Today", "Hari Ini"),
              value: `${dayPct.toFixed(1)}%`,
              sub: tx(lang, `${remHours}h ${remMins}m left`, `Sisa ${remHours}j ${remMins}m`),
              pct: dayPct,
              color: "#ec4899",
            },
            {
              label: now.toLocaleDateString(dateLocale(lang), { month: "long" }),
              value: `${now.getDate()}/${daysInMonth} ${tx(lang, "d", "hr")}`,
              sub: tx(lang, `${monthPct.toFixed(0)}% of month`, `${monthPct.toFixed(0)}% bulan ini`),
              pct: monthPct,
              color: "#38bdf8",
            },
            {
              label: tx(lang, `Year ${year}`, `Tahun ${year}`),
              value: `${dayOfYear}/${daysInYear} ${tx(lang, "d", "hr")}`,
              sub: tx(lang, `${yearPct.toFixed(1)}% of year elapsed`, `${yearPct.toFixed(1)}% tahun berjalan`),
              pct: yearPct,
              color: "#a78bfa",
            },
          ].map((row) => (
            <div key={row.label} className="flex flex-col gap-1">
              <div className="flex items-center justify-between gap-2 text-[11px] min-w-0">
                <span className="font-semibold text-white truncate min-w-0 flex-1">{row.label}</span>
                <span className="text-zinc-300 tabular-nums shrink-0">{row.value}</span>
              </div>
              <div className="h-1.5 rounded-full bg-white/[0.1] overflow-hidden">
                <div
                  className="h-full rounded-full transition-all duration-300"
                  style={{ width: `${row.pct}%`, backgroundColor: row.color }}
                />
              </div>
              <span className="text-[9.5px] text-zinc-400">{row.sub}</span>
            </div>
          ))}
        </div>
      </NavbarPopoverShell>
    </>
  );
};

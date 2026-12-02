import React, { useMemo, useRef, useState } from "react";
import { ChevronLeft, ChevronRight } from "lucide-react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { useMinuteTick } from "../../utils/dateTime";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { dateLocale, getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { IosFancyTrigger } from "./IosFancyCard";

export const MiniCalendarNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const locale = dateLocale(lang);
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const now = useMinuteTick(60_000);

  const [cursor, setCursor] = useState<{ year: number; month: number }>(() => ({
    year: now.getFullYear(),
    month: now.getMonth(),
  }));

  const weekdayHeaders =
    lang === "en"
      ? ["Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"]
      : ["Sn", "Sl", "Rb", "Km", "Jm", "Sb", "Mg"];

  const monthShortLabel = useMemo(
    () =>
      now
        .toLocaleDateString(locale, { month: "short" })
        .replace(".", "")
        .toUpperCase(),
    [now, locale]
  );

  const fullDateLabel = useMemo(
    () =>
      now.toLocaleDateString(locale, {
        weekday: "long",
        day: "numeric",
        month: "long",
        year: "numeric",
      }),
    [now, locale]
  );

  const calendarCells = useMemo(() => {
    const first = new Date(cursor.year, cursor.month, 1);
    const totalDays = new Date(cursor.year, cursor.month + 1, 0).getDate();
    const leadingBlanks = (first.getDay() + 6) % 7;
    const cells: Array<{ day: number | null; isToday: boolean; colIdx: number }> = [];

    for (let i = 0; i < leadingBlanks; i++) {
      cells.push({ day: null, isToday: false, colIdx: i % 7 });
    }
    for (let d = 1; d <= totalDays; d++) {
      const colIdx = (leadingBlanks + d - 1) % 7;
      const isToday =
        cursor.year === now.getFullYear() &&
        cursor.month === now.getMonth() &&
        d === now.getDate();
      cells.push({ day: d, isToday, colIdx });
    }
    return cells;
  }, [cursor, now]);

  const shiftMonth = (delta: number) => {
    const d = new Date(cursor.year, cursor.month + delta, 1);
    setCursor({ year: d.getFullYear(), month: d.getMonth() });
  };

  const isViewingCurrentMonth =
    cursor.year === now.getFullYear() && cursor.month === now.getMonth();

  const monthTitle = new Date(cursor.year, cursor.month, 1).toLocaleDateString(
    locale,
    {
      month: "long",
      year: "numeric",
    }
  );

  const handleToggle = () => {
    if (!isOpen) {
      setCursor({ year: now.getFullYear(), month: now.getMonth() });
    }
    setIsOpen((v) => !v);
  };

  const prevMonthLabel = tx(lang, "Previous month", "Bulan sebelumnya");
  const nextMonthLabel = tx(lang, "Next month", "Bulan berikutnya");

  return (
    <>
      <Tooltip
        content={fullDateLabel}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="kalender_mini"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={tx(lang, "Mini Calendar", "Kalender mini")}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          style={!isCompact ? { paddingLeft: 0 } : undefined}
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex flex-col w-full h-full">
              <span
                className="h-[33%] w-full shrink-0 flex items-center justify-center"
                style={{
                  background: "linear-gradient(180deg, #ef4444 0%, #dc2626 100%)",
                }}
              >
                <span className="text-[7.5px] font-extrabold tracking-wider uppercase text-white gili-preserve-white leading-none">
                  {monthShortLabel}
                </span>
              </span>
              <span className="flex-1 w-full bg-[#f8fafc] flex items-center justify-center">
                <span className="text-[15.5px] font-black text-[#18181b] tabular-nums leading-none">
                  {String(now.getDate()).padStart(2, "0")}
                </span>
              </span>
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2.5 h-full min-w-0">
              <span className="h-full w-[38px] flex flex-col shrink-0 overflow-hidden">
                <span
                  className="h-[34%] w-full shrink-0 flex items-center justify-center"
                  style={{
                    background: "linear-gradient(180deg, #ef4444 0%, #dc2626 100%)",
                  }}
                >
                  <span className="text-[7.5px] font-extrabold tracking-wider uppercase text-white gili-preserve-white leading-none">
                    {monthShortLabel}
                  </span>
                </span>
                <span className="flex-1 w-full bg-[#f8fafc] flex items-center justify-center">
                  <span className="text-[15px] font-black text-[#18181b] tabular-nums leading-none">
                    {String(now.getDate()).padStart(2, "0")}
                  </span>
                </span>
              </span>
              <span className="flex flex-col leading-[1.15] min-w-0 text-left">
                <span className="text-[12px] font-bold text-white truncate capitalize">
                  {now.toLocaleDateString(locale, { weekday: "long" })}
                </span>
                <span className="text-[9.5px] text-zinc-300 truncate">
                  {now.toLocaleDateString(locale, { day: "numeric", month: "short" })}
                </span>
              </span>
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Mini Calendar", "Kalender Mini")}
        moduleId="kalender_mini"
        currentView={view}
        config={config}
        width={256}
      >
        <div className="flex items-center justify-between gap-1.5 min-w-0">
          <span className="text-[12px] font-semibold text-white capitalize truncate min-w-0 flex-1">
            {monthTitle}
          </span>
          <div className="flex items-center gap-1 shrink-0">
            {!isViewingCurrentMonth && (
              <button
                type="button"
                onClick={() =>
                  setCursor({ year: now.getFullYear(), month: now.getMonth() })
                }
                className={`px-1.5 py-0.5 rounded-[5px] text-[9.5px] font-semibold cursor-pointer ${TRIGGER_FOCUS_RING} ${
                  isLight
                    ? "bg-blue-600/15 hover:bg-blue-600/25 text-blue-700"
                    : "bg-white/[0.08] hover:bg-white/[0.16] text-blue-300"
                }`}
              >
                {tx(lang, "Today", "Hari ini")}
              </button>
            )}
            <Tooltip content={prevMonthLabel} side="top" isLightMode={isLight}>
              <button
                type="button"
                onClick={() => shiftMonth(-1)}
                aria-label={prevMonthLabel}
                className={`w-6 h-6 rounded-[6px] bg-white/[0.07] hover:bg-white/[0.15] flex items-center justify-center text-zinc-200 cursor-pointer ${TRIGGER_FOCUS_RING}`}
              >
                <ChevronLeft size={13} />
              </button>
            </Tooltip>
            <Tooltip content={nextMonthLabel} side="top" isLightMode={isLight}>
              <button
                type="button"
                onClick={() => shiftMonth(1)}
                aria-label={nextMonthLabel}
                className={`w-6 h-6 rounded-[6px] bg-white/[0.07] hover:bg-white/[0.15] flex items-center justify-center text-zinc-200 cursor-pointer ${TRIGGER_FOCUS_RING}`}
              >
                <ChevronRight size={13} />
              </button>
            </Tooltip>
          </div>
        </div>

        <div className="grid grid-cols-7 gap-1 text-center">
          {weekdayHeaders.map((d, idx) => (
            <div
              key={idx}
              className={`text-[9.5px] font-semibold py-0.5 ${
                idx === 6
                  ? isLight
                    ? "text-rose-600"
                    : "text-rose-300"
                  : "text-zinc-400"
              }`}
            >
              {d}
            </div>
          ))}
          {calendarCells.map((cell, idx) => (
            <div
              key={idx}
              className={`h-7 rounded-[7px] flex items-center justify-center text-[11px] tabular-nums ${
                cell.day === null
                  ? ""
                  : cell.isToday
                  ? "bg-[#3882F6] text-[#ffffff] font-bold shadow-sm"
                  : cell.colIdx === 6
                  ? isLight
                    ? "text-rose-600 hover:bg-black/[0.05]"
                    : "text-rose-300 hover:bg-white/[0.06]"
                  : "text-zinc-200 hover:bg-white/[0.06]"
              }`}
            >
              {cell.day ?? ""}
            </div>
          ))}
        </div>

        <div className="text-[10px] text-zinc-300 text-center border-t border-white/[0.08] pt-1.5">
          {fullDateLabel}
        </div>
      </NavbarPopoverShell>
    </>
  );
};

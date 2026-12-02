import React, { useState, useRef } from "react";
import { Play, Pause, RotateCcw } from "lucide-react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { makeTriggerA11yProps, TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { usePomodoro } from "../../hooks/usePomodoro";
import { formatPomodoroTime } from "../../services/pomodoroService";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosProgressRing } from "./iosFancyVisuals";

export const PomodoroNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const [suppressOuterTip, setSuppressOuterTip] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const pomo = usePomodoro({ isSecondary: true });

  const toggleRun = (e?: React.MouseEvent) => {
    e?.stopPropagation();
    pomo.handleToggleRunning();
  };

  const isFocus = pomo.mode === "focus";
  const sessionsPerCycle = pomo.settings.sessionsPerCycle || 4;
  const focusMinutes = pomo.settings.focusMinutes || 25;
  const breakMinutes =
    pomo.mode === "long_break"
      ? pomo.settings.longBreakMinutes || 15
      : pomo.settings.shortBreakMinutes || 5;
  const timeStr = formatPomodoroTime(pomo.remainingSec);
  const progress =
    pomo.totalSec > 0 ? pomo.remainingSec / pomo.totalSec : 1;
  const ringColor = isFocus ? "#ef4444" : "#22c55e";
  const handleToggle = () => setIsOpen((v) => !v);

  const modeStatusLabel = isFocus
    ? tx(lang, `Focus ${pomo.cycleSession}/${sessionsPerCycle}`, `Fokus ${pomo.cycleSession}/${sessionsPerCycle}`)
    : pomo.mode === "long_break"
      ? tx(lang, "Long Break", "Istirahat Panjang")
      : tx(lang, "Break", "Istirahat");
  const toggleBtnLabel = pomo.isRunning
    ? tx(lang, "Pause", "Jeda")
    : tx(lang, "Start", "Mulai");

  return (
    <>
      <Tooltip
        content={`Pomodoro ${timeStr} (${modeStatusLabel})`}
        side={tooltipSide}
        disabled={isOpen || suppressOuterTip}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          asDiv
          moduleId="pomodoro"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          backgroundOverride={
            isFocus
              ? undefined
              : "linear-gradient(135deg, #0b3324 0%, #115e40 55%, #082319 100%)"
          }
          borderOverride={
            isFocus ? undefined : "rgba(52, 211, 153, 0.42)"
          }
          onClick={handleToggle}
          {...makeTriggerA11yProps(handleToggle, `Pomodoro ${timeStr}`, isOpen)}
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex items-center justify-center">
              <IosProgressRing
                pct={progress * 100}
                size={27}
                strokeWidth={2.5}
                color={ringColor}
              >
                <span className="text-[8.5px] font-bold text-white tabular-nums">
                  {Math.max(1, Math.ceil(pomo.remainingSec / 60))}m
                </span>
              </IosProgressRing>
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2.5 min-w-0">
              <span className="flex flex-col justify-center min-w-[74px] gap-[3px]">
                <span className="text-[14.5px] font-bold text-white tabular-nums leading-none tracking-tight">
                  {timeStr}
                </span>
                <span className="flex items-center gap-1.5">
                  <span className="relative flex-1 h-[5px] rounded-full bg-black/30 overflow-hidden">
                    <span
                      className="block h-full rounded-full transition-all duration-300"
                      style={{
                        width: `${Math.max(5, Math.min(100, Math.round(progress * 100)))}%`,
                        background: isFocus ? "#ff7b72" : "#34d399",
                      }}
                    />
                  </span>
                  <span className="text-[7.5px] font-bold text-white/85 tabular-nums leading-none">
                    {Math.round(progress * 100)}%
                  </span>
                </span>
              </span>
              <div
                className="shrink-0 flex items-center"
                onMouseEnter={() => setSuppressOuterTip(true)}
                onMouseLeave={() => setSuppressOuterTip(false)}
              >
                <Tooltip content={toggleBtnLabel} side={tooltipSide} isLightMode={isLight}>
                  <button
                    type="button"
                    onClick={toggleRun}
                    className={`w-[23px] h-[23px] rounded-full bg-white/[0.18] hover:bg-white/[0.28] flex items-center justify-center text-white transition-colors cursor-pointer ${TRIGGER_FOCUS_RING}`}
                  >
                    {pomo.isRunning ? <Pause size={11} /> : <Play size={11} />}
                  </button>
                </Tooltip>
              </div>
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title="Pomodoro Timer"
        moduleId="pomodoro"
        currentView={view}
        config={config}
        width={256}
      >
        <div className="flex flex-col items-center gap-3 py-1">
          <div className="text-[28px] font-bold text-white tabular-nums tracking-tight">
            {timeStr}
          </div>

          <div className="flex items-center gap-1.5 w-full">
            <button
              type="button"
              onClick={() => pomo.handleSelectMode("focus")}
              className={`flex-1 min-w-0 px-2 py-1.5 rounded-[8px] text-[11px] font-semibold truncate cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
                isFocus
                  ? isLight
                    ? "bg-rose-600/15 text-rose-700 border border-rose-600/35"
                    : "bg-[#ef4444]/20 text-rose-300 border border-[#ef4444]/40"
                  : "bg-white/[0.05] text-zinc-300 hover:text-white"
              }`}
            >
              {tx(lang, `Focus (${focusMinutes}m)`, `Fokus (${focusMinutes}m)`)}
            </button>
            <button
              type="button"
              onClick={() => pomo.handleSelectMode("short_break")}
              className={`flex-1 min-w-0 px-2 py-1.5 rounded-[8px] text-[11px] font-semibold truncate cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
                !isFocus
                  ? isLight
                    ? "bg-emerald-600/15 text-emerald-700 border border-emerald-600/35"
                    : "bg-emerald-500/20 text-emerald-300 border border-emerald-500/40"
                  : "bg-white/[0.05] text-zinc-300 hover:text-white"
              }`}
            >
              {tx(lang, `Break (${breakMinutes}m)`, `Rehat (${breakMinutes}m)`)}
            </button>
          </div>

          <div className="flex items-center gap-2 w-full">
            <button
              type="button"
              onClick={() => toggleRun()}
              className={`flex-1 min-w-0 h-8 rounded-[9px] bg-[#ef4444] hover:bg-[#dc2626] text-[#ffffff] text-[11.5px] font-semibold flex items-center justify-center gap-1.5 transition-colors cursor-pointer ${TRIGGER_FOCUS_RING}`}
            >
              {pomo.isRunning ? <Pause size={13} className="shrink-0" /> : <Play size={13} className="shrink-0" />}
              <span>{toggleBtnLabel}</span>
            </button>
            <Tooltip
              content={tx(lang, "Reset timer", "Atur ulang timer")}
              side="top"
              isLightMode={isLight}
            >
              <button
                type="button"
                onClick={() => pomo.handleReset()}
                className={`w-8 h-8 shrink-0 rounded-[9px] bg-white/[0.06] hover:bg-white/[0.12] text-zinc-200 flex items-center justify-center transition-colors cursor-pointer ${TRIGGER_FOCUS_RING}`}
              >
                <RotateCcw size={13} />
              </button>
            </Tooltip>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

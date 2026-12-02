import React, { useState, useEffect, useRef } from "react";
import { Activity, Trash2 } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { useSharedSystemMetrics } from "../../services/systemMetricsService";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosAreaSparkline } from "./iosFancyVisuals";

interface ClearTempResult {
  freed_bytes: number;
  deleted_count: number;
  freed_formatted: string;
}

export const SystemNavbarModule: React.FC<NavbarModuleProps> = ({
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
  const metrics = useSharedSystemMetrics();
  const cpu = metrics ? Math.round(metrics.cpu_usage) : null;
  const ram = metrics ? Math.round(metrics.mem_usage) : null;
  const [history, setHistory] = useState<number[]>([]);
  const [cleanMsg, setCleanMsg] = useState<string | null>(null);

  useEffect(() => {
    if (cpu === null) return;
    setHistory((prev) => {
      const next = [...prev, Math.max(4, Math.min(100, cpu))];
      return next.slice(-12);
    });
  }, [cpu]);

  const handleClearTemp = async () => {
    try {
      setCleanMsg(tx(lang, "Cleaning...", "Membersihkan..."));
      const res = await invoke<ClearTempResult>("clear_temp_files");
      setCleanMsg(
        res?.freed_formatted
          ? tx(lang, `Freed ${res.freed_formatted}`, `Bebas ${res.freed_formatted}`)
          : tx(lang, "Temp files cleared", "File temp dibersihkan")
      );
      setTimeout(() => setCleanMsg(null), 2500);
    } catch {
      setCleanMsg(null);
    }
  };

  const sparkValues =
    history.length >= 12
      ? history
      : [...Array(12 - history.length).fill(cpu ?? 8), ...history];
  const cpuLabel = cpu !== null ? `${cpu}%` : "--";
  const ramLabel = ram !== null ? `${ram}%` : "--";
  const handleToggle = () => setIsOpen((v) => !v);
  const systemTitle = tx(lang, "System Monitor", "Pantau Sistem");

  return (
    <>
      <Tooltip
        content={`${systemTitle}: CPU ${cpuLabel} · RAM ${ramLabel}`}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="pantau_sistem"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={`${systemTitle}: CPU ${cpuLabel}, RAM ${ramLabel}`}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
          backdrop={
            <IosAreaSparkline
              values={sparkValues}
              color="#34d399"
              maxVal={100}
            />
          }
        >
          {isCompact ? (
            <span className="relative z-[1] flex items-center justify-center h-full pb-1.5 leading-none">
              <span className="text-[10.5px] font-bold text-white tabular-nums drop-shadow">
                {cpuLabel}
              </span>
            </span>
          ) : (
            <span className="relative z-[1] flex items-start justify-between gap-4 w-full h-full pt-1.5 min-w-[106px]">
              <span className="text-[10.5px] font-bold text-emerald-100 tabular-nums leading-none">
                CPU <span className="text-white">{cpuLabel}</span>
              </span>
              <span className="text-[10.5px] font-bold text-emerald-100/90 tabular-nums leading-none">
                RAM <span className="text-white">{ramLabel}</span>
              </span>
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={systemTitle}
        moduleId="pantau_sistem"
        currentView={view}
        config={config}
        width={268}
      >
        <div className="flex flex-col gap-2.5">
          <div className="flex flex-col gap-1">
            <div className="flex items-center justify-between gap-2 text-[11px] min-w-0">
              <span className="text-zinc-300 truncate min-w-0 flex-1">
                CPU {metrics ? `(${metrics.cpu_speed_ghz} GHz)` : ""}
              </span>
              <span
                className={`font-bold tabular-nums shrink-0 ${
                  isLight ? "text-emerald-700" : "text-emerald-400"
                }`}
              >
                {cpuLabel}
              </span>
            </div>
            <div className="w-full h-1.5 rounded-full bg-white/[0.08] overflow-hidden">
              <div
                className="h-full bg-emerald-400 transition-all duration-300"
                style={{ width: `${Math.min(100, cpu ?? 0)}%` }}
              />
            </div>
          </div>

          <div className="flex flex-col gap-1">
            <div className="flex items-center justify-between gap-2 text-[11px] min-w-0">
              <span className="text-zinc-300 truncate min-w-0 flex-1">
                RAM{" "}
                {metrics
                  ? `(${metrics.mem_used_gb}/${metrics.mem_total_gb} GB)`
                  : ""}
              </span>
              <span
                className={`font-bold tabular-nums shrink-0 ${
                  isLight ? "text-sky-700" : "text-sky-400"
                }`}
              >
                {ramLabel}
              </span>
            </div>
            <div className="w-full h-1.5 rounded-full bg-white/[0.08] overflow-hidden">
              <div
                className="h-full bg-sky-400 transition-all duration-300"
                style={{ width: `${Math.min(100, ram ?? 0)}%` }}
              />
            </div>
          </div>

          {metrics?.top_process && (
            <div className="text-[10.5px] text-zinc-400 flex items-center justify-between gap-2 min-w-0">
              <span className="shrink-0">
                {tx(lang, "Top process", "Proses terberat")}
              </span>
              <span className="text-zinc-200 font-medium truncate min-w-0 flex-1 text-right">
                {metrics.top_process}
              </span>
            </div>
          )}

          <div className="flex items-center gap-1.5 pt-1">
            <button
              type="button"
              onClick={handleClearTemp}
              className={`flex-1 min-w-0 h-7 px-2 rounded-[7px] bg-white/[0.06] hover:bg-white/[0.11] text-[11px] text-zinc-200 flex items-center justify-center gap-1 cursor-pointer ${TRIGGER_FOCUS_RING}`}
            >
              <Trash2 size={11} className="shrink-0" />
              <span className="truncate">
                {cleanMsg || tx(lang, "Clean Temp", "Bersihkan Temp")}
              </span>
            </button>
            <button
              type="button"
              onClick={() => {
                invoke("trigger_task_manager").catch(() => {});
                setIsOpen(false);
              }}
              className={`h-7 px-2.5 shrink-0 rounded-[7px] text-[11px] font-semibold flex items-center gap-1 cursor-pointer ${TRIGGER_FOCUS_RING} ${
                isLight
                  ? "bg-emerald-600/15 hover:bg-emerald-600/25 text-emerald-700"
                  : "bg-emerald-500/20 hover:bg-emerald-500/30 text-emerald-300"
              }`}
            >
              <Activity size={11} className="shrink-0" />
              <span>Task Mgr</span>
            </button>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

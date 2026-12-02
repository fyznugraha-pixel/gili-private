import React, { useState, useEffect, useRef, useCallback } from "react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import { useSystemTemperatureUnit } from "../../hooks/useTemperatureUnit";
import { formatTemperature } from "../../utils/temperatureUnit";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosThermalArcGauge } from "./iosFancyVisuals";

interface GpuTelemetry {
  name: string;
  usage_pct: number | null;
  temp_c: number | null;
  vram_used_gb: number | null;
  vram_total_gb: number | null;
  fan_pct: number | null;
  source: string;
}

export const GpuTempNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const [tempUnit] = useSystemTemperatureUnit();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const [gpu, setGpu] = useState<GpuTelemetry | null>(null);

  const loadGpu = useCallback(async () => {
    try {
      const data = await invoke<GpuTelemetry>("get_gpu_telemetry");
      setGpu(data);
    } catch {}
  }, []);

  useEffect(() => {
    loadGpu();
    const id = setInterval(loadGpu, 5000);
    return () => clearInterval(id);
  }, [loadGpu]);

  const handleToggle = () => {
    if (!isOpen) loadGpu();
    setIsOpen((v) => !v);
  };

  const loadLabel =
    typeof gpu?.usage_pct === "number" ? `${gpu.usage_pct}%` : "N/A";
  const tempLabel =
    typeof gpu?.temp_c === "number" ? formatTemperature(gpu.temp_c, tempUnit) : "N/A";
  const fanLabel =
    typeof gpu?.fan_pct === "number" ? `${gpu.fan_pct}%` : "Auto";
  const vramLabel =
    gpu?.vram_used_gb !== null && gpu?.vram_total_gb !== null && gpu
      ? `${gpu.vram_used_gb}/${gpu.vram_total_gb} GB`
      : gpu?.vram_total_gb !== null && gpu
      ? `${gpu.vram_total_gb} GB`
      : "N/A";

  const triggerTip = tx(
    lang,
    `${gpu?.name || "GPU"} · Load ${loadLabel} · Temp ${tempLabel}`,
    `${gpu?.name || "GPU"} · Beban ${loadLabel} · Suhu ${tempLabel}`
  );

  const tempC = typeof gpu?.temp_c === "number" ? gpu.temp_c : null;
  const thermalPct =
    tempC !== null
      ? Math.max(12, Math.min(100, Math.round((tempC / 95) * 100)))
      : Math.max(10, Math.min(100, gpu?.usage_pct ?? 20));
  const gpuBgOverride =
    tempC !== null && tempC >= 78
      ? "linear-gradient(135deg, #5c1616 0%, #8f1d1d 55%, #380b0b 100%)"
      : tempC !== null && tempC < 50
      ? "linear-gradient(135deg, #0c3b38 0%, #115e59 55%, #072624 100%)"
      : undefined;

  return (
    <>
      <Tooltip
        content={triggerTip}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="gpu_suhu"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          backgroundOverride={gpuBgOverride}
          onClick={handleToggle}
          aria-label={tx(
            lang,
            `GPU ${gpu?.name || ""}: Load ${loadLabel}, Temp ${tempLabel}`,
            `GPU ${gpu?.name || ""}: Beban ${loadLabel}, Suhu ${tempLabel}`
          )}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
              <span className="text-[11px] font-extrabold text-amber-200 tabular-nums mb-0.5">
                {tempC !== null
                  ? formatTemperature(tempC, tempUnit, { showUnit: false })
                  : loadLabel}
              </span>
              <IosThermalArcGauge pct={thermalPct} />
            </span>
          ) : (
            <span className="relative z-[1] flex flex-col justify-center gap-1 min-w-[104px]">
              <span className="flex items-baseline justify-between gap-3 leading-none">
                <span className="text-[14px] font-extrabold text-amber-300 tabular-nums">
                  {tempLabel}
                </span>
                <span className="text-[10px] font-semibold text-white/90 tabular-nums">
                  GPU {loadLabel}
                </span>
              </span>
              <span className="w-full h-[5px] rounded-full bg-white/15 overflow-hidden">
                <span
                  className="block h-full rounded-full transition-all duration-300"
                  style={{
                    width: `${thermalPct}%`,
                    background: "linear-gradient(90deg, #fde047 0%, #fb923c 55%, #ef4444 100%)",
                  }}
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
        title={gpu?.name || tx(lang, "GPU Temp & Performance", "Suhu & Performa GPU")}
        moduleId="gpu_suhu"
        currentView={view}
        config={config}
        width={268}
      >
        <div className="flex flex-col gap-2">
          <div className="grid grid-cols-3 gap-1.5 text-center">
            <div className="min-w-0 overflow-hidden px-1.5 py-2 rounded-[8px] bg-white/[0.04]">
              <div className="text-[10px] text-zinc-400">{tx(lang, "Load", "Beban")}</div>
              <div className="text-[12.5px] font-bold text-white tabular-nums truncate">
                {loadLabel}
              </div>
            </div>
            <div className="min-w-0 overflow-hidden px-1.5 py-2 rounded-[8px] bg-white/[0.04]">
              <div className="text-[10px] text-zinc-400">{tx(lang, "Temp", "Suhu")}</div>
              <div className="text-[12.5px] font-bold text-orange-400 tabular-nums truncate">
                {tempLabel}
              </div>
            </div>
            <div className="min-w-0 overflow-hidden px-1.5 py-2 rounded-[8px] bg-white/[0.04]">
              <div className="text-[10px] text-zinc-400">{tx(lang, "Fan", "Kipas")}</div>
              <div className="text-[12.5px] font-bold text-amber-300 tabular-nums truncate">
                {fanLabel}
              </div>
            </div>
          </div>

          <div className="flex items-center justify-between gap-2 text-[10.5px] text-zinc-400 px-1 min-w-0">
            <span className="shrink-0">VRAM</span>
            <span className="text-zinc-200 font-medium tabular-nums truncate">
              {vramLabel}
            </span>
          </div>

          <button
            type="button"
            onClick={() => {
              invoke("trigger_task_manager").catch(() => {});
              setIsOpen(false);
            }}
            className={`w-full h-7 px-2.5 truncate rounded-[7px] bg-orange-500/20 hover:bg-orange-500/30 text-orange-200 text-[11px] font-semibold cursor-pointer ${TRIGGER_FOCUS_RING}`}
          >
            {tx(lang, "Open Task Manager Graph", "Buka Grafik Task Manager")}
          </button>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

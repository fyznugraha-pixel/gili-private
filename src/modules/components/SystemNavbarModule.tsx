import React, { useState, useEffect, useRef } from "react";
import { Cpu, Activity, Trash2 } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { useSharedSystemMetrics } from "../../services/systemMetricsService";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import {
  ModuleCapsuleButton,
  ModuleLabelStack,
  ModuleCompactChip,
  ModuleSparklineSvg,
  ModulePopoverButton,
  ModulePopoverMeter,
} from "./primitives";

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
  const anchorRef = useRef<HTMLButtonElement>(null);
  const metrics = useSharedSystemMetrics();
  const cpu = metrics ? Math.round(metrics.cpu_usage) : null;
  const ram = metrics ? Math.round(metrics.mem_usage) : null;
  const [history, setHistory] = useState<number[]>([]);
  const [cleanMsg, setCleanMsg] = useState<string | null>(null);

  useEffect(() => {
    if (cpu === null) return;
    setHistory((prev) => {
      const next = [...prev, Math.max(4, Math.min(100, cpu))];
      return next.slice(-6);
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
    history.length >= 6
      ? history
      : [...Array(6 - history.length).fill(cpu ?? 8), ...history];
  const cpuLabel = cpu !== null ? `${cpu}%` : "--";
  const ramLabel = ram !== null ? `${ram}%` : "--";

  const cpuToneColor =
    cpu === null
      ? "var(--mod-text-muted)"
      : cpu >= 90
      ? "var(--mod-status-err)"
      : cpu >= 78
      ? "var(--mod-status-warn)"
      : "var(--mod-status-ok)";

  const prevCpuRef = useRef<number | null>(null);
  const hasCpuChanged =
    cpu !== null && prevCpuRef.current !== null && prevCpuRef.current !== cpu;
  if (cpu !== null) prevCpuRef.current = cpu;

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
        <ModuleCapsuleButton
          buttonRef={anchorRef}
          variant={isCompact ? "compact" : "full"}
          isVertical={isVertical}
          expanded={isOpen}
          label={`${systemTitle}: CPU ${cpuLabel}, RAM ${ramLabel}`}
          onClick={handleToggle}
        >
          {isCompact ? (
            <>
              <Cpu
                size={16}
                strokeWidth={1.75}
                className="shrink-0"
                style={{
                  color:
                    cpu !== null && cpu >= 78 ? cpuToneColor : "var(--mod-text)",
                }}
              />
              <ModuleCompactChip>{cpuLabel}</ModuleCompactChip>
            </>
          ) : (
            <>
              <ModuleSparklineSvg
                values={sparkValues}
                width={28}
                height={16}
                strokeColor={cpuToneColor}
              />
              <ModuleLabelStack
                tabular
                maxCh={16}
                rollKey={hasCpuChanged ? cpu ?? undefined : undefined}
                primary={
                  cpu !== null
                    ? `CPU ${cpuLabel}`
                    : tx(lang, "System --", "Sistem --")
                }
                secondary={
                  ram !== null
                    ? `RAM ${ramLabel}`
                    : tx(lang, "Waiting data", "Menunggu data")
                }
                primaryColor={cpu !== null ? "var(--mod-text)" : "var(--mod-text-muted)"}
              />
            </>
          )}
        </ModuleCapsuleButton>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={systemTitle}
        moduleId="pantau_sistem"
        currentView={view}
        config={config}
        width={272}
      >
        <div className="flex flex-col gap-3">
          <ModulePopoverMeter
            label={
              metrics ? `CPU (${metrics.cpu_speed_ghz} GHz)` : "CPU"
            }
            valueText={cpuLabel}
            percent={cpu ?? 0}
            toneColor={cpuToneColor}
          />

          <ModulePopoverMeter
            label={
              metrics
                ? `RAM (${metrics.mem_used_gb}/${metrics.mem_total_gb} GB)`
                : "RAM"
            }
            valueText={ramLabel}
            percent={ram ?? 0}
            toneColor="var(--mod-accent-ink)"
          />

          {metrics?.top_process && (
            <div
              className="flex items-center justify-between gap-2 min-w-0 pt-0.5"
              style={{ fontSize: "var(--mod-fs-xs)" }}
            >
              <span className="shrink-0" style={{ color: "var(--mod-text-muted)" }}>
                {tx(lang, "Top process", "Proses terberat")}
              </span>
              <span
                className="font-medium truncate min-w-0 flex-1 text-right"
                style={{ color: "var(--mod-text)" }}
              >
                {metrics.top_process}
              </span>
            </div>
          )}

          <div className="flex items-center gap-2 pt-0.5">
            <ModulePopoverButton
              variant="secondary"
              className="flex-1 min-w-0"
              onClick={handleClearTemp}
            >
              <Trash2 size={13} strokeWidth={1.75} className="shrink-0" />
              <span className="truncate">
                {cleanMsg || tx(lang, "Clean Temp", "Bersihkan Temp")}
              </span>
            </ModulePopoverButton>
            <ModulePopoverButton
              variant="primary"
              className="shrink-0"
              onClick={() => {
                invoke("trigger_task_manager").catch(() => {});
                setIsOpen(false);
              }}
            >
              <Activity size={13} strokeWidth={1.75} className="shrink-0" />
              <span>Task Mgr</span>
            </ModulePopoverButton>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

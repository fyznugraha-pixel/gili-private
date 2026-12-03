import React, { useState, useEffect, useRef, useCallback } from "react";
import { Battery, BatteryCharging, Plug, ExternalLink, Zap } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { IosFancyTrigger } from "./IosFancyCard";
import { isUniformModuleSurface, useNavbarModuleAppearance } from "./navbarModuleThemeContext";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";

interface SystemPowerInfo {
  is_charging: boolean;
  percent: number;
  seconds_remaining: number | null;
  battery_saver: boolean;
}

function formatRemaining(seconds: number | null, lang: "en" | "id"): string {
  if (typeof seconds !== "number" || seconds <= 0) {
    return tx(lang, "Estimating...", "Menghitung sisa...");
  }
  const hrs = Math.floor(seconds / 3600);
  const mins = Math.round((seconds % 3600) / 60);
  const hUnit = tx(lang, "h", "j");
  return hrs > 0 ? `${hrs}${hUnit} ${mins}m` : `${mins}m`;
}

export const BatteryPowerNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const appearance = useNavbarModuleAppearance();
  const isFollowTaskbar = isUniformModuleSurface(appearance);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const [power, setPower] = useState<SystemPowerInfo | null>(null);
  const [loaded, setLoaded] = useState(false);

  const loadPower = useCallback(async () => {
    try {
      const info = await invoke<SystemPowerInfo | null>("get_system_power_info");
      setPower(info);
    } catch {
      setPower(null);
    } finally {
      setLoaded(true);
    }
  }, []);

  useEffect(() => {
    loadPower();
    const id = setInterval(loadPower, 15000);
    return () => clearInterval(id);
  }, [loadPower]);

  const handleToggle = () => {
    if (!isOpen) loadPower();
    setIsOpen((v) => !v);
  };

  const pct = power ? Math.min(100, Math.max(0, power.percent)) : null;
  const ringColor = power?.battery_saver
    ? "#f59e0b"
    : pct !== null && pct <= 20 && !power?.is_charging
    ? "#ef4444"
    : "#22c55e";

  const statusText = !loaded
    ? tx(lang, "Loading power...", "Memuat daya...")
    : !power
    ? tx(lang, "AC Power (Desktop)", "Sumber AC (Desktop)")
    : power.is_charging
    ? tx(lang, "Charging", "Mengisi daya")
    : power.battery_saver
    ? tx(lang, "Battery saver active", "Penghemat baterai aktif")
    : formatRemaining(power.seconds_remaining, lang);

  const tooltipText =
    pct !== null
      ? tx(lang, `Battery ${pct}% (${statusText})`, `Baterai ${pct}% (${statusText})`)
      : tx(lang, "System Power: AC Power Source", "Daya Sistem: Sumber Listrik AC");

  const cardGradient = power?.battery_saver
    ? "linear-gradient(135deg, #3b2207 0%, #78350f 55%, #271706 100%)"
    : pct !== null && pct <= 20 && !power?.is_charging
    ? "linear-gradient(135deg, #3f0d16 0%, #7f1d1d 55%, #28080e 100%)"
    : undefined;

  return (
    <>
      <Tooltip
        content={tooltipText}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="baterai_daya"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          backgroundOverride={cardGradient}
          onClick={handleToggle}
          aria-label={tx(
            lang,
            `Battery & Power: ${pct !== null ? `${pct}%` : "AC Power"}`,
            `Baterai & Daya: ${pct !== null ? `${pct}%` : "Sumber AC"}`
          )}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
          backdrop={
            pct !== null ? (
              isCompact ? (
                <span
                  className="absolute inset-x-0 bottom-0 transition-all duration-300"
                  style={{
                    height: `${pct}%`,
                    background: isFollowTaskbar
                      ? `linear-gradient(180deg, ${ringColor}36 0%, ${ringColor}48 100%)`
                      : `linear-gradient(180deg, ${ringColor}bb 0%, ${ringColor}dd 100%)`,
                  }}
                />
              ) : (
                <span
                  className="absolute inset-y-0 left-0 transition-all duration-300"
                  style={{
                    width: `${pct}%`,
                    background: isFollowTaskbar
                      ? `linear-gradient(90deg, ${ringColor}44 0%, ${ringColor}1c 100%)`
                      : `linear-gradient(90deg, ${ringColor}cc 0%, ${ringColor}77 100%)`,
                  }}
                />
              )
            ) : null
          }
        >
          {isCompact ? (
            pct !== null ? (
              <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
                <span className="text-[11px] font-extrabold text-white tabular-nums drop-shadow">
                  {pct}%
                </span>
                {power?.is_charging && (
                  <Zap size={10} className="text-white mt-0.5" fill="currentColor" />
                )}
              </span>
            ) : (
              <span className="relative z-[1] flex items-center justify-center">
                <Plug size={15} className="text-emerald-300" />
              </span>
            )
          ) : (
            <span className="relative z-[1] flex items-center justify-between gap-4 min-w-[104px]">
              <div className="flex flex-col leading-[1.1] min-w-0 text-left">
                <span className="text-[14px] font-extrabold text-white tabular-nums truncate drop-shadow-sm">
                  {pct !== null ? `${pct}%` : tx(lang, "AC Power", "Daya AC")}
                </span>
                <span className="text-[9.5px] font-medium text-white/90 truncate tabular-nums">
                  {pct !== null
                    ? power?.is_charging
                      ? tx(lang, "Charging", "Mengisi")
                      : formatRemaining(power?.seconds_remaining ?? null, lang)
                    : tx(lang, "Desktop", "Desktop")}
                </span>
              </div>
              {pct !== null ? (
                power?.is_charging ? (
                  <Zap size={15} className="text-emerald-300 shrink-0" fill="currentColor" />
                ) : (
                  <Battery size={15} className="text-emerald-200 shrink-0" />
                )
              ) : (
                <Plug size={15} className="text-emerald-300 shrink-0" />
              )}
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Battery & Power", "Baterai & Daya Sistem")}
        moduleId="baterai_daya"
        currentView={view}
        config={config}
        width={268}
      >
        <div className="flex flex-col gap-2.5">
          <div className="flex items-center justify-between gap-2 min-w-0 p-2 rounded-[9px] bg-white/[0.04]">
            <div className="min-w-0 flex-1">
              <div className="text-[18px] font-bold text-white tabular-nums">
                {pct !== null ? `${pct}%` : tx(lang, "AC Power", "Sumber AC")}
              </div>
              <div className="text-[10.5px] text-emerald-400 truncate">{statusText}</div>
            </div>
            {power?.is_charging ? (
              <BatteryCharging size={22} className="text-emerald-400 shrink-0" />
            ) : power ? (
              <Battery size={22} className="text-emerald-400 shrink-0" />
            ) : (
              <Plug size={20} className="text-emerald-400 shrink-0" />
            )}
          </div>

          <button
            type="button"
            onClick={() => {
              invoke("launch_target", { target: "ms-settings:powersleep" }).catch(
                () => {}
              );
              setIsOpen(false);
            }}
            className={`w-full h-7 px-2.5 rounded-[7px] bg-white/[0.06] hover:bg-white/[0.11] text-[11px] text-zinc-200 flex items-center justify-center gap-1 cursor-pointer ${TRIGGER_FOCUS_RING}`}
          >
            <ExternalLink size={11} className="shrink-0" />
            <span className="truncate">
              {tx(lang, "Windows Power Settings", "Pengaturan Daya Windows")}
            </span>
          </button>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

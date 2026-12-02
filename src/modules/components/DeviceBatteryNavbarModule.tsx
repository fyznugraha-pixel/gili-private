import React, { useState, useEffect, useRef, useCallback } from "react";
import { Headphones } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import {
  BluetoothDeviceItem,
  BluetoothStatus,
} from "../../services/connectivityService";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosProgressRing } from "./iosFancyVisuals";

export const DeviceBatteryNavbarModule: React.FC<NavbarModuleProps> = ({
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
  const [btEnabled, setBtEnabled] = useState(false);
  const [connectedDevices, setConnectedDevices] = useState<BluetoothDeviceItem[]>([]);

  const loadDevices = useCallback(async () => {
    try {
      const res = await invoke<BluetoothStatus>("get_bluetooth_status");
      setBtEnabled(Boolean(res?.enabled));
      if (Array.isArray(res?.devices)) {
        setConnectedDevices(res.devices.filter((d) => d.is_connected));
      } else {
        setConnectedDevices([]);
      }
    } catch {}
  }, []);

  useEffect(() => {
    loadDevices();
    const id = setInterval(loadDevices, 15000);
    return () => clearInterval(id);
  }, [loadDevices]);

  const handleToggle = () => {
    if (!isOpen) loadDevices();
    setIsOpen((v) => !v);
  };

  const primary =
    connectedDevices.find((d) => typeof d.battery === "number") ||
    connectedDevices[0];
  const devName =
    primary?.name ||
    (btEnabled ? tx(lang, "No BT device", "Tidak ada BT") : tx(lang, "Bluetooth Off", "Bluetooth Mati"));
  const devBat = typeof primary?.battery === "number" ? primary.battery : null;
  const tooltipText =
    devBat !== null
      ? tx(lang, `Device Battery (${devName}): ${devBat}%`, `Baterai Perangkat (${devName}): ${devBat}%`)
      : tx(lang, `Bluetooth Device: ${devName}`, `Perangkat Bluetooth: ${devName}`);

  const ringDevices = connectedDevices.slice(0, 3);
  const ringPalette = ["#34d399", "#38bdf8", "#4ade80"];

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
          moduleId="baterai_perangkat"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={tx(lang, `Device Battery: ${devName}`, `Baterai Perangkat: ${devName}`)}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex items-center justify-center">
              <IosProgressRing
                pct={devBat ?? (primary ? 100 : 12)}
                size={29}
                strokeWidth={2.5}
                color={primary ? "#34d399" : "#64748b"}
              >
                <span className="flex flex-col items-center leading-none">
                  <Headphones size={9} className={primary ? "text-emerald-200" : "text-zinc-400"} />
                  <span className="text-[7.5px] font-bold text-white tabular-nums mt-[1px]">
                    {devBat !== null ? `${devBat}%` : primary ? "BT" : "--"}
                  </span>
                </span>
              </IosProgressRing>
            </span>
          ) : ringDevices.length > 1 ? (
            <span className="relative z-[1] flex items-center gap-2.5">
              {ringDevices.map((dev, idx) => {
                const bat = typeof dev.battery === "number" ? dev.battery : null;
                return (
                  <span key={dev.name} className="flex flex-col items-center leading-none gap-[1px]">
                    <IosProgressRing
                      pct={bat ?? 100}
                      size={22}
                      strokeWidth={2.2}
                      color={ringPalette[idx % ringPalette.length]}
                    >
                      <Headphones size={10} className="text-white" />
                    </IosProgressRing>
                    <span className="text-[8px] font-bold text-white tabular-nums">
                      {bat !== null ? `${bat}%` : "BT"}
                    </span>
                  </span>
                );
              })}
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2.5">
              <IosProgressRing
                pct={devBat ?? (primary ? 100 : 10)}
                size={25}
                strokeWidth={2.4}
                color={primary ? "#34d399" : "#64748b"}
              >
                <Headphones size={11} className={primary ? "text-emerald-200" : "text-zinc-400"} />
              </IosProgressRing>
              <div className="flex flex-col leading-[1.15] min-w-0 max-w-[105px] text-left">
                <span className="text-[11px] font-bold text-white truncate">
                  {devName}
                </span>
                <span className="text-[9.5px] text-[#34d399] font-semibold tabular-nums truncate">
                  {devBat !== null
                    ? `${devBat}%`
                    : primary
                    ? tx(lang, "Connected", "Terhubung")
                    : tx(lang, "Disconnected", "Tidak terhubung")}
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
        title={tx(lang, "Bluetooth Device Battery", "Baterai Perangkat Bluetooth")}
        moduleId="baterai_perangkat"
        currentView={view}
        config={config}
        width={272}
      >
        <div className="flex flex-col gap-2">
          {connectedDevices.length === 0 ? (
            <div className="text-[11px] text-zinc-400 py-2 text-center">
              {btEnabled
                ? tx(lang, "No Bluetooth devices connected.", "Tidak ada perangkat Bluetooth terhubung.")
                : tx(lang, "Bluetooth is currently off.", "Bluetooth sedang dimatikan.")}
            </div>
          ) : (
            <div className="flex flex-col gap-1.5 max-h-[150px] overflow-y-auto pr-0.5">
              {connectedDevices.map((d) => (
                <div
                  key={d.name}
                  className="w-full min-w-0 overflow-hidden flex items-center justify-between gap-2 p-2 rounded-[8px] bg-white/[0.04]"
                >
                  <span className="text-[11.5px] text-white font-semibold truncate min-w-0 flex-1">
                    {d.name}
                  </span>
                  <span className="text-[11.5px] font-bold text-emerald-400 tabular-nums shrink-0">
                    {typeof d.battery === "number"
                      ? `${d.battery}%`
                      : tx(lang, "Active", "Aktif")}
                  </span>
                </div>
              ))}
            </div>
          )}
          <button
            type="button"
            onClick={() => {
              invoke("launch_target", {
                target: "ms-settings:bluetooth",
              }).catch(() => {});
              setIsOpen(false);
            }}
            className={`w-full px-2.5 h-7 rounded-[7px] bg-white/[0.06] hover:bg-white/[0.12] text-[11px] text-zinc-200 truncate cursor-pointer ${TRIGGER_FOCUS_RING}`}
          >
            {tx(lang, "Manage Bluetooth Devices", "Kelola Perangkat Bluetooth")}
          </button>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

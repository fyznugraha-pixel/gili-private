import React, { useState, useEffect, useRef, useCallback } from "react";
import { Wifi, WifiOff, RefreshCw, ExternalLink } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { NavbarModuleProps } from "../registry";
import { useSharedSystemMetrics } from "../../services/systemMetricsService";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { WifiStatus } from "../../services/connectivityService";
import { Tooltip } from "../../components/ui/Tooltip";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import {
  ModuleCapsuleButton,
  ModuleLabelStack,
  ModuleStatusDot,
  ModulePopoverButton,
} from "./primitives";

export const NetNavbarModule: React.FC<NavbarModuleProps> = ({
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
  const [pingMs, setPingMs] = useState<number | null>(null);
  const [wifiStatus, setWifiStatus] = useState<WifiStatus | null>(null);
  const [testing, setTesting] = useState(false);

  const downMbps = Number((metrics?.wifi_down_mbps ?? 0).toFixed(1));
  const upMbps = Number((metrics?.wifi_up_mbps ?? 0).toFixed(1));

  const formatNum = (val: number) =>
    lang === "id" ? val.toFixed(1).replace(".", ",") : val.toFixed(1);

  const formatSpeed = (mbps: number) => {
    if (mbps >= 1000) {
      return `${formatNum(mbps / 1000)} ${tx(lang, "Gbps", "Gb/s")}`;
    }
    return `${formatNum(mbps)} ${tx(lang, "Mbps", "Mb/s")}`;
  };

  const refreshNetwork = useCallback(async (probeLatency = true) => {
    if (probeLatency) setTesting(true);
    try {
      const wifi = await invoke<WifiStatus>("get_wifi_status");
      setWifiStatus(wifi);
    } catch {}

    if (probeLatency) {
      const t0 = performance.now();
      try {
        await fetch("https://www.gstatic.com/generate_204", {
          mode: "no-cors",
          cache: "no-store",
        });
        setPingMs(Math.max(1, Math.round(performance.now() - t0)));
      } catch {
        setPingMs(null);
      }
      setTesting(false);
    }
  }, []);

  useEffect(() => {
    refreshNetwork(true);
    const unlistenPing = listen<number | null>("network-ping", (ev) => {
      setPingMs(typeof ev.payload === "number" ? ev.payload : null);
    });
    return () => {
      unlistenPing.then((fn) => fn());
    };
  }, [refreshNetwork]);

  const connectedSsid = wifiStatus?.connected_ssid?.trim();
  const isOnline =
    Boolean(connectedSsid) || pingMs !== null || downMbps > 0 || upMbps > 0;
  const networkLabel = connectedSsid
    ? connectedSsid
    : wifiStatus && !wifiStatus.enabled
    ? tx(lang, "Wi-Fi Off", "Wi-Fi mati")
    : pingMs !== null
    ? tx(lang, "Connected", "Terhubung")
    : tx(lang, "Offline", "Luring");

  const pingLabel = pingMs !== null ? `${pingMs} ms` : tx(lang, "Offline", "Luring");
  const prevRateRef = useRef<string | null>(null);
  const currentRateKey = `${downMbps}-${isOnline}`;
  const hasRateChanged =
    prevRateRef.current !== null && prevRateRef.current !== currentRateKey;
  prevRateRef.current = currentRateKey;

  const handleToggle = () => {
    if (!isOpen) refreshNetwork(true);
    setIsOpen((v) => !v);
  };

  const netTitle = `${tx(lang, "Network", "Jaringan")} (${networkLabel})`;
  const netTooltip = `${netTitle} · ↓ ${formatSpeed(downMbps)} · ↑ ${formatSpeed(
    upMbps
  )} · ${pingLabel}`;
  const iconColor = isOnline ? "var(--mod-status-ok)" : "var(--mod-text-muted)";

  return (
    <>
      <Tooltip
        content={netTooltip}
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
          label={`${tx(lang, "Network", "Jaringan")} ${networkLabel}`}
          onClick={handleToggle}
        >
          {isOnline ? (
            <Wifi
              size={isCompact ? 16 : 14}
              strokeWidth={1.75}
              className="shrink-0"
              style={{ color: iconColor }}
            />
          ) : (
            <WifiOff
              size={isCompact ? 16 : 14}
              strokeWidth={1.75}
              className="shrink-0"
              style={{ color: iconColor }}
            />
          )}
          {isCompact ? (
            <ModuleStatusDot tone={isOnline ? "ok" : "muted"} />
          ) : (
            <ModuleLabelStack
              tabular
              maxCh={18}
              rollKey={hasRateChanged ? currentRateKey : undefined}
              primary={
                isOnline ? `↓ ${formatSpeed(downMbps)}` : networkLabel
              }
              secondary={
                isOnline
                  ? `↑ ${formatNum(upMbps)} · ${pingLabel}`
                  : tx(lang, "Tap to retry", "Ketuk ulang")
              }
              primaryColor={isOnline ? "var(--mod-text)" : "var(--mod-text-muted)"}
            />
          )}
        </ModuleCapsuleButton>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Network", "Jaringan")}
        moduleId="jaringan"
        currentView={view}
        config={config}
        width={272}
      >
        <div className="flex flex-col gap-3">
          <div className="flex items-center gap-2 min-w-0">
            <span
              className="w-1.5 h-1.5 rounded-full shrink-0"
              style={{
                backgroundColor: isOnline
                  ? "var(--mod-status-ok)"
                  : "var(--mod-text-muted)",
              }}
              aria-hidden="true"
            />
            <span
              className="font-medium truncate min-w-0"
              style={{
                fontSize: "var(--mod-fs-sm)",
                color: isOnline ? "var(--mod-text)" : "var(--mod-text-muted)",
              }}
            >
              {networkLabel}
            </span>
          </div>

          <div className="grid grid-cols-3 gap-2 py-0.5 text-left">
            <div className="min-w-0">
              <div
                style={{
                  fontSize: "var(--mod-fs-xs)",
                  color: "var(--mod-text-muted)",
                }}
              >
                {tx(lang, "Download", "Unduh")}
              </div>
              <div
                className="font-semibold tabular-nums mt-0.5 truncate"
                style={{
                  fontSize: "var(--mod-fs-md)",
                  color: isOnline ? "var(--mod-status-ok)" : "var(--mod-text-muted)",
                }}
              >
                {formatSpeed(downMbps)}
              </div>
            </div>
            <div className="min-w-0">
              <div
                style={{
                  fontSize: "var(--mod-fs-xs)",
                  color: "var(--mod-text-muted)",
                }}
              >
                {tx(lang, "Upload", "Unggah")}
              </div>
              <div
                className="font-semibold tabular-nums mt-0.5 truncate"
                style={{
                  fontSize: "var(--mod-fs-md)",
                  color: "var(--mod-text)",
                }}
              >
                {formatSpeed(upMbps)}
              </div>
            </div>
            <div className="min-w-0">
              <div
                style={{
                  fontSize: "var(--mod-fs-xs)",
                  color: "var(--mod-text-muted)",
                }}
              >
                Ping
              </div>
              <div
                className="font-semibold tabular-nums mt-0.5 truncate"
                style={{
                  fontSize: "var(--mod-fs-md)",
                  color:
                    pingMs === null
                      ? "var(--mod-text-muted)"
                      : pingMs > 120
                      ? "var(--mod-status-warn)"
                      : "var(--mod-text)",
                }}
              >
                {pingLabel}
              </div>
            </div>
          </div>

          <div className="flex items-center gap-2">
            <ModulePopoverButton
              variant="secondary"
              className="flex-1 min-w-0"
              onClick={() => refreshNetwork(true)}
            >
              <RefreshCw
                size={13}
                strokeWidth={1.75}
                className={`shrink-0 ${testing ? "animate-spin" : ""}`}
              />
              <span className="truncate">{tx(lang, "Test Ping", "Uji Ping")}</span>
            </ModulePopoverButton>
            <Tooltip
              content={tx(lang, "Windows Wi-Fi Settings", "Pengaturan Wi-Fi Windows")}
              side="top"
              isLightMode={isLight}
            >
              <ModulePopoverButton
                variant="primary"
                className="shrink-0"
                onClick={() => {
                  invoke("launch_target", {
                    target: "ms-settings:network-wifi",
                  }).catch(() => {});
                  setIsOpen(false);
                }}
              >
                <ExternalLink size={13} strokeWidth={1.75} className="shrink-0" />
                <span>Wi-Fi</span>
              </ModulePopoverButton>
            </Tooltip>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

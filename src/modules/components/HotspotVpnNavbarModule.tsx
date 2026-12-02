import React, { useState, useEffect, useRef, useCallback } from "react";
import { ShieldCheck, Radio, ExternalLink } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { makeTriggerA11yProps, TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import { IosFancyTrigger } from "./IosFancyCard";

interface VpnStatus {
  connected: boolean;
  name: string | null;
}

export const HotspotVpnNavbarModule: React.FC<NavbarModuleProps> = ({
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
  const [hotspotOn, setHotspotOn] = useState(false);
  const [vpn, setVpn] = useState<VpnStatus>({ connected: false, name: null });
  const [hotspotErr, setHotspotErr] = useState<string | null>(null);

  const loadConnectivity = useCallback(async () => {
    try {
      const hs = await invoke<boolean>("get_hotspot_status");
      setHotspotOn(Boolean(hs));
    } catch {}
    try {
      const v = await invoke<VpnStatus>("get_vpn_status");
      if (v) setVpn({ connected: Boolean(v.connected), name: v.name || null });
    } catch {}
  }, []);

  useEffect(() => {
    loadConnectivity();
    const id = setInterval(loadConnectivity, 12000);
    return () => clearInterval(id);
  }, [loadConnectivity]);

  const handleToggleHotspot = async (e?: React.MouseEvent) => {
    e?.stopPropagation();
    setHotspotErr(null);
    const next = !hotspotOn;
    setHotspotOn(next);
    try {
      const confirmed = await invoke<boolean>("toggle_hotspot", { enable: next });
      setHotspotOn(Boolean(confirmed));
    } catch {
      setHotspotOn(!next);
      setHotspotErr(
        tx(lang, "Failed to toggle Mobile Hotspot.", "Gagal mengubah Mobile Hotspot.")
      );
    }
  };

  const openVpnSettings = (e?: React.MouseEvent) => {
    e?.stopPropagation();
    invoke("launch_target", { target: "ms-settings:network-vpn" }).catch(
      () => {}
    );
    setIsOpen(false);
  };

  const handleTogglePopover = () => {
    if (!isOpen) loadConnectivity();
    setIsOpen((v) => !v);
  };

  const outerTip = `VPN: ${
    vpn.connected ? vpn.name || tx(lang, "Active", "Aktif") : tx(lang, "Off", "Mati")
  } · Hotspot: ${hotspotOn ? tx(lang, "Active", "Aktif") : tx(lang, "Off", "Mati")}`;

  return (
    <>
      <Tooltip
        content={outerTip}
        side={tooltipSide}
        disabled={isOpen || suppressOuterTip}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          asDiv
          moduleId="hotspot_vpn"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen || vpn.connected || hotspotOn}
          onClick={handleTogglePopover}
          backdrop={
            <span
              className="absolute -right-4 top-1/2 -translate-y-1/2 w-12 h-12 rounded-full border border-teal-300/20"
              style={{ boxShadow: "inset 0 0 12px rgba(45,212,191,0.16)" }}
            />
          }
          {...makeTriggerA11yProps(
            handleTogglePopover,
            `VPN: ${vpn.connected ? tx(lang, "On", "Aktif") : tx(lang, "Off", "Mati")}, Hotspot: ${
              hotspotOn ? tx(lang, "On", "Aktif") : tx(lang, "Off", "Mati")
            }`,
            isOpen
          )}
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
              <ShieldCheck
                size={15}
                className={vpn.connected ? "text-emerald-300" : "text-teal-200/80"}
              />
              <span
                className={`mt-0.5 px-1 rounded-full text-[7px] font-bold uppercase ${
                  vpn.connected
                    ? "bg-emerald-400 text-[#052e16]"
                    : "bg-white/15 text-zinc-200"
                }`}
              >
                {vpn.connected ? "ON" : "VPN"}
              </span>
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2">
              <div
                className="flex items-center gap-1.5 shrink-0"
                onMouseEnter={() => setSuppressOuterTip(true)}
                onMouseLeave={() => setSuppressOuterTip(false)}
              >
                <Tooltip
                  content={tx(lang, "Open Windows VPN Settings", "Buka Pengaturan VPN Windows")}
                  side={tooltipSide}
                  isLightMode={isLight}
                >
                  <button
                    type="button"
                    onClick={openVpnSettings}
                    className={`text-[10px] font-bold px-2 py-0.5 rounded-full transition-colors cursor-pointer max-w-[84px] truncate ${TRIGGER_FOCUS_RING} ${
                      vpn.connected
                        ? "bg-emerald-400/25 border border-emerald-300/45 text-emerald-200"
                        : "bg-white/[0.1] text-zinc-200 hover:text-white"
                    }`}
                  >
                    {vpn.connected ? (vpn.name ? `VPN · ${vpn.name}` : "VPN ON") : "VPN"}
                  </button>
                </Tooltip>
                <Tooltip
                  content={tx(lang, "Toggle Mobile Hotspot", "Alihkan Mobile Hotspot")}
                  side={tooltipSide}
                  isLightMode={isLight}
                >
                  <button
                    type="button"
                    onClick={handleToggleHotspot}
                    className={`text-[10px] font-semibold px-2 py-0.5 rounded-full transition-colors cursor-pointer shrink-0 ${TRIGGER_FOCUS_RING} ${
                      hotspotOn
                        ? "bg-sky-400/25 border border-sky-300/45 text-sky-100"
                        : "bg-white/[0.1] text-zinc-200 hover:text-white"
                    }`}
                  >
                    Hotspot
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
        title="Hotspot & VPN"
        moduleId="hotspot_vpn"
        currentView={view}
        config={config}
        width={264}
      >
        <div className="flex flex-col gap-2">
          <button
            type="button"
            onClick={() => handleToggleHotspot()}
            className={`w-full min-w-0 overflow-hidden h-8 px-3 rounded-[8px] text-[11.5px] font-semibold flex items-center justify-between gap-2 cursor-pointer ${TRIGGER_FOCUS_RING} ${
              hotspotOn
                ? "bg-sky-500/20 text-sky-300 border border-sky-500/40"
                : "bg-white/[0.05] text-zinc-200 hover:bg-white/[0.09]"
            }`}
          >
            <span className="flex items-center gap-2 min-w-0 flex-1">
              <Radio size={13} className="shrink-0" />
              <span className="truncate">Mobile Hotspot</span>
            </span>
            <span className="shrink-0">
              {hotspotOn ? tx(lang, "On", "Aktif") : tx(lang, "Off", "Mati")}
            </span>
          </button>

          <button
            type="button"
            onClick={openVpnSettings}
            className={`w-full min-w-0 overflow-hidden h-8 px-3 rounded-[8px] bg-white/[0.05] hover:bg-white/[0.1] text-[11.5px] text-zinc-200 flex items-center justify-between gap-2 cursor-pointer ${TRIGGER_FOCUS_RING}`}
          >
            <span className="flex items-center gap-2 min-w-0 flex-1">
              <ShieldCheck
                size={13}
                className={vpn.connected ? "text-emerald-400 shrink-0" : "text-zinc-400 shrink-0"}
              />
              <span className="truncate min-w-0">
                {vpn.connected
                  ? vpn.name || tx(lang, "VPN Active", "VPN Aktif")
                  : tx(lang, "VPN Settings", "Pengaturan VPN")}
              </span>
            </span>
            <ExternalLink size={12} className="shrink-0" />
          </button>

          {hotspotErr && (
            <div className="text-[10.5px] text-rose-400">{hotspotErr}</div>
          )}
        </div>
      </NavbarPopoverShell>
    </>
  );
};

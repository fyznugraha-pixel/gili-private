import React, { useState, useEffect, useRef, useCallback } from "react";
import { Camera, Mic } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosPrivacyShieldSvg } from "./iosFancyVisuals";

interface PrivacyEventPayload {
  cam: boolean;
  mic: boolean;
}

export const PrivacyCamMicNavbarModule: React.FC<NavbarModuleProps> = ({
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
  const [camActive, setCamActive] = useState(false);
  const [micActive, setMicActive] = useState(false);

  const checkPrivacy = useCallback(() => {
    invoke<[boolean, boolean]>("get_privacy_status")
      .then((res) => {
        if (Array.isArray(res)) {
          setCamActive(Boolean(res[0]));
          setMicActive(Boolean(res[1]));
        }
      })
      .catch(() => {});
  }, []);

  useEffect(() => {
    checkPrivacy();
    const unlisten = listen<PrivacyEventPayload>("privacy-update", (ev) => {
      if (ev.payload) {
        setCamActive(Boolean(ev.payload.cam));
        setMicActive(Boolean(ev.payload.mic));
      }
    });
    const id = setInterval(checkPrivacy, 5000);
    return () => {
      unlisten.then((fn) => fn());
      clearInterval(id);
    };
  }, [checkPrivacy]);

  const anyActive = camActive || micActive;
  const handleToggle = () => {
    if (!isOpen) checkPrivacy();
    setIsOpen((v) => !v);
  };

  const activeDevicesText = `${camActive ? tx(lang, "Camera ", "Kamera ") : ""}${
    micActive ? tx(lang, "Microphone", "Mikrofon") : ""
  }`.trim();
  const privacyTooltip = anyActive
    ? tx(
        lang,
        `Privacy: ${activeDevicesText} active`,
        `Privasi: ${activeDevicesText} aktif`
      )
    : tx(
        lang,
        "Privacy: Camera & Mic safe (inactive)",
        "Privasi: Kamera & Mikrofon aman (tidak aktif)"
      );
  const privacyAria = anyActive
    ? tx(
        lang,
        `Privacy active: ${activeDevicesText}`,
        `Privasi aktif: ${activeDevicesText}`
      )
    : tx(
        lang,
        "Camera and microphone privacy safe",
        "Privasi kamera dan mikrofon aman"
      );

  return (
    <>
      <Tooltip
        content={privacyTooltip}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="privasi_kamera_mic"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen || anyActive}
          onClick={handleToggle}
          aria-label={privacyAria}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex flex-col items-center justify-center gap-1 leading-none">
              <IosPrivacyShieldSvg size={18} />
              <span className="flex items-center gap-1.5">
                <span
                  className={`w-[5.5px] h-[5.5px] rounded-full ${
                    camActive
                      ? "bg-[#4ade80] shadow-[0_0_6px_#4ade80]"
                      : "bg-[#4ade80]/45"
                  }`}
                />
                <span
                  className={`w-[5.5px] h-[5.5px] rounded-full ${
                    micActive
                      ? "bg-[#fbbf24] shadow-[0_0_6px_#fbbf24]"
                      : "bg-[#fbbf24]/45"
                  }`}
                />
              </span>
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2">
              <span
                className={`inline-flex items-center gap-1 px-2 py-0.5 rounded-full text-[10px] font-semibold border ${
                  camActive
                    ? "bg-emerald-500/25 border-emerald-400/50 text-emerald-200"
                    : "bg-emerald-500/10 border-emerald-400/20 text-emerald-200/80"
                }`}
              >
                <span
                  className={`w-[5px] h-[5px] rounded-full bg-[#4ade80] ${
                    camActive ? "shadow-[0_0_6px_#4ade80]" : "opacity-60"
                  }`}
                />
                {tx(lang, "Cam", "Kam")}
              </span>
              <span
                className={`inline-flex items-center gap-1 px-2 py-0.5 rounded-full text-[10px] font-semibold border ${
                  micActive
                    ? "bg-amber-500/25 border-amber-400/50 text-amber-200"
                    : "bg-amber-500/10 border-amber-400/20 text-amber-200/80"
                }`}
              >
                <span
                  className={`w-[5px] h-[5px] rounded-full bg-[#fbbf24] ${
                    micActive ? "shadow-[0_0_6px_#fbbf24]" : "opacity-60"
                  }`}
                />
                Mic
              </span>
              <IosPrivacyShieldSvg size={16} />
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Camera & Mic Privacy", "Privasi Kamera & Mikrofon")}
        moduleId="privasi_kamera_mic"
        currentView={view}
        config={config}
        width={268}
      >
        <div className="flex flex-col gap-2">
          <div className="flex items-center justify-between gap-2 px-2.5 py-1.5 rounded-[8px] bg-white/[0.04] min-w-0">
            <span className="text-[11.5px] text-zinc-200 flex items-center gap-2 min-w-0">
              <Camera size={13} className="shrink-0" />{" "}
              <span className="truncate">{tx(lang, "Camera", "Kamera")}</span>
            </span>
            <span
              className={`text-[10.5px] font-semibold shrink-0 ${
                camActive
                  ? isLight
                    ? "text-emerald-700"
                    : "text-emerald-400"
                  : "text-zinc-400"
              }`}
            >
              {camActive
                ? tx(lang, "In Use", "Digunakan")
                : tx(lang, "Inactive", "Tidak aktif")}
            </span>
          </div>
          <div className="flex items-center justify-between gap-2 px-2.5 py-1.5 rounded-[8px] bg-white/[0.04] min-w-0">
            <span className="text-[11.5px] text-zinc-200 flex items-center gap-2 min-w-0">
              <Mic size={13} className="shrink-0" />{" "}
              <span className="truncate">{tx(lang, "Microphone", "Mikrofon")}</span>
            </span>
            <span
              className={`text-[10.5px] font-semibold shrink-0 ${
                micActive
                  ? isLight
                    ? "text-emerald-700"
                    : "text-emerald-400"
                  : "text-zinc-400"
              }`}
            >
              {micActive
                ? tx(lang, "In Use", "Digunakan")
                : tx(lang, "Inactive", "Tidak aktif")}
            </span>
          </div>
          <button
            type="button"
            onClick={() => {
              invoke("launch_target", {
                target: "ms-settings:privacy-webcam",
              }).catch(() => {});
              setIsOpen(false);
            }}
            className={`w-full px-2.5 h-7 rounded-[7px] bg-white/[0.06] hover:bg-white/[0.12] text-[11px] text-zinc-200 truncate cursor-pointer ${TRIGGER_FOCUS_RING}`}
          >
            {tx(lang, "Privacy Permission Settings", "Pengaturan Izin Privasi")}
          </button>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

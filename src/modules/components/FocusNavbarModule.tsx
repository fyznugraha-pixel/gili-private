import React, { useState, useEffect, useRef, useCallback } from "react";
import { Moon } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { makeTriggerA11yProps, TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import { IosFancyTrigger } from "./IosFancyCard";

export const FocusNavbarModule: React.FC<NavbarModuleProps> = ({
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
  const [dnd, setDnd] = useState(false);

  const syncDnd = useCallback(async () => {
    try {
      const val = await invoke<boolean>("get_windows_dnd");
      setDnd(Boolean(val));
    } catch {}
  }, []);

  useEffect(() => {
    syncDnd();
    const id = setInterval(syncDnd, 6000);
    window.addEventListener("focus", syncDnd);
    return () => {
      clearInterval(id);
      window.removeEventListener("focus", syncDnd);
    };
  }, [syncDnd]);

  const toggleDnd = async (e?: React.MouseEvent) => {
    e?.stopPropagation();
    const next = !dnd;
    setDnd(next);
    try {
      await invoke("set_windows_dnd", { enabled: next });
    } catch {
      syncDnd();
    }
  };

  const handleTogglePopover = () => {
    if (!isOpen) syncDnd();
    setIsOpen((v) => !v);
  };

  const outerTooltip = tx(
    lang,
    `Focus Mode: ${dnd ? "Active (Notifications muted)" : "Off"}`,
    `Mode Fokus: ${dnd ? "Aktif (Notifikasi dibisukan)" : "Nonaktif"}`
  );

  return (
    <>
      <Tooltip
        content={outerTooltip}
        side={tooltipSide}
        disabled={isOpen || suppressOuterTip}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          asDiv
          moduleId="mode_fokus"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen || dnd}
          backgroundOverride={
            dnd
              ? "linear-gradient(135deg, #2e1a66 0%, #4c2ba3 55%, #1f1247 100%)"
              : "linear-gradient(135deg, #1b1830 0%, #2a2448 55%, #161426 100%)"
          }
          borderOverride={
            dnd ? "rgba(167, 139, 250, 0.55)" : "rgba(167, 139, 250, 0.25)"
          }
          onClick={handleTogglePopover}
          {...makeTriggerA11yProps(
            handleTogglePopover,
            tx(
              lang,
              `Focus Mode: ${dnd ? "On" : "Off"}`,
              `Mode Fokus: ${dnd ? "Aktif" : "Nonaktif"}`
            ),
            isOpen
          )}
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] w-[26px] h-[26px] rounded-full bg-[#6d4aff]/35 flex items-center justify-center">
              <Moon
                size={15}
                fill={dnd ? "currentColor" : "none"}
                className={dnd ? "text-white" : "text-purple-200"}
              />
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2.5">
              <span className="gili-preserve-white w-[22px] h-[22px] rounded-full bg-[#6d4aff] flex items-center justify-center shrink-0 shadow-sm">
                <Moon size={12} fill="currentColor" className="text-white" />
              </span>
              <span className="text-[12px] font-bold text-white truncate">
                {tx(lang, "Focus", "Fokus")}
              </span>
              <div
                onMouseEnter={() => setSuppressOuterTip(true)}
                onMouseLeave={() => setSuppressOuterTip(false)}
              >
                <Tooltip
                  content={tx(lang, "Toggle Focus Mode", "Alihkan Mode Fokus")}
                  side={tooltipSide}
                  isLightMode={isLight}
                >
                  <button
                    type="button"
                    onClick={toggleDnd}
                    aria-label={tx(lang, "Toggle Focus Mode", "Alihkan Mode Fokus")}
                    className={`w-[28px] h-[16px] rounded-full relative transition-colors cursor-pointer shrink-0 ${TRIGGER_FOCUS_RING} ${
                      dnd ? "bg-[#7c5cff]" : "bg-white/20"
                    }`}
                  >
                    <span
                      className={`gili-preserve-white absolute top-[2px] w-[12px] h-[12px] rounded-full bg-white shadow transition-all ${
                        dnd ? "right-[2px]" : "left-[2px]"
                      }`}
                    />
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
        title={tx(lang, "Focus Mode (Do Not Disturb)", "Mode Fokus (Jangan Ganggu)")}
        moduleId="mode_fokus"
        currentView={view}
        config={config}
        width={264}
      >
        <div className="flex flex-col gap-2.5">
          <div className="text-[11px] text-zinc-300 leading-snug">
            {tx(
              lang,
              "When enabled, Windows notification banners are muted so you can stay focused.",
              "Saat aktif, banner notifikasi Windows dibisukan agar kamu tetap fokus."
            )}
          </div>
          <button
            type="button"
            onClick={() => toggleDnd()}
            className={`w-full px-3 h-8 rounded-[9px] text-[11.5px] font-semibold flex items-center justify-center gap-1.5 transition-colors cursor-pointer ${TRIGGER_FOCUS_RING} ${
              dnd
                ? "bg-purple-500 hover:bg-purple-600 text-[#ffffff]"
                : "bg-white/[0.08] hover:bg-white/[0.14] text-zinc-200"
            }`}
          >
            <Moon size={13} className="shrink-0" />
            <span className="truncate">
              {dnd
                ? tx(lang, "Turn Off Focus Mode", "Matikan Mode Fokus")
                : tx(lang, "Turn On Focus Mode", "Aktifkan Mode Fokus")}
            </span>
          </button>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

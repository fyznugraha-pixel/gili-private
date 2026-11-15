import React, { useState, useEffect, useRef, useCallback } from "react";
import { Moon } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import {
  ModuleCapsuleButton,
  ModuleSplitGroup,
  ModuleSplitMainButton,
  ModuleSwitch,
  ModuleLabelStack,
  ModuleStatusDot,
  ModulePopoverButton,
} from "./primitives";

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
  const anchorRef = useRef<HTMLElement | null>(null);
  const [dnd, setDnd] = useState(false);

  const bindAnchorRef = useCallback((el: HTMLElement | null) => {
    anchorRef.current = el;
  }, []);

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
      await invoke("set_windows_banners_hidden", { hidden: next });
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
  const ariaStateLabel = tx(
    lang,
    `Focus Mode: ${dnd ? "On" : "Off"}`,
    `Mode Fokus: ${dnd ? "Aktif" : "Nonaktif"}`
  );
  const iconColor = dnd ? "var(--mod-accent-ink)" : "var(--mod-text-muted)";

  return (
    <>
      {isCompact ? (
        <Tooltip
          content={outerTooltip}
          side={tooltipSide}
          disabled={isOpen}
          isLightMode={isLight}
          wrapperClassName={isVertical ? "w-full" : undefined}
        >
          <ModuleCapsuleButton
            buttonRef={bindAnchorRef}
            variant="compact"
            isVertical={isVertical}
            isActive={dnd}
            expanded={isOpen}
            label={ariaStateLabel}
            onClick={handleTogglePopover}
          >
            <Moon
              size={16}
              strokeWidth={1.75}
              className="shrink-0"
              style={{ color: iconColor }}
            />
            {dnd && <ModuleStatusDot tone="accent" />}
          </ModuleCapsuleButton>
        </Tooltip>
      ) : (
        <ModuleSplitGroup groupRef={bindAnchorRef} label={ariaStateLabel}>
          <Tooltip
            content={outerTooltip}
            side={tooltipSide}
            disabled={isOpen}
            isLightMode={isLight}
            wrapperClassName="min-w-0 flex-1"
          >
            <ModuleSplitMainButton
              expanded={isOpen}
              label={ariaStateLabel}
              onClick={handleTogglePopover}
            >
              <Moon
                size={14}
                strokeWidth={1.75}
                className="shrink-0"
                style={{ color: iconColor }}
              />
              <ModuleLabelStack
                maxCh={14}
                primary={tx(lang, "Focus", "Fokus")}
                secondary={
                  dnd ? tx(lang, "On · muted", "Aktif · bisu") : tx(lang, "Off", "Nonaktif")
                }
              />
            </ModuleSplitMainButton>
          </Tooltip>

          <Tooltip
            content={tx(lang, "Toggle Focus Mode", "Alihkan Mode Fokus")}
            side={tooltipSide}
            disabled={isOpen}
            isLightMode={isLight}
          >
            <ModuleSwitch
              checked={dnd}
              label={tx(lang, "Toggle Focus Mode", "Alihkan Mode Fokus")}
              onToggle={toggleDnd}
            />
          </Tooltip>
        </ModuleSplitGroup>
      )}

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Focus Mode", "Mode Fokus")}
        moduleId="mode_fokus"
        currentView={view}
        config={config}
        width={272}
      >
        <div className="flex flex-col gap-3">
          <p
            className="m-0 leading-relaxed"
            style={{
              fontSize: "var(--mod-fs-sm)",
              color: "var(--mod-text-muted)",
            }}
          >
            {tx(
              lang,
              "When enabled, Windows notification banners (Do Not Disturb) are muted so you can stay focused.",
              "Saat aktif, banner notifikasi Windows (Jangan Ganggu) dibisukan agar kamu tetap fokus."
            )}
          </p>
          <ModulePopoverButton
            variant={dnd ? "primary" : "secondary"}
            className="w-full"
            onClick={() => toggleDnd()}
          >
            <Moon size={14} strokeWidth={1.75} className="shrink-0" />
            <span className="truncate">
              {dnd
                ? tx(lang, "Turn Off Focus Mode", "Matikan Mode Fokus")
                : tx(lang, "Turn On Focus Mode", "Aktifkan Mode Fokus")}
            </span>
          </ModulePopoverButton>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

import React, { useEffect, useLayoutEffect, useMemo, useRef, useState } from "react";
import { NavbarDock } from "../../../../src/components/navbar/NavbarDock";
import { AddModuleDialog } from "../../../../src/components/settingsWindow/navbar/AddModuleDialog";
import {
  DEMO_NAVBAR_CONFIG_LIQUID_FLOATING,
  DEMO_NAVBAR_CONFIG_SOLID_ANCHORED,
  DEMO_NAVBAR_CONFIG_SOLID_FLOATING,
} from "../../shims/giliDemoFixtures";
import { NavbarConfig } from "../../../../src/types/navbar";
import { useGiliDomInteraction } from "../../shims/remotionInteractionDriver";
import { useGiliDelayRender } from "./GiliNativeHost";

export type DockShowcaseVariant = "solidAnchored" | "solidFloating" | "liquidFloating";

export type ModalCategoryLabel =
  | "Semua"
  | "Produktif"
  | "Sistem"
  | "Media & estetika"
  | "Gaya hidup";

interface GiliDockShowcaseProps {
  variant: DockShowcaseVariant;
  scale?: number;
  width?: number;
  showAddModuleDialog?: boolean;
  activeModalCategory?: ModalCategoryLabel;
  modalScrollY?: number;
  modalHeight?: number;
  isLightMode?: boolean;
  configOverride?: Partial<NavbarConfig>;
}

const noop = () => undefined;

export const GiliDockShowcase: React.FC<GiliDockShowcaseProps> = ({
  variant,
  scale = 1,
  width = 880,
  showAddModuleDialog = false,
  activeModalCategory,
  modalScrollY = 0,
  modalHeight = 490,
  isLightMode = false,
  configOverride,
}) => {
  useGiliDelayRender(`GiliDock-${variant}`, 80);
  const hostRef = useRef<HTMLDivElement>(null);
  const [modalStageReady, setModalStageReady] = useState(false);

  useLayoutEffect(() => {
    if (showAddModuleDialog) {
      setModalStageReady(true);
    }
  }, [showAddModuleDialog]);

  useEffect(() => {
    if (!showAddModuleDialog || !modalStageReady) return;
    const root = hostRef.current;
    if (!root) return;

    if (activeModalCategory) {
      const buttons = root.querySelectorAll('[data-gili-modal-stage="true"] button');
      for (const btn of Array.from(buttons)) {
        const firstLabel = btn.querySelector("span")?.textContent?.trim();
        if (firstLabel === activeModalCategory) {
          (btn as HTMLButtonElement).click();
          break;
        }
      }
    }

    const scroller = root.querySelector('[data-gili-modal-stage="true"] .settings-scroll');
    if (scroller) {
      scroller.scrollTop = modalScrollY;
    }
  }, [showAddModuleDialog, modalStageReady, activeModalCategory, modalScrollY]);

  // Keep Dock clock synchronized deterministically with Notch fixtures (19:30 Min, 15 Nov)
  // so parallel Chromium render workers never drift across wall-clock minute boundaries.
  useEffect(() => {
    const root = hostRef.current;
    if (!root) return;

    const pinClock = () => {
      const clockBtn = root.querySelector('[data-flyout-trigger="calendar"]');
      if (!clockBtn) return;
      const spans = clockBtn.querySelectorAll("span");
      if (spans[0] && spans[0].textContent !== "19:30") {
        spans[0].textContent = "19:30";
      }
      if (spans[1] && spans[1].textContent !== "Min, 15 Nov") {
        spans[1].textContent = "Min, 15 Nov";
      }
    };

    pinClock();
    const observer = new MutationObserver(pinClock);
    observer.observe(root, { childList: true, subtree: true, characterData: true });
    return () => observer.disconnect();
  });

  const config: NavbarConfig = useMemo(() => {
    const base =
      variant === "solidAnchored"
        ? DEMO_NAVBAR_CONFIG_SOLID_ANCHORED
        : variant === "solidFloating"
        ? DEMO_NAVBAR_CONFIG_SOLID_FLOATING
        : DEMO_NAVBAR_CONFIG_LIQUID_FLOATING;
    return configOverride ? { ...base, ...configOverride } : base;
  }, [variant, configOverride]);

  useGiliDomInteraction("dock-telemetry", `${variant}|${showAddModuleDialog}|${isLightMode}`, () => {
    const root = hostRef.current;
    if (!root) return false;
    const text = root.textContent ?? "";
    if (!text.includes("19:30")) return false;
    const hasSys = config.modules.some((m) => m.id === "system" && m.enabled);
    const hasGpu = config.modules.some((m) => m.id === "gpu_suhu" && m.enabled);
    if (hasSys && (!/\d+%/.test(text) || text.includes("--"))) return false;
    if (hasGpu && (!/\d+°/.test(text) || /\bN\/A\b/.test(text))) return false;
    return true;
  });

  const themeAttr = config.style === "liquid" ? "liquid" : "solid";

  return (
    <div
      ref={hostRef}
      data-taskbar-theme={themeAttr}
      data-taskbar-light={isLightMode ? "true" : "false"}
      className="relative flex flex-col items-center"
      style={{
        width,
        transform: `scale(${scale})`,
        transformOrigin: "top center",
      }}
    >
      <NavbarDock
        config={config}
        isPreview
        onStartClick={noop}
        onSearchClick={noop}
        onControlCenterClick={noop}
        onNotificationsClick={noop}
        onClockClick={noop}
        onVolumeClick={noop}
      />

      {showAddModuleDialog && (
        <div
          data-gili-modal-stage="true"
          className="gili-modal-stage relative w-full mt-5 overflow-hidden rounded-[22px] border border-white/15 bg-[#0a0c12]"
          style={{ height: modalHeight }}
        >
          {modalStageReady && (
            <AddModuleDialog
              isOpen
              onClose={noop}
              config={config}
              onAddModule={noop}
              onRemoveModule={noop}
              onChangeModuleView={noop}
              isLightMode={isLightMode}
              optLanguage="id"
            />
          )}
        </div>
      )}
    </div>
  );
};

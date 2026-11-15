import React, { useLayoutEffect, useMemo, useState } from "react";
import { NavbarDock } from "../../../../src/components/navbar/NavbarDock";
import { AddModuleDialog } from "../../../../src/components/settingsWindow/navbar/AddModuleDialog";
import {
  DEMO_NAVBAR_CONFIG_LIQUID_FLOATING,
  DEMO_NAVBAR_CONFIG_SOLID_ANCHORED,
  DEMO_NAVBAR_CONFIG_SOLID_FLOATING,
} from "../../shims/giliDemoFixtures";
import { NavbarConfig } from "../../../../src/types/navbar";
import { useGiliDelayRender } from "./GiliNativeHost";

export type DockShowcaseVariant = "solidAnchored" | "solidFloating" | "liquidFloating";

interface GiliDockShowcaseProps {
  variant: DockShowcaseVariant;
  scale?: number;
  width?: number;
  showAddModuleDialog?: boolean;
  modalHeight?: number;
  isLightMode?: boolean;
}

const noop = () => undefined;

export const GiliDockShowcase: React.FC<GiliDockShowcaseProps> = ({
  variant,
  scale = 1,
  width = 880,
  showAddModuleDialog = false,
  modalHeight = 490,
  isLightMode = false,
}) => {
  useGiliDelayRender(`GiliDock-${variant}`, 80);
  const [modalStageReady, setModalStageReady] = useState(false);

  useLayoutEffect(() => {
    if (showAddModuleDialog) {
      setModalStageReady(true);
    }
  }, [showAddModuleDialog]);

  const config: NavbarConfig = useMemo(() => {
    switch (variant) {
      case "solidAnchored":
        return DEMO_NAVBAR_CONFIG_SOLID_ANCHORED;
      case "solidFloating":
        return DEMO_NAVBAR_CONFIG_SOLID_FLOATING;
      case "liquidFloating":
        return DEMO_NAVBAR_CONFIG_LIQUID_FLOATING;
    }
  }, [variant]);

  const themeAttr = config.style === "liquid" ? "liquid" : "solid";

  return (
    <div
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

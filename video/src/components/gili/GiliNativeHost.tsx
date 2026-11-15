import React, { useEffect, useRef, useState } from "react";
import { continueRender, delayRender } from "remotion";
import { MotionConfig } from "framer-motion";
import { seedGiliVideoStorage } from "../../shims/giliDemoFixtures";
import { waitForInterFont } from "../../theme/fonts";

interface GiliNativeHostProps {
  children: React.ReactNode;
  className?: string;
  style?: React.CSSProperties;
}

let lazyPreloadPromise: Promise<void> | null = null;

function preloadGiliLazyModules(): Promise<void> {
  if (!lazyPreloadPromise) {
    lazyPreloadPromise = Promise.all([
      waitForInterFont(),
      import("../../../../src/modules/components/SystemNavbarModule"),
      import("../../../../src/modules/components/SystemExtraModules"),
      import("../../../../src/modules/components/GpuTempNavbarModule"),
      import("../../../../src/modules/components/MixerNavbarModule"),
      import("../../../../src/modules/components/PomodoroNavbarModule"),
      import("../../../../src/modules/components/NavbarModuleUnifiedPreview"),
      import("../../../../src/components/settingsWindow/TabsManagerView"),
      import("../../../../src/components/settingsWindow/navbar/NavbarSettingsTab"),
      import("../../../../src/components/ui/settings/AppearanceTab"),
      import("../../../../src/components/ui/settings/IdleTab"),
      import("../../../../src/components/ui/settings/GeneralTab"),
      import("../../../../src/components/ui/settings/ModulesTab"),
      import("../../../../src/components/ui/settings/KeyboardShortcutsCard"),
      import("../../../../src/components/ui/settings/AdvancedTab"),
    ])
      .then(() => undefined)
      .catch(() => undefined);
  }
  return lazyPreloadPromise;
}

export function useGiliDelayRender(tag: string, settleMs = 60): void {
  seedGiliVideoStorage();

  const resolvedRef = useRef(false);
  const [handle] = useState<number | null>(() =>
    typeof window !== "undefined" ? delayRender(tag) : null
  );

  useEffect(() => {
    if (handle === null || resolvedRef.current) return;
    let cancelled = false;
    let timerId: number | null = null;

    void preloadGiliLazyModules().finally(() => {
      if (cancelled || resolvedRef.current) return;
      timerId = window.setTimeout(() => {
        if (!cancelled && !resolvedRef.current) {
          resolvedRef.current = true;
          continueRender(handle);
        }
      }, settleMs);
    });

    return () => {
      cancelled = true;
      if (timerId !== null) {
        window.clearTimeout(timerId);
      }
      if (!resolvedRef.current) {
        resolvedRef.current = true;
        continueRender(handle);
      }
    };
  }, [handle, settleMs]);
}

export const GiliNativeHost: React.FC<GiliNativeHostProps> = ({
  children,
  className = "",
  style,
}) => {
  useGiliDelayRender("GiliNativeHost-Hydrate", 60);

  return (
    <MotionConfig reducedMotion="always">
      <div
        data-gili-portal-host="true"
        className={`gili-portal-host gili-remotion-freeze relative ${className}`}
        style={style}
      >
        {children}
      </div>
    </MotionConfig>
  );
};

import { useEffect, useRef } from "react";
import { invoke } from "@tauri-apps/api/core";

interface UseFlyoutBackdropSyncParams {
  containerRef: React.RefObject<HTMLDivElement | null>;
  enabled: boolean;
  blurStrength: number;
  opacity: number;
  isLight: boolean;
  cornerRadius?: number;
  useGenie: boolean;
  openSeq: number;
  target: string | null;
}

const DISABLE_PAYLOAD = {
  enabled: false,
  containerLeft: 0,
  containerTop: 0,
  width: 0,
  height: 0,
  earRadius: 0,
  bottomRadius: 0,
  topRadius: 0,
  isIsland: true,
  position: "bottom",
  dpr: 1,
  blurStrength: 0,
  opacity: 1,
  isLight: false,
};

/**
 * Syncs the native WinRT Composition Gaussian blur underlay behind the
 * `taskbar_flyout` window, matching its rounded surface without DWM frame artifacts.
 */
export function useFlyoutBackdropSync({
  containerRef,
  enabled,
  blurStrength,
  opacity,
  isLight,
  cornerRadius = 24,
  useGenie,
  openSeq,
  target,
}: UseFlyoutBackdropSyncParams) {
  const syncedOnceRef = useRef(false);
  const wasEnabledRef = useRef(false);

  useEffect(() => {
    const disableUnderlay = () => {
      if (!syncedOnceRef.current) return;
      syncedOnceRef.current = false;
      invoke("sync_notch_acrylic", DISABLE_PAYLOAD).catch(() => {});
    };

    if (!enabled) {
      wasEnabledRef.current = false;
      disableUnderlay();
      return;
    }

    const el = containerRef.current;
    if (!el) return;

    const isFreshOpen = !wasEnabledRef.current;
    wasEnabledRef.current = true;

    let active = true;
    let rafId = 0;
    let delayTimer = 0;

    const syncNow = () => {
      if (!active || !containerRef.current) return;
      const node = containerRef.current;
      const rect = node.getBoundingClientRect();
      if (rect.width < 16 || rect.height < 16) return;

      const scaleX = node.offsetWidth > 0 ? rect.width / node.offsetWidth : 1;
      const scaleY = node.offsetHeight > 0 ? rect.height / node.offsetHeight : 1;
      const scaledRadius = Math.max(
        4,
        Math.round(cornerRadius * Math.min(scaleX, scaleY, 1))
      );

      syncedOnceRef.current = true;
      invoke("sync_notch_acrylic", {
        enabled: true,
        containerLeft: rect.left,
        containerTop: rect.top,
        width: rect.width,
        height: rect.height,
        earRadius: 0,
        bottomRadius: scaledRadius,
        topRadius: scaledRadius,
        isIsland: true,
        position: "bottom",
        dpr: window.devicePixelRatio || 1,
        blurStrength: Math.round(blurStrength),
        opacity,
        isLight,
      }).catch(() => {});
    };

    const startGlide = (durationMs: number) => {
      const startedAt = performance.now();
      const tick = () => {
        if (!active) return;
        syncNow();
        if (performance.now() - startedAt < durationMs) {
          rafId = window.requestAnimationFrame(tick);
        }
      };
      rafId = window.requestAnimationFrame(tick);
    };

    // During a fresh Genie pinch the container tilts in 3D perspective; wait until
    // the spring nears full scale (~165ms of 240ms) so the rounded underlay never
    // protrudes outside the pinched silhouette.
    if (isFreshOpen && useGenie) {
      delayTimer = window.setTimeout(() => {
        if (active) startGlide(140);
      }, 165);
    } else {
      startGlide(200);
    }

    const ro = new ResizeObserver(() => {
      if (active && (!isFreshOpen || !useGenie || syncedOnceRef.current)) {
        syncNow();
      }
    });
    ro.observe(el);
    window.addEventListener("resize", syncNow);

    return () => {
      active = false;
      window.clearTimeout(delayTimer);
      window.cancelAnimationFrame(rafId);
      ro.disconnect();
      window.removeEventListener("resize", syncNow);
    };
  }, [
    containerRef,
    enabled,
    blurStrength,
    opacity,
    isLight,
    cornerRadius,
    useGenie,
    openSeq,
    target,
  ]);

  useEffect(() => {
    return () => {
      if (syncedOnceRef.current) {
        syncedOnceRef.current = false;
        invoke("sync_notch_acrylic", DISABLE_PAYLOAD).catch(() => {});
      }
    };
  }, []);
}

import React, { useRef, useState, useEffect } from "react";
import { NavbarConfig } from "../../../types/navbar";
import { NavbarDock } from "../../navbar/NavbarDock";
import { useTaskbarLang, tx } from "../../../services/taskbarI18n";

interface NavbarLivePreviewProps {
  config: NavbarConfig;
  isProLocked?: boolean;
  isLightMode?: boolean;
}

export const NavbarLivePreview: React.FC<NavbarLivePreviewProps> = ({
  config,
  isProLocked = false,
  isLightMode = false,
}) => {
  const lang = useTaskbarLang();
  const containerRef = useRef<HTMLDivElement>(null);
  const dockWrapRef = useRef<HTMLDivElement>(null);
  const [scale, setScale] = useState(0.82);

  const isFullWidth = config.shape === "fullWidth";
  const isVerticalPos = config.position === "left" || config.position === "right";
  const shapeLabel =
    isFullWidth
      ? tx(lang, "Full Width", "Penuh")
      : config.shape === "anchored"
      ? tx(lang, "Anchored", "Nempel")
      : tx(lang, "Floating", "Melayang");
  const alignLabel =
    config.fullWidthAlign === "left"
      ? isVerticalPos
        ? tx(lang, "Top", "Atas")
        : tx(lang, "Left", "Kiri")
      : config.fullWidthAlign === "right"
      ? isVerticalPos
        ? tx(lang, "Bottom", "Bawah")
        : tx(lang, "Right", "Kanan")
      : tx(lang, "Center", "Tengah");
  const positionLabel =
    config.position === "bottom"
      ? tx(lang, "Bottom", "Bawah")
      : config.position === "top"
      ? tx(lang, "Top", "Atas")
      : config.position === "left"
      ? tx(lang, "Left", "Kiri")
      : tx(lang, "Right", "Kanan");

  // Automatically scale the preview dock so it never clips horizontally or vertically
  useEffect(() => {
    const container = containerRef.current;
    const dockWrap = dockWrapRef.current;
    if (!container || !dockWrap) return;

    const updateScale = () => {
      if (config.shape === "fullWidth") {
        // Measure intrinsic w-max content zones (invariant to outer scale) to prevent
        // ResizeObserver feedback loops while never clipping or overlapping the System Tray.
        const availW = container.clientWidth;
        if (availW > 0) {
          const zoneA = dockWrap.querySelector<HTMLElement>('[data-dock-zone="a"]');
          const zoneB = dockWrap.querySelector<HTMLElement>('[data-dock-zone="b"]');
          const zoneC = dockWrap.querySelector<HTMLElement>('[data-dock-zone="c"]');
          const wA = zoneA?.offsetWidth || 0;
          const wB = zoneB?.offsetWidth || 0;
          const wC = zoneC?.offsetWidth || 0;
          const sumW = wA + wB + wC + 56;
          const symmetricCenterW =
            wB > 0 ? wB + 2 * Math.max(wA, wC) + 56 : sumW;
          const virtualW = Math.max(920, sumW, symmetricCenterW);
          const fitScale = Math.max(0.28, Math.min(0.74, availW / virtualW));
          setScale(Number(fitScale.toFixed(2)));
        }
        return;
      }
      const availW = container.clientWidth - 32;
      const dockW = dockWrap.scrollWidth || dockWrap.offsetWidth || 400;
      if (dockW > 0 && availW > 0) {
        const fitScale = Math.min(0.85, availW / dockW);
        setScale(Math.max(0.26, Number(fitScale.toFixed(2))));
      }
    };

    updateScale();
    const obs = new ResizeObserver(updateScale);
    obs.observe(container);
    obs.observe(dockWrap);
    dockWrap.querySelectorAll<HTMLElement>("[data-dock-zone]").forEach((z) => {
      obs.observe(z);
    });
    return () => obs.disconnect();
  }, [config]);

  // In preview mode, keep custom modules compact as specified in Artboard 86 so the preview stays clean
  const previewConfig: NavbarConfig = {
    ...config,
    position: "bottom",
  };

  return (
    <div
      className={`shrink-0 px-6 pt-3 pb-3 border-b ${
        isLightMode
          ? "bg-[#F4F5F7] border-black/[0.08]"
          : "bg-[#0D0E12] border-white/[0.08]"
      }`}
    >
      <div
        ref={containerRef}
        style={{
          background:
            "radial-gradient(ellipse at 50% 120%, #173a7a 0%, #0e1320 60%, #0b0e17 100%)",
        }}
        className={`relative w-full h-[134px] rounded-[16px] border overflow-hidden flex items-end justify-center select-none ${
          isLightMode
            ? "border-black/15 shadow-md"
            : "border-white/[0.08] shadow-[0_8px_24px_rgba(0,0,0,0.45)]"
        }`}
      >
        {/* Subtle Desktop Window Mockup (Artboard 83 & 86) */}
        <div
          aria-hidden="true"
          className="absolute left-1/2 -translate-x-1/2 top-[14px] w-[300px] h-[64px] rounded-t-[10px] bg-[#151821] border border-[#20242f] border-b-0 pointer-events-none"
        >
          <div className="flex gap-1 px-2.5 py-2">
            <span className="w-[5px] h-[5px] rounded-full bg-[#2a2f3d]" />
            <span className="w-[5px] h-[5px] rounded-full bg-[#2a2f3d]" />
            <span className="w-[5px] h-[5px] rounded-full bg-[#2a2f3d]" />
          </div>
          <div className="px-3.5 py-0.5 flex flex-col gap-[7px]">
            <div className="h-1 w-[60%] rounded bg-[#1d212c]" />
            <div className="h-1 w-[80%] rounded bg-[#1d212c]" />
          </div>
        </div>

        {/* Top-Left LIVE PREVIEW Badge */}
        <span className="navbar-preview-dark absolute left-3 top-2.5 text-[10px] font-semibold tracking-[0.14em] text-[#8db8ff] inline-flex items-center gap-1.5 z-10">
          <span
            className={`w-1.5 h-1.5 rounded-full ${
              !isProLocked && config.enabled ? "bg-[#22c55e]" : "bg-zinc-500"
            }`}
          />
          {isProLocked ? "LIVE PREVIEW · PRO" : "LIVE PREVIEW"}
        </span>

        {/* Top-Right Status Summary */}
        <span className="navbar-preview-dark absolute right-3 top-2.5 text-[10px] font-medium text-[#8a8fa0] z-10">
          {isFullWidth
            ? `${shapeLabel} · ${positionLabel} · ${alignLabel}`
            : `${shapeLabel} · ${positionLabel} · ${config.cornerRadius}px`}
        </span>

        {/* Scaled Dock Container */}
        <div
          style={
            isFullWidth
              ? {
                  width: `${(100 / Math.max(0.25, scale)).toFixed(2)}%`,
                  transform: `scale(${scale})`,
                  transformOrigin: "bottom center",
                  marginBottom: "0px",
                }
              : {
                  transform: `scale(${scale})`,
                  transformOrigin: "bottom center",
                  marginBottom: config.shape === "anchored" ? "0px" : "10px",
                }
          }
          className="relative z-10 flex justify-center shrink-0"
        >
          <div
            ref={dockWrapRef}
            className={`pointer-events-none ${isFullWidth ? "w-full shrink-0" : "w-max shrink-0"}`}
          >
            <NavbarDock config={previewConfig} isPreview={true} />
          </div>
        </div>
      </div>
    </div>
  );
};

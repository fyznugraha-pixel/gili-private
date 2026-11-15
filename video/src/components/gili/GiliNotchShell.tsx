import React from "react";
import { GiliThemeMode, GILI_NOTCH_SIZES, GILI_SURFACE_MODES } from "../../theme/tokens";
import { GiliNotchSurface } from "./GiliNotchSurface";
import { clampedInterpolate } from "../../theme/timing";

export type NotchVisualState =
  | "compact"
  | "idle"
  | "hover"
  | "expanded"
  | "ai_chat"
  | "quick_todo"
  | "quick_note"
  | "quick_ai"
  | "water_toast";

interface GiliNotchShellProps {
  visualState: NotchVisualState;
  morphFromState?: NotchVisualState;
  morphProgress?: number;
  theme?: GiliThemeMode;
  isIsland?: boolean;
  isLightMode?: boolean;
  liquidBlurOverride?: number;
  ambientImageUrl?: string | null;
  surfaceTone?: "default" | "drag_over";
  scale?: number;
  widthOverride?: number;
  heightOverride?: number;
  children?: React.ReactNode;
}

function resolveStateDimensions(state: NotchVisualState): { width: number; height: number } {
  switch (state) {
    case "compact":
      return { width: GILI_NOTCH_SIZES.compact.width, height: GILI_NOTCH_SIZES.compact.height };
    case "idle":
      return { width: GILI_NOTCH_SIZES.idle.width, height: GILI_NOTCH_SIZES.idle.height };
    case "hover":
      return { width: GILI_NOTCH_SIZES.hover.width, height: GILI_NOTCH_SIZES.hover.height };
    case "expanded":
      return {
        width: GILI_NOTCH_SIZES.expanded.width,
        height: GILI_NOTCH_SIZES.expanded.height,
      };
    case "ai_chat":
      return {
        width: GILI_NOTCH_SIZES.expanded.width,
        height: 430,
      };
    case "quick_todo":
      return {
        width: GILI_NOTCH_SIZES.quickTodo.width,
        height: GILI_NOTCH_SIZES.quickTodo.heightExpanded,
      };
    case "quick_note":
      return {
        width: 520,
        height: 156,
      };
    case "quick_ai":
      return {
        width: GILI_NOTCH_SIZES.quickAiChat.width,
        height: GILI_NOTCH_SIZES.quickAiChat.heightIdle,
      };
    case "water_toast":
      return {
        width: GILI_NOTCH_SIZES.waterToast.width,
        height: GILI_NOTCH_SIZES.waterToast.height,
      };
  }
}

export const GiliNotchShell: React.FC<GiliNotchShellProps> = ({
  visualState,
  morphFromState,
  morphProgress = 1,
  theme = "solid",
  isIsland = false,
  isLightMode = false,
  liquidBlurOverride,
  ambientImageUrl = null,
  surfaceTone = "default",
  scale = 1,
  widthOverride,
  heightOverride,
  children,
}) => {
  const targetDims = resolveStateDimensions(visualState);
  const fromDims = morphFromState ? resolveStateDimensions(morphFromState) : targetDims;
  const t = Math.max(0, Math.min(1, morphProgress));

  const width =
    widthOverride ?? Math.round(fromDims.width + (targetDims.width - fromDims.width) * t);
  const height =
    heightOverride ?? Math.round(fromDims.height + (targetDims.height - fromDims.height) * t);

  const isExpanded =
    visualState === "expanded" ||
    visualState === "ai_chat" ||
    visualState === "quick_todo" ||
    visualState === "quick_note" ||
    visualState === "quick_ai" ||
    width >= 400;
  const isHover = visualState === "hover";
  const surfaceTokens = GILI_SURFACE_MODES[theme];
  const effectiveBlurPx = liquidBlurOverride ?? surfaceTokens.blurPx;
  const effectiveBackdrop =
    liquidBlurOverride !== undefined
      ? `blur(${liquidBlurOverride}px) saturate(180%)`
      : surfaceTokens.backdropFilter;

  const bothWide = fromDims.width >= 380 && targetDims.width >= 380;
  const contentOpacity =
    visualState === "compact"
      ? 0
      : morphFromState && morphFromState !== visualState
      ? bothWide
        ? clampedInterpolate(t, [0, 0.35], [0.78, 1])
        : clampedInterpolate(t, [0.18, 0.72], [0.15, 1])
      : 1;

  return (
    <div
      style={{
        position: "relative",
        width: Math.round(width * scale),
        height: Math.round(height * scale),
        flexShrink: 0,
      }}
    >
      <div
        style={{
          display: "inline-flex",
          justifyContent: "center",
          alignItems: "flex-start",
          transform: `scale(${scale})`,
          transformOrigin: "top left",
          width,
          height,
        }}
      >
      <div
        id="notch-pill"
        data-position="top"
        data-notch-shape={isIsland ? "island" : "apple"}
        data-theme-mode={surfaceTokens.notchMode}
        data-font-size="medium"
        data-idle-size="normal"
        data-tab-size="compact"
        className="relative flex flex-col overflow-visible text-white select-none"
        style={
          {
            width,
            height,
            "--notch-bg": surfaceTokens.background,
            "--notch-stroke": surfaceTokens.stroke,
            "--notch-blur": effectiveBackdrop,
          } as React.CSSProperties
        }
      >
        <GiliNotchSurface
          width={width}
          height={height}
          isIsland={isIsland}
          isExpanded={isExpanded}
          isHover={isHover}
          position="top"
          notchShape={isIsland ? "island" : "apple"}
          themeMode={surfaceTokens.notchMode}
          isLightMode={isLightMode}
          opacity={surfaceTokens.opacityPercent / 100}
          blur={effectiveBlurPx}
          ambientImageUrl={ambientImageUrl}
          surfaceTone={surfaceTone}
        />

        <div
          className="relative z-10 w-full h-full flex flex-col overflow-hidden"
          style={{
            borderRadius: isIsland
              ? isExpanded
                ? 32
                : Math.min(height / 2, 18)
              : isExpanded
              ? "0 0 32px 32px"
              : "0 0 14px 14px",
            opacity: contentOpacity,
          }}
        >
          {children}
        </div>
      </div>
    </div>
    </div>
  );
};

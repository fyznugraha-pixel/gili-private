import React, { useId } from "react";
import {
  buildNotchOutlinePath,
  buildNotchPath,
  getNotchSurfaceMetrics,
  NotchPathParams,
  NotchPosition,
} from "../../../../src/utils/notchGeometry";
import { computeCalibratedGlassPalette } from "../../../../src/utils/frostedGlass";
import { hexToRgba } from "../../../../src/utils/colorUtils";

export type NotchShape = "apple" | "island";

interface GiliNotchSurfaceProps {
  width: number;
  height: number;
  isIsland: boolean;
  isExpanded?: boolean;
  isHover?: boolean;
  position?: NotchPosition;
  notchShape?: NotchShape;
  themeMode?: "solid" | "glass" | "clear";
  isLightMode?: boolean;
  opacity?: number;
  blur?: number;
  customColor?: string | null;
  ambientImageUrl?: string | null;
  surfaceTone?: "default" | "drag_over";
}

export const GiliNotchSurface: React.FC<GiliNotchSurfaceProps> = ({
  width,
  height,
  isIsland,
  isExpanded = false,
  position = "top",
  notchShape = "apple",
  themeMode = "solid",
  isLightMode = false,
  opacity = themeMode === "solid" ? 1 : 0.78,
  blur = themeMode === "solid" ? 0 : 68,
  customColor = null,
  ambientImageUrl = null,
  surfaceTone = "default",
}) => {
  const uid = useId().replace(/:/g, "");
  const isBottom = position === "bottom";
  const withEars = notchShape === "apple" && !isIsland;

  const progress = isExpanded
    ? 1
    : Math.min(1, Math.max(0, (height - 32) / (120 - 32)));
  const earRadius = withEars
    ? height <= 10
      ? 0
      : Math.round(14 + progress * 10)
    : 0;
  const bottomRadius = isIsland
    ? isExpanded
      ? 32
      : Math.min(height / 2, 18)
    : withEars
    ? Math.round(12 + progress * 12)
    : isExpanded
    ? 32
    : height <= 36
    ? 12
    : 16;
  const topRadius = isIsland ? bottomRadius : 0;

  const pathParams: NotchPathParams = {
    width,
    height,
    earRadius,
    bottomRadius,
    topRadius,
    isIsland,
    isBottom,
    position,
    dpr: 1,
  };

  const { totalW, totalH, offsetLeft, offsetTop } = getNotchSurfaceMetrics(pathParams);
  const fillD = buildNotchPath(pathParams);
  const outlineD = buildNotchOutlinePath(pathParams);

  const glass = computeCalibratedGlassPalette({
    opacity,
    blur,
    isLight: isLightMode,
    customColor,
    isExpanded,
    isTranslucent: themeMode !== "solid",
    isSolidOverride: themeMode === "solid",
  });

  const clipId = `gili-clip-${uid}`;
  const grainId = `gili-grain-${uid}`;
  const grainPatId = `gili-grain-pat-${uid}`;
  const fillGradId = `gili-fill-${uid}`;
  const diffGradId = `gili-diff-${uid}`;
  const specGradId = `gili-spec-${uid}`;
  const rimGradId = `gili-rim-${uid}`;
  const reflGradId = `gili-refl-${uid}`;
  const strokeGradId = `gili-stroke-${uid}`;
  const ambientFilterId = `gili-amb-${uid}`;
  const dragGradId = `gili-drag-${uid}`;

  const baseFill =
    surfaceTone === "drag_over"
      ? `url(#${dragGradId})`
      : customColor
      ? glass.isTranslucent
        ? hexToRgba(customColor, glass.effectiveOpacity)
        : customColor
      : glass.isTranslucent
      ? `url(#${fillGradId})`
      : isLightMode
      ? "rgba(246, 246, 250, 0.96)"
      : "rgb(0, 0, 0)";

  const strokeColor =
    surfaceTone === "drag_over"
      ? "rgba(34, 211, 238, 0.78)"
      : glass.isTranslucent
      ? `url(#${strokeGradId})`
      : isLightMode
      ? "rgba(0, 0, 0, 0.14)"
      : "rgba(255, 255, 255, 0.12)";

  const backdropCss =
    glass.isTranslucent && glass.effectiveBlur > 0
      ? `blur(${Math.round(glass.blurRatio * 36)}px) saturate(210%)`
      : "none";

  return (
    <div
      className="pointer-events-none select-none overflow-visible"
      style={{
        position: "absolute",
        top: offsetTop,
        left: offsetLeft,
        width: totalW,
        height: totalH,
        zIndex: 0,
      }}
    >
      {glass.isTranslucent && backdropCss !== "none" && (
        <div
          style={{
            position: "absolute",
            inset: 0,
            clipPath: `url(#${clipId})`,
            WebkitClipPath: `url(#${clipId})`,
            backdropFilter: backdropCss,
            WebkitBackdropFilter: backdropCss,
          }}
        />
      )}

      <svg
        width={totalW}
        height={totalH}
        viewBox={`0 0 ${totalW} ${totalH}`}
        style={{ position: "absolute", inset: 0, overflow: "visible" }}
        shapeRendering="geometricPrecision"
      >
        <defs>
          <clipPath id={clipId} clipPathUnits="userSpaceOnUse">
            <path d={fillD} />
          </clipPath>

          {ambientImageUrl && (
            <filter id={ambientFilterId} x="-35%" y="-35%" width="170%" height="170%">
              <feGaussianBlur stdDeviation="34" edgeMode="duplicate" />
              <feColorMatrix type="saturate" values="1.85" />
            </filter>
          )}

          {glass.isTranslucent && glass.effectiveBlur > 0 && (
            <>
              <filter id={grainId} x="0%" y="0%" width="100%" height="100%">
                <feTurbulence
                  type="fractalNoise"
                  baseFrequency="0.82"
                  numOctaves="3"
                  stitchTiles="stitch"
                  result="noise"
                />
                <feColorMatrix
                  type="matrix"
                  values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0.085 0"
                  in="noise"
                />
              </filter>
              <pattern id={grainPatId} patternUnits="userSpaceOnUse" width="64" height="64">
                <rect width="64" height="64" filter={`url(#${grainId})`} />
              </pattern>
            </>
          )}

          <linearGradient id={dragGradId} x1="0%" y1="0%" x2="100%" y2="0%">
            <stop offset="0%" stopColor="rgba(8, 51, 68, 0.96)" />
            <stop offset="50%" stopColor="rgba(12, 74, 110, 0.94)" />
            <stop offset="100%" stopColor="rgba(8, 51, 68, 0.96)" />
          </linearGradient>

          <linearGradient id={fillGradId} x1="0%" y1="0%" x2="0%" y2="100%">
            <stop
              offset="0%"
              stopColor={
                isLightMode
                  ? `rgba(255, 255, 255, ${glass.lightStop0})`
                  : `rgba(24, 24, 34, ${glass.darkStop0})`
              }
            />
            <stop
              offset="45%"
              stopColor={
                isLightMode
                  ? `rgba(246, 246, 250, ${glass.lightStop1})`
                  : `rgba(16, 16, 24, ${glass.darkStop1})`
              }
            />
            <stop
              offset="100%"
              stopColor={
                isLightMode
                  ? `rgba(235, 235, 242, ${glass.lightStop2})`
                  : `rgba(10, 10, 15, ${glass.darkStop2})`
              }
            />
          </linearGradient>

          <linearGradient id={diffGradId} x1="0%" y1="0%" x2="0%" y2="100%">
            <stop
              offset="0%"
              stopColor={
                isLightMode
                  ? `rgba(240, 240, 248, ${glass.diffLightTop})`
                  : `rgba(18, 18, 24, ${glass.diffDarkTop})`
              }
            />
            <stop
              offset="100%"
              stopColor={
                isLightMode
                  ? `rgba(224, 224, 236, ${glass.diffLightBot})`
                  : `rgba(10, 10, 16, ${glass.diffDarkBot})`
              }
            />
          </linearGradient>

          <radialGradient id={specGradId} cx="50%" cy="0%" r="85%">
            <stop offset="0%" stopColor="rgba(255, 255, 255, 0.14)" />
            <stop offset="35%" stopColor="rgba(255, 255, 255, 0.03)" />
            <stop offset="100%" stopColor="rgba(255, 255, 255, 0)" />
          </radialGradient>

          <linearGradient id={rimGradId} x1="0%" y1="0%" x2="100%" y2="0%">
            <stop offset="0%" stopColor="rgba(255, 255, 255, 0)" />
            <stop offset="25%" stopColor="rgba(255, 255, 255, 0.20)" />
            <stop offset="50%" stopColor="rgba(255, 255, 255, 0.40)" />
            <stop offset="75%" stopColor="rgba(255, 255, 255, 0.20)" />
            <stop offset="100%" stopColor="rgba(255, 255, 255, 0)" />
          </linearGradient>

          <radialGradient id={reflGradId} cx="96%" cy={isBottom ? "8%" : "92%"} r="32%">
            <stop offset="0%" stopColor="rgba(255, 255, 255, 0.14)" />
            <stop offset="50%" stopColor="rgba(255, 255, 255, 0.03)" />
            <stop offset="100%" stopColor="rgba(255, 255, 255, 0)" />
          </radialGradient>

          <linearGradient id={strokeGradId} x1="0%" y1="0%" x2="100%" y2="100%">
            <stop
              offset="0%"
              stopColor={isLightMode ? "rgba(255, 255, 255, 0.85)" : "rgba(255, 255, 255, 0.38)"}
            />
            <stop
              offset="35%"
              stopColor={isLightMode ? "rgba(255, 255, 255, 0.25)" : "rgba(255, 255, 255, 0.14)"}
            />
            <stop
              offset="70%"
              stopColor={isLightMode ? "rgba(255, 255, 255, 0.40)" : "rgba(255, 255, 255, 0.08)"}
            />
            <stop
              offset="100%"
              stopColor={isLightMode ? "rgba(255, 255, 255, 0.80)" : "rgba(255, 255, 255, 0.38)"}
            />
          </linearGradient>
        </defs>

        <path d={fillD} fill={baseFill} />

        <g clipPath={`url(#${clipId})`}>
          {glass.isTranslucent && (
            <>
              {glass.effectiveBlur > 0 && (
                <rect width="100%" height="100%" fill={`url(#${diffGradId})`} />
              )}
              {glass.effectiveBlur > 0 && (
                <rect
                  width="100%"
                  height="100%"
                  fill={`url(#${grainPatId})`}
                  opacity={glass.grainOpacity}
                />
              )}
              <rect width="100%" height="100%" fill={`url(#${specGradId})`} />
              <rect
                x="0"
                y={isBottom ? totalH - 1 : 0}
                width="100%"
                height="1"
                fill={`url(#${rimGradId})`}
                opacity={glass.rimOpacity}
              />
              <rect
                width="100%"
                height="100%"
                fill={`url(#${reflGradId})`}
                opacity={glass.reflectionOpacity}
              />
            </>
          )}

          {!glass.isTranslucent && isIsland && (
            <rect
              x="0"
              y={isBottom ? totalH - 1 : 0}
              width="100%"
              height="1"
              fill={`url(#${rimGradId})`}
              opacity={isLightMode ? 0.25 : 0.4}
            />
          )}

          {ambientImageUrl && (
            <image
              href={ambientImageUrl}
              x="-20%"
              y="-20%"
              width="140%"
              height="140%"
              preserveAspectRatio="xMidYMid slice"
              filter={`url(#${ambientFilterId})`}
              opacity={glass.isTranslucent ? 0.55 : 0.45}
            />
          )}

          {surfaceTone === "drag_over" && (
            <rect width="100%" height="100%" fill={`url(#${dragGradId})`} />
          )}
        </g>

        <path
          d={outlineD}
          fill="none"
          stroke={strokeColor}
          strokeWidth={1}
          vectorEffect="non-scaling-stroke"
        />
      </svg>
    </div>
  );
};

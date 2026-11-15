import React from "react";
import { AbsoluteFill, useCurrentFrame } from "remotion";
import { clampedInterpolate } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";

interface CameraStageProps {
  children: React.ReactNode;
  zoomFrom?: number;
  zoomTo?: number;
  panXFrom?: number;
  panXTo?: number;
  panYFrom?: number;
  panYTo?: number;
  durationFrames?: number;
  transformOrigin?: string;
}

export const CameraStage: React.FC<CameraStageProps> = ({
  children,
  zoomFrom = 1,
  zoomTo = 1,
  panXFrom = 0,
  panXTo = 0,
  panYFrom = 0,
  panYTo = 0,
  durationFrames = 120,
  transformOrigin = "50% 50%",
}) => {
  const frame = useCurrentFrame();
  const scale =
    zoomFrom === zoomTo
      ? zoomFrom
      : clampedInterpolate(frame, [0, durationFrames], [zoomFrom, zoomTo]);
  const translateX =
    panXFrom === panXTo
      ? panXFrom
      : clampedInterpolate(frame, [0, durationFrames], [panXFrom, panXTo]);
  const translateY =
    panYFrom === panYTo
      ? panYFrom
      : clampedInterpolate(frame, [0, durationFrames], [panYFrom, panYTo]);

  return (
    <AbsoluteFill
      style={{
        transform: `translate3d(${translateX}px, ${translateY}px, 0) scale(${scale})`,
        transformOrigin,
      }}
    >
      {children}
    </AbsoluteFill>
  );
};

interface ScreenFrameProps {
  layout: VideoLayoutMode;
  children: React.ReactNode;
  showSafeZoneDebug?: boolean;
  className?: string;
}

export const ScreenFrame: React.FC<ScreenFrameProps> = ({
  layout,
  children,
  showSafeZoneDebug = false,
  className = "",
}) => {
  const preset = getLayoutPreset(layout);
  const { safeZone } = preset;

  return (
    <AbsoluteFill className={className}>
      <div
        style={{
          position: "absolute",
          top: safeZone.top,
          left: safeZone.left,
          width: safeZone.contentWidth,
          height: safeZone.contentHeight,
          display: "flex",
          flexDirection: "column",
        }}
      >
        {children}
      </div>

      {showSafeZoneDebug && (
        <div
          style={{
            position: "absolute",
            top: safeZone.top,
            left: safeZone.left,
            width: safeZone.contentWidth,
            height: safeZone.contentHeight,
            border: "1.5px dashed rgba(56, 189, 248, 0.55)",
            borderRadius: 18,
            pointerEvents: "none",
          }}
        />
      )}
    </AbsoluteFill>
  );
};

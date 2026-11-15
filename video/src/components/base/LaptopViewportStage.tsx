import React from "react";
import { LaptopScreenFrame } from "./LaptopScreenFrame";
import { WallpaperVariant } from "./GiliWallpaper";
import { clampedInterpolate } from "../../theme/timing";

interface LaptopViewportStageProps {
  width: number;
  height: number;
  baseScale: number;
  zoom?: number;
  panX?: number;
  panY?: number;
  wallpaper?: WallpaperVariant;
  wallpaperMix?: number;
  showMockWorkspace?: boolean;
  desktopContentSlot?: React.ReactNode;
  notchSlot?: React.ReactNode;
  dockSlot?: React.ReactNode;
  dockBottomOffset?: number;
  cursorSlot?: React.ReactNode;
  framed?: boolean;
}

export const LaptopViewportStage: React.FC<LaptopViewportStageProps> = ({
  width,
  height,
  baseScale,
  zoom = 1,
  panX = 0,
  panY = 0,
  wallpaper = "darkSapphire",
  wallpaperMix,
  showMockWorkspace = true,
  desktopContentSlot,
  notchSlot,
  dockSlot,
  dockBottomOffset = 0,
  cursorSlot,
  framed = true,
}) => {
  const frameBorderAlpha = framed ? clampedInterpolate(zoom, [1.03, 1.15], [0, 0.085]) : 0;

  return (
    <div
      style={{
        position: "relative",
        width,
        height,
        overflow: framed && zoom > 1.02 ? "hidden" : "visible",
        borderRadius: 20,
        border: frameBorderAlpha > 0.002 ? `1px solid rgba(255, 255, 255, ${frameBorderAlpha})` : "none",
        backgroundColor: "transparent",
        display: "flex",
        alignItems: "center",
        justifyContent: "center",
      }}
    >
      <div
        style={{
          translate: `${panX}px ${panY}px`,
          scale: `${zoom}`,
          transformOrigin: "center center",
        }}
      >
        <LaptopScreenFrame
          screenWidth={1080}
          screenHeight={640}
          scale={baseScale}
          wallpaper={wallpaper}
          wallpaperMix={wallpaperMix}
          showMockWorkspace={showMockWorkspace}
          desktopContentSlot={desktopContentSlot}
          notchSlot={notchSlot}
          dockSlot={dockSlot}
          dockBottomOffset={dockBottomOffset}
          cursorSlot={cursorSlot}
        />
      </div>
    </div>
  );
};

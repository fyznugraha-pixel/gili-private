import React from "react";
import { AbsoluteFill, useCurrentFrame } from "remotion";
import { clampedInterpolate } from "../../theme/timing";

export type WallpaperVariant = "obsidian" | "darkSapphire" | "vibrantLiquid";

interface GiliWallpaperProps {
  variant?: WallpaperVariant;
  intensity?: number;
  vibrantMix?: number;
}

export const GiliWallpaper: React.FC<GiliWallpaperProps> = ({
  variant = "darkSapphire",
  intensity = 1,
  vibrantMix,
}) => {
  const frame = useCurrentFrame();
  const driftX = clampedInterpolate(frame, [0, 600], [-28, 36]);
  const driftY = clampedInterpolate(frame, [0, 600], [18, -24]);
  const showSapphire = vibrantMix !== undefined ? vibrantMix < 0.99 : variant === "darkSapphire";
  const showVibrant = vibrantMix !== undefined ? vibrantMix > 0.01 : variant === "vibrantLiquid";
  const vibrantOpacity = vibrantMix !== undefined ? Math.max(0, Math.min(1, vibrantMix)) : 1;

  return (
    <AbsoluteFill
      style={{
        backgroundColor: "#06080f",
        overflow: "hidden",
      }}
    >
      {showSapphire && (
        <>
          <div
            style={{
              position: "absolute",
              inset: 0,
              background:
                "radial-gradient(110% 75% at 50% 8%, rgba(37, 99, 235, 0.28) 0%, rgba(15, 23, 42, 0.72) 48%, #05070c 100%)",
              opacity: intensity,
            }}
          />
          <div
            style={{
              position: "absolute",
              width: "78%",
              height: "46%",
              left: "11%",
              top: "18%",
              borderRadius: "9999px",
              transform: `translate(${driftX}px, ${driftY}px)`,
              background:
                "radial-gradient(circle, rgba(56, 130, 246, 0.34) 0%, rgba(167, 139, 250, 0.16) 46%, transparent 74%)",
              filter: "blur(68px)",
              opacity: intensity,
            }}
          />
        </>
      )}

      {showVibrant && (
        <div style={{ position: "absolute", inset: 0, opacity: vibrantOpacity }}>
          <div
            style={{
              position: "absolute",
              inset: 0,
              background:
                "linear-gradient(155deg, #0b1124 0%, #151435 38%, #0b1a28 72%, #070b14 100%)",
            }}
          />
          <div
            style={{
              position: "absolute",
              width: "85%",
              height: "42%",
              left: "-12%",
              top: "14%",
              borderRadius: "9999px",
              transform: `translate(${driftX * 1.4}px, ${driftY}px)`,
              background:
                "radial-gradient(circle, rgba(56, 189, 248, 0.45) 0%, rgba(56, 130, 246, 0.24) 55%, transparent 78%)",
              filter: "blur(72px)",
              opacity: 0.9 * intensity,
            }}
          />
          <div
            style={{
              position: "absolute",
              width: "82%",
              height: "40%",
              right: "-10%",
              bottom: "16%",
              borderRadius: "9999px",
              transform: `translate(${-driftX}px, ${-driftY}px)`,
              background:
                "radial-gradient(circle, rgba(168, 85, 247, 0.46) 0%, rgba(244, 63, 94, 0.22) 52%, transparent 76%)",
              filter: "blur(74px)",
              opacity: 0.85 * intensity,
            }}
          />
          <div
            style={{
              position: "absolute",
              width: "60%",
              height: "30%",
              left: "20%",
              top: "45%",
              borderRadius: "9999px",
              background:
                "radial-gradient(circle, rgba(20, 184, 166, 0.34) 0%, transparent 70%)",
              filter: "blur(60px)",
              opacity: 0.8 * intensity,
            }}
          />
        </div>
      )}

      {variant === "obsidian" && (
        <div
          style={{
            position: "absolute",
            inset: 0,
            background:
              "radial-gradient(80% 55% at 50% 0%, rgba(30, 41, 59, 0.32) 0%, #05060a 68%)",
          }}
        />
      )}

      <div className="bg-noise absolute inset-0" />
    </AbsoluteFill>
  );
};

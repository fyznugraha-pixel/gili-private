import React, { useMemo } from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { MiniPlayerBackground } from "../../../../src/components/miniplayer/MiniPlayerBackground";
import { MiniPlayerBarMode } from "../../../../src/components/miniplayer/MiniPlayerBarMode";
import { MiniPlayerCardMode } from "../../../../src/components/miniplayer/MiniPlayerCardMode";
import {
  DEMO_MINIPLAYER_LYRICS,
  DEMO_MINIPLAYER_MEDIA,
} from "../../shims/giliDemoFixtures";
import { GiliThemeMode } from "../../theme/tokens";
import { useGiliDelayRender } from "./GiliNativeHost";

interface GiliMiniPlayerShowcaseProps {
  mode?: "bar" | "card";
  theme?: GiliThemeMode;
  tintColor?: string;
  scale?: number;
  secondsOffset?: number;
}

export const GiliMiniPlayerShowcase: React.FC<GiliMiniPlayerShowcaseProps> = ({
  mode = "card",
  theme = "liquid",
  tintColor = "#1d3560",
  scale = 1,
  secondsOffset = 42,
}) => {
  useGiliDelayRender(`MiniPlayer-${mode}-${theme}`, 80);
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();

  const liveMedia = useMemo(
    () => ({
      ...DEMO_MINIPLAYER_MEDIA,
      position: Math.min(180, secondsOffset + frame / fps),
    }),
    [secondsOffset, frame, fps]
  );

  const shellW = mode === "card" ? 380 : 440;
  const shellH = mode === "card" ? 298 : 88;
  const shellRadius = mode === "card" ? 20 : 24;

  return (
    <div
      style={{
        width: Math.round(shellW * scale),
        height: Math.round(shellH * scale),
        flexShrink: 0,
      }}
    >
      <div
        className={`relative box-border overflow-hidden select-none ${
          theme === "solid" ? "border border-white/[0.09]" : "border border-white/[0.18]"
        }`}
        style={{
          width: shellW,
          height: shellH,
          borderRadius: shellRadius,
          transform: `scale(${scale})`,
          transformOrigin: "top left",
          backdropFilter: theme === "liquid" ? "blur(28px) saturate(180%)" : undefined,
          WebkitBackdropFilter: theme === "liquid" ? "blur(28px) saturate(180%)" : undefined,
          boxShadow: "0 24px 56px rgba(0, 0, 0, 0.56)",
        }}
      >
        <MiniPlayerBackground
          thumbnail={DEMO_MINIPLAYER_MEDIA.thumbnail || null}
          tintColor={tintColor}
          theme={theme}
        />

        <div className="relative z-10 w-full h-full flex flex-col justify-start overflow-hidden">
          {mode === "card" ? (
            <MiniPlayerCardMode
              media={liveMedia}
              lyrics={DEMO_MINIPLAYER_LYRICS}
              theme={theme}
              tintColor={tintColor}
              showToolbar={false}
              toolbarNode={null}
            />
          ) : (
            <MiniPlayerBarMode
              media={liveMedia}
              lyrics={DEMO_MINIPLAYER_LYRICS}
              theme={theme}
              tintColor={tintColor}
              showToolbar={false}
              toolbarNode={null}
            />
          )}
        </div>
      </div>
    </div>
  );
};

import React from "react";
import {
  AbsoluteFill,
  Easing,
  Interactive,
  interpolate,
  useCurrentFrame,
  useVideoConfig,
} from "remotion";
import { V0CalibrationCard } from "../components/V0CalibrationCard";
import { interFontFamily } from "../theme/fonts";
import { GILI_VIDEO_TOKENS } from "../theme/tokens";

export type V0TestProps = {
  readonly headline: string;
  readonly subtitle: string;
};

export const V0TestScene: React.FC<V0TestProps> = ({ headline, subtitle }) => {
  const frame = useCurrentFrame();
  const { fps, durationInFrames } = useVideoConfig();

  const progressRatio = interpolate(
    frame,
    [0, durationInFrames - 1],
    [0, 1],
    {
      extrapolateLeft: "clamp",
      extrapolateRight: "clamp",
      easing: Easing.bezier(0.22, 1, 0.36, 1),
    },
  );
  const secondsText = (frame / fps).toFixed(2);

  return (
    <AbsoluteFill
      style={{
        backgroundColor: GILI_VIDEO_TOKENS.bgCanvas,
        fontFamily: interFontFamily,
        padding: `${GILI_VIDEO_TOKENS.safeAreaY}px ${GILI_VIDEO_TOKENS.safeAreaX}px`,
        display: "flex",
        flexDirection: "column",
        justifyContent: "space-between",
      }}
    >
      <div
        style={{
          display: "flex",
          alignItems: "center",
          justifyContent: "space-between",
        }}
      >
        <Interactive.Div
          name="Notch Capsule"
          style={{
            height: 56,
            padding: "0 24px",
            borderRadius: GILI_VIDEO_TOKENS.radiusCapsule,
            backgroundColor: GILI_VIDEO_TOKENS.surfaceSolid,
            border: `1px solid ${GILI_VIDEO_TOKENS.borderHairline}`,
            display: "flex",
            alignItems: "center",
            gap: 14,
            scale: interpolate(frame, [0, 0.45 * fps], [0.94, 1], {
              extrapolateLeft: "clamp",
              extrapolateRight: "clamp",
              easing: Easing.bezier(0.22, 1, 0.36, 1),
              output: "perceptual-scale",
            }),
          }}
        >
          <span
            style={{
              width: 10,
              height: 10,
              borderRadius: GILI_VIDEO_TOKENS.radiusPill,
              backgroundColor: GILI_VIDEO_TOKENS.statusOk,
            }}
          />
          <span
            style={{
              fontSize: 24,
              fontWeight: 600,
              color: GILI_VIDEO_TOKENS.textPrimary,
            }}
          >
            Gili V0 Kalibrasi
          </span>
        </Interactive.Div>

        <div
          style={{
            fontSize: 24,
            fontWeight: 500,
            color: GILI_VIDEO_TOKENS.textMuted,
            fontVariantNumeric: "tabular-nums",
          }}
        >
          1920x1080 · {fps} fps · {secondsText}s / 3.00s
        </div>
      </div>

      <div style={{ display: "flex", flexDirection: "column", gap: 24 }}>
        <Interactive.Div
          name="Headline"
          style={{
            fontSize: 88,
            fontWeight: 700,
            lineHeight: 1.08,
            letterSpacing: "-0.03em",
            color: GILI_VIDEO_TOKENS.textPrimary,
            opacity: interpolate(frame, [0, 0.4 * fps], [0, 1], {
              extrapolateLeft: "clamp",
              extrapolateRight: "clamp",
              easing: Easing.bezier(0.22, 1, 0.36, 1),
            }),
            translate: interpolate(
              frame,
              [0, 0.45 * fps],
              ["0px 24px", "0px 0px"],
              {
                extrapolateLeft: "clamp",
                extrapolateRight: "clamp",
                easing: Easing.bezier(0.22, 1, 0.36, 1),
              },
            ),
          }}
        >
          {headline}
        </Interactive.Div>

        <Interactive.Div
          name="Subtitle"
          style={{
            fontSize: 44,
            fontWeight: 400,
            lineHeight: 1.3,
            color: GILI_VIDEO_TOKENS.textMuted,
            opacity: interpolate(frame, [0.15 * fps, 0.55 * fps], [0, 1], {
              extrapolateLeft: "clamp",
              extrapolateRight: "clamp",
              easing: Easing.bezier(0.22, 1, 0.36, 1),
            }),
          }}
        >
          {subtitle}
        </Interactive.Div>
      </div>

      <div style={{ display: "flex", flexDirection: "column", gap: 28 }}>
        <div style={{ display: "flex", gap: 20 }}>
          <V0CalibrationCard
            label="Inter 400"
            weight={400}
            sample="Notch agQ 0123"
            enterDelayFrames={10}
          />
          <V0CalibrationCard
            label="Inter 500"
            weight={500}
            sample="Dock agQ 4567"
            enterDelayFrames={18}
          />
          <V0CalibrationCard
            label="Inter 600"
            weight={600}
            sample="Solid agQ 8901"
            enterDelayFrames={26}
          />
          <V0CalibrationCard
            label="Inter 700"
            weight={700}
            sample="Liquid agQ 2026"
            enterDelayFrames={34}
          />
        </div>

        <div
          style={{
            height: 6,
            borderRadius: GILI_VIDEO_TOKENS.radiusPill,
            backgroundColor: GILI_VIDEO_TOKENS.surfaceElevated,
            overflow: "hidden",
          }}
        >
          <div
            style={{
              height: "100%",
              width: `${progressRatio * 100}%`,
              backgroundColor: GILI_VIDEO_TOKENS.accentInk,
              borderRadius: GILI_VIDEO_TOKENS.radiusPill,
            }}
          />
        </div>
      </div>
    </AbsoluteFill>
  );
};

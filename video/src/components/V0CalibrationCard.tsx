import React from "react";
import { Easing, Interactive, interpolate, useCurrentFrame, useVideoConfig } from "remotion";
import { interFontFamily } from "../theme/fonts";
import { GILI_VIDEO_TOKENS } from "../theme/tokens";

type V0CalibrationCardProps = {
  readonly label: string;
  readonly weight: 400 | 500 | 600 | 700;
  readonly sample: string;
  readonly enterDelayFrames: number;
};

export const V0CalibrationCard: React.FC<V0CalibrationCardProps> = ({
  label,
  weight,
  sample,
  enterDelayFrames,
}) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const localFrame = frame - enterDelayFrames;

  return (
    <Interactive.Div
      name={`Specimen ${weight}`}
      style={{
        flex: 1,
        backgroundColor: GILI_VIDEO_TOKENS.surfaceCard,
        border: `1px solid ${GILI_VIDEO_TOKENS.borderHairline}`,
        borderRadius: GILI_VIDEO_TOKENS.radiusCard,
        padding: "28px 32px",
        display: "flex",
        flexDirection: "column",
        gap: 14,
        fontFamily: interFontFamily,
        opacity: interpolate(localFrame, [0, 0.35 * fps], [0, 1], {
          extrapolateLeft: "clamp",
          extrapolateRight: "clamp",
          easing: Easing.bezier(0.22, 1, 0.36, 1),
        }),
        translate: interpolate(
          localFrame,
          [0, 0.4 * fps],
          ["0px 18px", "0px 0px"],
          {
            extrapolateLeft: "clamp",
            extrapolateRight: "clamp",
            easing: Easing.bezier(0.22, 1, 0.36, 1),
          },
        ),
      }}
    >
      <div
        style={{
          fontSize: 22,
          fontWeight: 500,
          color: GILI_VIDEO_TOKENS.textMuted,
          fontVariantNumeric: "tabular-nums",
        }}
      >
        {label}
      </div>
      <div
        style={{
          fontSize: 44,
          fontWeight: weight,
          color: GILI_VIDEO_TOKENS.textPrimary,
          lineHeight: 1.15,
          letterSpacing: "-0.02em",
          fontVariantNumeric: "tabular-nums",
        }}
      >
        {sample}
      </div>
    </Interactive.Div>
  );
};

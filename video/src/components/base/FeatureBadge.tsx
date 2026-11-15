import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { giliSpring } from "../../theme/timing";
import { GILI_ACCENTS, GILI_TYPOGRAPHY } from "../../theme/tokens";

interface FeatureBadgeProps {
  label: string;
  accentColor?: string;
  dot?: boolean;
  delayFrames?: number;
  fontSize?: number;
  alignSelf?: "flex-start" | "center";
}

export const FeatureBadge: React.FC<FeatureBadgeProps> = ({
  label,
  accentColor = GILI_ACCENTS.sapphire,
  dot = false,
  delayFrames = 0,
  fontSize = 18,
  alignSelf = "flex-start",
}) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const effectiveFrame = delayFrames === 0 ? frame + 5 : frame;
  const progress = giliSpring(effectiveFrame, fps, "snappy", delayFrames);

  return (
    <div
      style={{
        alignSelf,
        display: "inline-flex",
        alignItems: "center",
        gap: 10,
        padding: "8px 16px",
        borderRadius: 9999,
        backgroundColor: "rgba(15, 23, 42, 0.72)",
        border: "1px solid rgba(255, 255, 255, 0.16)",
        boxShadow: "0 8px 24px rgba(0, 0, 0, 0.35)",
        fontFamily: GILI_TYPOGRAPHY.fontFamily,
        fontSize,
        fontWeight: 600,
        letterSpacing: "0.04em",
        color: "#f4f4f5",
        opacity: progress,
        transform: `translateY(${(1 - progress) * 14}px) scale(${0.96 + progress * 0.04})`,
      }}
    >
      {dot && (
        <span
          style={{
            width: 8,
            height: 8,
            borderRadius: 9999,
            backgroundColor: accentColor,
            boxShadow: `0 0 12px ${accentColor}`,
            flexShrink: 0,
          }}
        />
      )}
      <span>{label}</span>
    </div>
  );
};

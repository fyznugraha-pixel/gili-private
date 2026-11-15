import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { giliSpring } from "../../theme/timing";
import { GILI_ACCENTS, GILI_TYPOGRAPHY } from "../../theme/tokens";

interface KineticHeadlineProps {
  lines: string[];
  subtitle?: string;
  accentWord?: string;
  accentColor?: string;
  align?: "left" | "center";
  fontSize?: number;
  subtitleSize?: number;
  delayFrames?: number;
}

export const KineticHeadline: React.FC<KineticHeadlineProps> = ({
  lines,
  subtitle,
  accentWord,
  accentColor = GILI_ACCENTS.sapphire,
  align = "left",
  fontSize = 58,
  subtitleSize = 26,
  delayFrames = 0,
}) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const effectiveFrame = delayFrames === 0 ? frame + 5 : frame;

  const subtitleProgress = giliSpring(effectiveFrame, fps, "gentle", delayFrames + lines.length * 4 + 4);

  return (
    <div
      style={{
        display: "flex",
        flexDirection: "column",
        alignItems: align === "center" ? "center" : "flex-start",
        textAlign: align,
        fontFamily: GILI_TYPOGRAPHY.fontFamily,
        gap: 14,
      }}
    >
      <div style={{ display: "flex", flexDirection: "column", gap: 4 }}>
        {lines.map((line, lineIndex) => {
          const progress = giliSpring(effectiveFrame, fps, "smooth", delayFrames + lineIndex * 4);
          const words = line.split(" ");
          return (
            <div
              key={line}
              style={{
                overflow: "hidden",
                paddingBottom: 2,
              }}
            >
              <div
                style={{
                  fontSize,
                  fontWeight: 700,
                  lineHeight: 1.08,
                  letterSpacing: "-0.025em",
                  color: "#f8fafc",
                  opacity: progress,
                  transform: `translateY(${(1 - progress) * 28}px)`,
                }}
              >
                {words.map((word, wordIndex) => {
                  const isHighlighted =
                    Boolean(accentWord) &&
                    word.toLowerCase().includes(accentWord!.toLowerCase());
                  return (
                    <React.Fragment key={`${lineIndex}-${wordIndex}`}>
                      <span
                        style={
                          isHighlighted
                            ? { color: accentColor }
                            : undefined
                        }
                      >
                        {word}
                      </span>
                      {wordIndex < words.length - 1 ? " " : ""}
                    </React.Fragment>
                  );
                })}
              </div>
            </div>
          );
        })}
      </div>

      {subtitle && (
        <div
          style={{
            fontSize: subtitleSize,
            fontWeight: 500,
            lineHeight: 1.38,
            color: "#b9c0cc",
            opacity: subtitleProgress,
            transform: `translateY(${(1 - subtitleProgress) * 14}px)`,
            maxWidth: "36ch",
          }}
        >
          {subtitle}
        </div>
      )}
    </div>
  );
};

import type React from "react";
import type {
  RgbaColor,
  WidgetStyleConfig,
  WidgetVisualStyle,
} from "../../../../services/desktopWidgetsService";
import { computePreviewCardAlpha } from "./hsvColorHelpers";

export interface PreviewThemePresentation {
  outerStyle: React.CSSProperties;
  surfaceStyle: React.CSSProperties;
  progressTrackStyle: React.CSSProperties;
  progressFillRadius: string;
}

export function getThemedPreviewPresentation(
  style: WidgetStyleConfig,
  baseCard: RgbaColor,
  accentCss: string
): PreviewThemePresentation {
  const visualStyle: WidgetVisualStyle = style.visual_style ?? "modern";
  const bgAlpha = computePreviewCardAlpha(style);
  const fillCss = `rgba(${baseCard.r}, ${baseCard.g}, ${baseCard.b}, ${bgAlpha})`;
  const isLightFill = baseCard.r * 0.299 + baseCard.g * 0.587 + baseCard.b * 0.114 > 140;

  if (style.background_mode === "none") {
    return {
      outerStyle: {},
      surfaceStyle: { borderRadius: 26 },
      progressTrackStyle: {
        borderRadius: 999,
        height: 4,
        backgroundColor: "rgba(255,255,255,0.18)",
      },
      progressFillRadius: "999px",
    };
  }

  switch (visualStyle) {
    case "cartoon":
      return {
        outerStyle: {
          borderRadius: 22,
          boxShadow: "5px 5px 0 #06070A",
        },
        surfaceStyle: {
          borderRadius: 22,
          backgroundColor: fillCss,
          border: isLightFill ? "2.8px solid #141418" : "2.8px solid rgba(244,244,248,0.86)",
        },
        progressTrackStyle: {
          borderRadius: 999,
          height: 8,
          backgroundColor: isLightFill ? "rgba(20,20,24,0.12)" : "rgba(255,255,255,0.16)",
          border: isLightFill ? "1.5px solid #141418" : "1.5px solid rgba(244,244,248,0.78)",
        },
        progressFillRadius: "999px",
      };

    case "comic":
      return {
        outerStyle: {
          borderRadius: 6,
          boxShadow: "5px 5px 0 #06070A",
        },
        surfaceStyle: {
          borderRadius: 6,
          backgroundColor: fillCss,
          border: isLightFill ? "2.8px solid #101014" : "2.8px solid rgba(246,242,230,0.86)",
          backgroundImage: `radial-gradient(color-mix(in srgb, ${accentCss} 24%, transparent) 1.2px, transparent 1.2px)`,
          backgroundSize: "8px 8px",
          backgroundPosition: "bottom right",
        },
        progressTrackStyle: {
          borderRadius: 2,
          height: 8,
          backgroundColor: isLightFill ? "rgba(16,16,20,0.12)" : "rgba(255,255,255,0.16)",
          border: isLightFill ? "1.5px solid #101014" : "1.5px solid rgba(246,242,230,0.76)",
        },
        progressFillRadius: "1px",
      };

    case "tech":
      return {
        outerStyle: { position: "relative" },
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          clipPath:
            "polygon(12px 0, calc(100% - 12px) 0, 100% 12px, 100% calc(100% - 12px), calc(100% - 12px) 100%, 12px 100%, 0 calc(100% - 12px), 0 12px)",
          backgroundImage:
            `linear-gradient(to right, color-mix(in srgb, ${accentCss} 10%, transparent) 1px, transparent 1px), linear-gradient(to bottom, color-mix(in srgb, ${accentCss} 10%, transparent) 1px, transparent 1px)`,
          backgroundSize: "18px 18px",
          boxShadow: `inset 0 0 0 1.2px ${accentCss}`,
        },
        progressTrackStyle: {
          borderRadius: 2,
          height: 6,
          backgroundColor: "rgba(255,255,255,0.10)",
          border: `1px solid ${accentCss}`,
        },
        progressFillRadius: "1px",
      };

    case "retro":
      return {
        outerStyle: {},
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          borderTop: isLightFill ? "2px solid #FFFFFF" : "2px solid #787A86",
          borderLeft: isLightFill ? "2px solid #FFFFFF" : "2px solid #787A86",
          borderRight: "2px solid #282828",
          borderBottom: "2px solid #282828",
          boxShadow: isLightFill
            ? "inset 1px 1px 0 #E8E6E0, inset -1px -1px 0 #808080"
            : "inset 1px 1px 0 #4E5260, inset -1px -1px 0 #161820",
        },
        progressTrackStyle: {
          borderRadius: 0,
          height: 8,
          backgroundColor: isLightFill ? "rgba(0,0,0,0.10)" : "rgba(255,255,255,0.12)",
          border: "1px solid #404040",
        },
        progressFillRadius: "0px",
      };

    case "paper":
      return {
        outerStyle: {
          borderRadius: 12,
          boxShadow: "2.5px 3.5px 0 rgba(34,28,20,0.18)",
        },
        surfaceStyle: {
          borderRadius: 12,
          backgroundColor: fillCss,
          border: isLightFill
            ? "1.25px solid rgba(58,51,42,0.28)"
            : "1.25px solid rgba(245,240,228,0.22)",
          backgroundImage: isLightFill
            ? "radial-gradient(rgba(74,66,56,0.18) 1px, transparent 1px)"
            : "radial-gradient(rgba(245,240,228,0.14) 1px, transparent 1px)",
          backgroundSize: "14px 14px",
        },
        progressTrackStyle: {
          borderRadius: 3,
          height: 6,
          backgroundColor: isLightFill ? "rgba(74,66,56,0.12)" : "rgba(245,240,228,0.16)",
          border: isLightFill
            ? "1px solid rgba(74,66,56,0.26)"
            : "1px solid rgba(245,240,228,0.28)",
        },
        progressFillRadius: "2px",
      };

    case "pixel":
      return {
        outerStyle: { filter: "drop-shadow(5px 5px 0 #06070C)" },
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          clipPath:
            "polygon(10px 0, calc(100% - 10px) 0, calc(100% - 10px) 5px, calc(100% - 5px) 5px, calc(100% - 5px) 10px, 100% 10px, 100% calc(100% - 10px), calc(100% - 5px) calc(100% - 10px), calc(100% - 5px) calc(100% - 5px), calc(100% - 10px) calc(100% - 5px), calc(100% - 10px) 100%, 10px 100%, 10px calc(100% - 5px), 5px calc(100% - 5px), 5px calc(100% - 10px), 0 calc(100% - 10px), 0 10px, 5px 10px, 5px 5px, 10px 5px)",
          boxShadow: isLightFill
            ? "inset 0 0 0 3px #090A10, inset 4px 4px 0 3px rgba(255,255,255,0.65), inset -4px -4px 0 3px rgba(0,0,0,0.18)"
            : "inset 0 0 0 3px #7870A6, inset 5px 5px 0 3px rgba(255,255,255,0.16), inset -5px -5px 0 3px rgba(9,10,16,0.72)",
        },
        progressTrackStyle: {
          borderRadius: 0,
          height: 10,
          backgroundColor: isLightFill ? "rgba(9,10,16,0.16)" : "rgba(9,10,16,0.55)",
          border: isLightFill ? "2px solid #090A10" : "2px solid #7870A6",
        },
        progressFillRadius: "0px",
      };

    case "sketch":
      return {
        outerStyle: {
          borderRadius: 7,
          boxShadow: "5px 5px 0 rgba(30,34,44,0.34)",
        },
        surfaceStyle: {
          borderRadius: 7,
          backgroundColor: fillCss,
          border: isLightFill ? "2px solid #1E222C" : "2px solid rgba(232,236,244,0.82)",
          backgroundImage: isLightFill
            ? `repeating-linear-gradient(to bottom, transparent 0 17px, color-mix(in srgb, ${accentCss} 10%, transparent) 17px 18px)`
            : "repeating-linear-gradient(to bottom, transparent 0 17px, rgba(255,255,255,0.07) 17px 18px)",
        },
        progressTrackStyle: {
          borderRadius: 3,
          height: 7,
          backgroundColor: isLightFill ? "rgba(30,34,44,0.10)" : "rgba(255,255,255,0.12)",
          border: isLightFill ? "1.4px solid #1E222C" : "1.4px solid rgba(232,236,244,0.75)",
        },
        progressFillRadius: "2px",
      };

    case "crt":
      return {
        outerStyle: {
          borderRadius: 18,
          boxShadow: "0 4px 14px rgba(0,0,0,0.55), 0 0 0 3px #1D2622",
        },
        surfaceStyle: {
          borderRadius: 18,
          backgroundColor: fillCss,
          border: `1.5px solid ${accentCss}`,
          backgroundImage:
            "repeating-linear-gradient(to bottom, rgba(0,0,0,0.22) 0 1px, transparent 1px 3.5px)",
          boxShadow: `inset 0 0 12px color-mix(in srgb, ${accentCss} 18%, transparent)`,
        },
        progressTrackStyle: {
          borderRadius: 2,
          height: 7,
          backgroundColor: "rgba(0,0,0,0.45)",
          border: `1px solid ${accentCss}`,
        },
        progressFillRadius: "1px",
      };

    case "blueprint":
      return {
        outerStyle: { boxShadow: "3px 4px 0 rgba(4,16,30,0.35)" },
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          border: isLightFill
            ? "1.5px solid rgba(13,59,102,0.82)"
            : "1.5px solid rgba(232,244,255,0.82)",
          backgroundImage: isLightFill
            ? "linear-gradient(to right, rgba(13,59,102,0.12) 1px, transparent 1px), linear-gradient(to bottom, rgba(13,59,102,0.12) 1px, transparent 1px)"
            : "linear-gradient(to right, rgba(232,244,255,0.14) 1px, transparent 1px), linear-gradient(to bottom, rgba(232,244,255,0.14) 1px, transparent 1px)",
          backgroundSize: "16px 16px",
        },
        progressTrackStyle: {
          borderRadius: 0,
          height: 7,
          backgroundColor: isLightFill ? "rgba(13,59,102,0.12)" : "rgba(255,255,255,0.12)",
          border: isLightFill
            ? "1px solid rgba(13,59,102,0.65)"
            : "1px solid rgba(232,244,255,0.65)",
        },
        progressFillRadius: "0px",
      };

    case "chalkboard":
      return {
        outerStyle: {
          borderRadius: 8,
          boxShadow: "3px 4px 0 rgba(5,9,7,0.42)",
        },
        surfaceStyle: {
          borderRadius: 8,
          backgroundColor: fillCss,
          border: "4.5px solid #6E4325",
          boxShadow: "inset 0 0 0 1.5px #2B180C",
        },
        progressTrackStyle: {
          borderRadius: 4,
          height: 7,
          backgroundColor: isLightFill ? "rgba(31,54,40,0.12)" : "rgba(244,246,238,0.14)",
          border: isLightFill
            ? "1.2px solid rgba(31,54,40,0.50)"
            : "1.2px solid rgba(244,246,238,0.50)",
        },
        progressFillRadius: "3px",
      };

    case "newspaper":
      return {
        outerStyle: { boxShadow: "4px 4px 0 rgba(11,11,13,0.45)" },
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          border: isLightFill ? "1.5px solid #141414" : "1.5px solid #ECE7DD",
          boxShadow: isLightFill
            ? "inset 0 4px 0 #141414, inset 0 -2px 0 #141414"
            : "inset 0 4px 0 #ECE7DD, inset 0 -2px 0 #ECE7DD",
        },
        progressTrackStyle: {
          borderRadius: 0,
          height: 7,
          backgroundColor: isLightFill ? "rgba(20,20,20,0.12)" : "rgba(255,255,255,0.15)",
          border: isLightFill ? "1.2px solid #141414" : "1.2px solid #ECE7DD",
        },
        progressFillRadius: "0px",
      };

    case "clay":
      return {
        outerStyle: {
          borderRadius: 24,
          boxShadow: isLightFill
            ? "-4px -4px 10px rgba(255,255,255,0.55), 5px 6px 14px rgba(15,23,42,0.28)"
            : "-3px -3px 8px rgba(255,255,255,0.10), 5px 6px 14px rgba(0,0,0,0.50)",
        },
        surfaceStyle: {
          borderRadius: 24,
          backgroundColor: fillCss,
          boxShadow: isLightFill
            ? "inset 2px 2px 4px rgba(255,255,255,0.75), inset -2px -2px 5px rgba(148,163,184,0.35)"
            : "inset 2px 2px 4px rgba(255,255,255,0.12), inset -2px -2px 5px rgba(0,0,0,0.45)",
        },
        progressTrackStyle: {
          borderRadius: 999,
          height: 8,
          backgroundColor: isLightFill ? "rgba(15,23,42,0.10)" : "rgba(0,0,0,0.35)",
          boxShadow: "inset 1px 1px 2px rgba(15,23,42,0.20)",
        },
        progressFillRadius: "999px",
      };

    case "synthwave":
      return {
        outerStyle: {
          borderRadius: 10,
          boxShadow: `0 0 12px color-mix(in srgb, ${accentCss} 45%, transparent)`,
        },
        surfaceStyle: {
          borderRadius: 10,
          backgroundColor: fillCss,
          border: `1.6px solid ${accentCss}`,
          backgroundImage:
            `linear-gradient(to bottom, transparent 62%, color-mix(in srgb, ${accentCss} 18%, transparent) 62%, rgba(0,240,255,0.16) 100%)`,
          boxShadow: "inset 0 0 0 1px rgba(0,240,255,0.42)",
        },
        progressTrackStyle: {
          borderRadius: 2,
          height: 7,
          backgroundColor: "rgba(0,0,0,0.45)",
          border: `1.2px solid ${accentCss}`,
        },
        progressFillRadius: "1px",
      };

    case "origami":
      return {
        outerStyle: { filter: "drop-shadow(3px 4px 2px rgba(15,23,42,0.24))" },
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          clipPath: "polygon(0 0, calc(100% - 20px) 0, 100% 20px, 100% 100%, 0 100%)",
          backgroundImage: "linear-gradient(150deg, transparent 54%, rgba(15,23,42,0.06) 54%)",
          boxShadow: "inset 0 0 0 1.2px rgba(148,163,184,0.45)",
        },
        progressTrackStyle: {
          borderRadius: 1,
          height: 7,
          backgroundColor: isLightFill ? "rgba(15,23,42,0.10)" : "rgba(255,255,255,0.14)",
          border: "1px solid rgba(100,116,139,0.35)",
        },
        progressFillRadius: "1px",
      };

    case "stained_glass":
      return {
        outerStyle: { filter: "drop-shadow(0 4px 10px rgba(0,0,0,0.45))" },
        surfaceStyle: {
          borderRadius: 0,
          backgroundColor: fillCss,
          clipPath:
            "polygon(8px 0, calc(100% - 8px) 0, 100% 8px, 100% calc(100% - 8px), calc(100% - 8px) 100%, 8px 100%, 0 calc(100% - 8px), 0 8px)",
          backgroundImage:
            `linear-gradient(135deg, rgba(255,255,255,0.10) 0 24%, transparent 24% 76%, color-mix(in srgb, ${accentCss} 18%, transparent) 76%)`,
          boxShadow: `inset 0 0 0 3.5px #090C14, inset 0 0 0 4.5px ${accentCss}`,
        },
        progressTrackStyle: {
          borderRadius: 2,
          height: 8,
          backgroundColor: "rgba(9,12,20,0.50)",
          border: "1.6px solid #090C14",
        },
        progressFillRadius: "1px",
      };

    case "woodcraft":
      return {
        outerStyle: {
          borderRadius: 10,
          boxShadow: "3px 4px 0 rgba(8,5,3,0.45)",
        },
        surfaceStyle: {
          borderRadius: 10,
          backgroundColor: fillCss,
          border: "2.5px solid rgba(20,12,7,0.88)",
          backgroundImage:
            "repeating-linear-gradient(to bottom, rgba(0,0,0,0.08) 0 2px, transparent 2px 10px)",
          boxShadow: `inset 0 0 0 1px ${accentCss}`,
        },
        progressTrackStyle: {
          borderRadius: 3,
          height: 7,
          backgroundColor: "rgba(0,0,0,0.32)",
          border: `1px solid ${accentCss}`,
        },
        progressFillRadius: "2px",
      };

    case "cassette":
      return {
        outerStyle: {
          borderRadius: 10,
          boxShadow: "3px 4px 0 rgba(5,5,8,0.52)",
        },
        surfaceStyle: {
          borderRadius: 10,
          backgroundColor: fillCss,
          border: "2.5px solid #0B0B10",
          boxShadow: `inset 0 4px 0 ${accentCss}, inset 0 6px 0 #FBBF24`,
        },
        progressTrackStyle: {
          borderRadius: 1,
          height: 7,
          backgroundColor: "rgba(0,0,0,0.45)",
          border: `1px solid ${accentCss}`,
        },
        progressFillRadius: "1px",
      };

    case "modern":
    default: {
      if (style.background_mode === "subtle_tint") {
        return {
          outerStyle: { borderRadius: 26 },
          surfaceStyle: {
            borderRadius: 26,
            backgroundColor: fillCss,
            border: "1px solid rgba(255,255,255,0.10)",
          },
          progressTrackStyle: {
            borderRadius: 999,
            height: 4,
            backgroundColor: "rgba(255,255,255,0.15)",
          },
          progressFillRadius: "999px",
        };
      }
      if (style.background_mode === "glass") {
        const topAlpha = Math.min(0.84, bgAlpha + 0.06).toFixed(2);
        const botAlpha = Math.max(0.1, bgAlpha - 0.08).toFixed(2);
        const topRgba = `rgba(${baseCard.r}, ${baseCard.g}, ${baseCard.b}, ${topAlpha})`;
        const botRgba = `rgba(${baseCard.r}, ${baseCard.g}, ${baseCard.b}, ${botAlpha})`;
        return {
          outerStyle: { borderRadius: 26 },
          surfaceStyle: {
            borderRadius: 26,
            background: `linear-gradient(180deg, ${topRgba} 0%, ${botRgba} 100%)`,
            backdropFilter: "blur(22px)",
            border: "1px solid rgba(255,255,255,0.24)",
            boxShadow:
              "0 12px 28px rgba(0,0,0,0.22), inset 0 1px 0 rgba(255,255,255,0.24)",
          },
          progressTrackStyle: {
            borderRadius: 999,
            height: 4,
            backgroundColor: "rgba(255,255,255,0.15)",
          },
          progressFillRadius: "999px",
        };
      }
      return {
        outerStyle: { borderRadius: 26 },
        surfaceStyle: {
          borderRadius: 26,
          backgroundColor: fillCss,
          border: "1px solid rgba(255,255,255,0.08)",
        },
        progressTrackStyle: {
          borderRadius: 999,
          height: 4,
          backgroundColor: "rgba(255,255,255,0.15)",
        },
        progressFillRadius: "999px",
      };
    }
  }
}

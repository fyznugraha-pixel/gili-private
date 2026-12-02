import React, { useContext } from "react";
import { NavbarModuleStyle } from "../../types/navbar";
import { hexToRgba } from "../../services/navbarConfigService";

export interface TaskbarModuleFrameSurface {
  background: string;
  borderColor: string;
  boxShadow: string;
  backdropFilter?: string;
}

export interface NavbarModuleAppearance {
  moduleStyle: NavbarModuleStyle;
  isLightSurface: boolean;
  isTranslucent: boolean;
  frameSurface: TaskbarModuleFrameSurface | null;
}

const DEFAULT_APPEARANCE: NavbarModuleAppearance = {
  moduleStyle: "colorful",
  isLightSurface: false,
  isTranslucent: false,
  frameSurface: null,
};

export const NavbarModuleAppearanceContext =
  React.createContext<NavbarModuleAppearance>(DEFAULT_APPEARANCE);

export function useNavbarModuleAppearance(): NavbarModuleAppearance {
  return useContext(NavbarModuleAppearanceContext);
}

function getHexLuminance(hex: string): number {
  const clean = hex.replace("#", "").trim();
  const full =
    clean.length === 3
      ? `${clean[0]}${clean[0]}${clean[1]}${clean[1]}${clean[2]}${clean[2]}`
      : clean;
  if (full.length < 6) return 0;
  const r = parseInt(full.slice(0, 2), 16) || 0;
  const g = parseInt(full.slice(2, 4), 16) || 0;
  const b = parseInt(full.slice(4, 6), 16) || 0;
  return (r * 299 + g * 587 + b * 114) / 1000;
}

export interface ComputeModuleSurfaceOptions {
  moduleStyle: NavbarModuleStyle;
  isTranslucent: boolean;
  isLightSurface: boolean;
  blur: number;
  customColor?: string | null;
}

export function computeTaskbarModuleFrameSurface({
  moduleStyle,
  isTranslucent,
  isLightSurface,
  blur,
  customColor,
}: ComputeModuleSurfaceOptions): TaskbarModuleFrameSurface | null {
  if (moduleStyle !== "followTaskbar") {
    return null;
  }

  const validCustom =
    customColor && /^#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})$/.test(customColor.trim())
      ? customColor.trim()
      : null;

  if (isTranslucent) {
    const blurPx = Math.round(Math.max(8, Math.min(26, (blur / 100) * 22 + 4)));
    const backdropFilter = `blur(${blurPx}px) saturate(165%)`;

    if (isLightSurface) {
      const midTint = validCustom
        ? hexToRgba(validCustom, 0.22)
        : "rgba(255, 255, 255, 0.26)";
      return {
        background: `linear-gradient(165deg, rgba(255, 255, 255, 0.6) 0%, ${midTint} 54%, rgba(255, 255, 255, 0.4) 100%)`,
        borderColor: "rgba(255, 255, 255, 0.72)",
        boxShadow:
          "inset 0 1px 0 rgba(255, 255, 255, 0.85), inset 0 0 0 1px rgba(15, 23, 42, 0.06), 0 2px 6px rgba(15, 23, 42, 0.08)",
        backdropFilter,
      };
    }

    const tintBot = validCustom
      ? hexToRgba(validCustom, 0.24)
      : "rgba(255, 255, 255, 0.08)";
    return {
      background: `linear-gradient(165deg, rgba(255, 255, 255, 0.16) 0%, rgba(255, 255, 255, 0.04) 52%, ${tintBot} 100%)`,
      borderColor: "rgba(255, 255, 255, 0.24)",
      boxShadow:
        "inset 0 1px 0 rgba(255, 255, 255, 0.3), inset 0 -1px 0 rgba(255, 255, 255, 0.06), 0 2px 8px rgba(0, 0, 0, 0.22)",
      backdropFilter,
    };
  }

  if (isLightSurface) {
    const lum = validCustom ? getHexLuminance(validCustom) : 240;
    const isVeryBright = lum > 225;
    return {
      background: isVeryBright
        ? "linear-gradient(180deg, rgba(15, 23, 42, 0.045) 0%, rgba(15, 23, 42, 0.08) 100%)"
        : "linear-gradient(180deg, rgba(255, 255, 255, 0.44) 0%, rgba(255, 255, 255, 0.24) 100%)",
      borderColor: "rgba(15, 23, 42, 0.13)",
      boxShadow:
        "inset 0 1px 0 rgba(255, 255, 255, 0.7), 0 1px 2px rgba(15, 23, 42, 0.05)",
    };
  }

  return {
    background:
      "linear-gradient(180deg, rgba(255, 255, 255, 0.09) 0%, rgba(255, 255, 255, 0.045) 100%)",
    borderColor: "rgba(255, 255, 255, 0.14)",
    boxShadow:
      "inset 0 1px 0 rgba(255, 255, 255, 0.08), 0 1px 2px rgba(0, 0, 0, 0.28)",
  };
}

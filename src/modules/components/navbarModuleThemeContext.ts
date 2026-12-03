import React, { useContext } from "react";
import { NavbarModuleStyle } from "../../types/navbar";
import { darkenHex, hexToRgba } from "../../services/navbarConfigService";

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

export function isUniformModuleSurface(appearance: NavbarModuleAppearance): boolean {
  return (
    (appearance.moduleStyle === "followTaskbar" || appearance.moduleStyle === "custom") &&
    Boolean(appearance.frameSurface)
  );
}

export function normalizeModuleHexColor(hex: string | null | undefined): string | null {
  if (typeof hex !== "string") return null;
  const trimmed = hex.trim();
  const shortMatch = trimmed.match(/^#([0-9A-Fa-f]{3})$/);
  if (shortMatch) {
    const [, c] = shortMatch;
    return `#${c[0]}${c[0]}${c[1]}${c[1]}${c[2]}${c[2]}`.toLowerCase();
  }
  if (/^#[0-9A-Fa-f]{6}$/.test(trimmed)) {
    return trimmed.toLowerCase();
  }
  return null;
}

function getHexLuminance(hex: string): number {
  const full = normalizeModuleHexColor(hex)?.slice(1) ?? "";
  if (full.length < 6) return 0;
  const r = parseInt(full.slice(0, 2), 16) || 0;
  const g = parseInt(full.slice(2, 4), 16) || 0;
  const b = parseInt(full.slice(4, 6), 16) || 0;
  return (r * 299 + g * 587 + b * 114) / 1000;
}

export function isModuleCustomColorLight(hex: string | null | undefined): boolean {
  const valid = normalizeModuleHexColor(hex);
  return valid ? getHexLuminance(valid) > 165 : false;
}

export interface ComputeModuleSurfaceOptions {
  moduleStyle: NavbarModuleStyle;
  isTranslucent: boolean;
  isLightSurface: boolean;
  blur: number;
  customColor?: string | null;
  moduleCustomColor?: string | null;
}

export function computeTaskbarModuleFrameSurface({
  moduleStyle,
  isTranslucent,
  isLightSurface,
  blur,
  customColor,
  moduleCustomColor,
}: ComputeModuleSurfaceOptions): TaskbarModuleFrameSurface | null {
  if (moduleStyle === "custom") {
    const resolvedHex = normalizeModuleHexColor(moduleCustomColor) ?? "#1d4ed8";
    const lum = getHexLuminance(resolvedHex);
    const isLightCustom = lum > 165;
    const isVeryBright = lum > 225;
    const deeperHex = isVeryBright
      ? darkenHex(resolvedHex, 0.92)
      : darkenHex(resolvedHex, 0.84);
    const blurPx = Math.round(Math.max(8, Math.min(26, (blur / 100) * 22 + 4)));

    if (isTranslucent) {
      return {
        background: `linear-gradient(165deg, ${hexToRgba(resolvedHex, 0.92)} 0%, ${hexToRgba(deeperHex, 0.86)} 100%)`,
        borderColor: isLightCustom
          ? "rgba(15, 23, 42, 0.16)"
          : "rgba(255, 255, 255, 0.24)",
        boxShadow: isLightCustom
          ? "inset 0 1px 0 rgba(255, 255, 255, 0.65), 0 2px 6px rgba(15, 23, 42, 0.08)"
          : "inset 0 1px 0 rgba(255, 255, 255, 0.24), inset 0 -1px 0 rgba(0, 0, 0, 0.14), 0 2px 8px rgba(0, 0, 0, 0.22)",
        backdropFilter: `blur(${blurPx}px) saturate(150%)`,
      };
    }

    return {
      background: `linear-gradient(165deg, ${resolvedHex} 0%, ${deeperHex} 100%)`,
      borderColor: isLightCustom
        ? "rgba(15, 23, 42, 0.16)"
        : "rgba(255, 255, 255, 0.18)",
      boxShadow: isLightCustom
        ? "inset 0 1px 0 rgba(255, 255, 255, 0.6), 0 1px 2px rgba(15, 23, 42, 0.06)"
        : "inset 0 1px 0 rgba(255, 255, 255, 0.18), 0 1px 3px rgba(0, 0, 0, 0.26)",
    };
  }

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

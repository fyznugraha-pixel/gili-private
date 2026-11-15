import { NEUTRAL_PINNED_APPS } from "./tauriMockData";

export interface AppLogoInfo {
  name: string;
  logoUrl?: string;
  color: string;
  bgBoxClass: string;
  fallbackGlyph?: string;
}

export function resolveAppLogo(appName?: string, type?: string): AppLogoInfo {
  const normName = (appName || "").trim().toLowerCase();
  const normType = (type || "").trim().toLowerCase();

  if (
    normName.includes("gili") ||
    normName.includes("island") ||
    normName.includes("notch") ||
    normName.includes("sistem") ||
    normName.includes("system")
  ) {
    return {
      name: appName || "Gili",
      logoUrl: NEUTRAL_PINNED_APPS[6].icon_base64,
      color: "#3882F6",
      bgBoxClass: "bg-[#3882F6]/15 text-[#3882F6]",
      fallbackGlyph: "bell",
    };
  }

  if (normName.includes("musik") || normName.includes("audio") || normType === "media") {
    return {
      name: appName || "Pemutar Audio",
      logoUrl: NEUTRAL_PINNED_APPS[5].icon_base64,
      color: "#34C759",
      bgBoxClass: "bg-[#34C759]/15 text-[#34C759]",
      fallbackGlyph: "music",
    };
  }

  if (normType === "clipboard") {
    return {
      name: appName || "Clipboard",
      color: "#0A84FF",
      bgBoxClass: "bg-[#0A84FF]/15 text-[#0A84FF]",
      fallbackGlyph: "clipboard",
    };
  }

  if (normType === "reminder" || normName.includes("pengingat") || normName.includes("todo")) {
    return {
      name: appName || "Pengingat",
      color: "#FF9F0A",
      bgBoxClass: "bg-[#FF9F0A]/15 text-[#FF9F0A]",
      fallbackGlyph: "reminder",
    };
  }

  return {
    name: appName || "Notifikasi",
    logoUrl: NEUTRAL_PINNED_APPS[4].icon_base64,
    color: "#3882F6",
    bgBoxClass: "bg-[#3882F6]/15 text-[#8db8ff]",
    fallbackGlyph: normType || "bell",
  };
}

import React from "react";
import { PaintBucket, Palette, RotateCcw, Type } from "lucide-react";
import {
  BackgroundMode,
  ColorRoleSource,
  RgbaColor,
  rgbaToHex,
} from "../../../../services/desktopWidgetsService";
import type { ColorRoleKey } from "./hsvColorHelpers";

export interface WidgetColorRoleBarProps {
  activeRole: ColorRoleKey;
  backgroundMode: BackgroundMode;
  sources: Record<ColorRoleKey, ColorRoleSource>;
  resolvedColors: Record<ColorRoleKey, RgbaColor>;
  isLightMode: boolean;
  isId: boolean;
  onSelectRole: (role: ColorRoleKey) => void;
  onQuickPickColor: (role: ColorRoleKey, hex: string) => void;
  onResetThemeColors: () => void;
}

export const WidgetColorRoleBar: React.FC<WidgetColorRoleBarProps> = ({
  activeRole,
  backgroundMode,
  sources,
  resolvedColors,
  isLightMode,
  isId,
  onSelectRole,
  onQuickPickColor,
  onResetThemeColors,
}) => {
  const tr = (idText: string, enText: string) => (isId ? idText : enText);

  const roles: {
    key: ColorRoleKey;
    label: string;
    icon: React.ReactNode;
  }[] = [
    {
      key: "card_color",
      label: tr("Latar / Background", "Background"),
      icon: <PaintBucket size={13} aria-hidden="true" />,
    },
    {
      key: "text_primary",
      label: tr("Teks Utama", "Main Text"),
      icon: <Type size={13} aria-hidden="true" />,
    },
    {
      key: "text_secondary",
      label: tr("Teks Sekunder", "Sub Text"),
      icon: <Type size={12} aria-hidden="true" />,
    },
    {
      key: "accent",
      label: tr("Warna Aksen", "Accent Color"),
      icon: <Palette size={13} aria-hidden="true" />,
    },
  ];

  const mutedText = isLightMode ? "text-neutral-600" : "text-zinc-300";

  const describeStatus = (role: ColorRoleKey, hex: string): string => {
    if (role === "card_color" && backgroundMode === "none") {
      return tr("Bening", "Clear");
    }
    const src = sources[role];
    if (src.mode === "auto_contrast") return tr("Otomatis", "Auto");
    if (src.mode === "wallpaper_dominant") return "Wallpaper";
    return hex;
  };

  return (
    <div className="flex flex-col gap-2.5">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <span className={`text-[11px] font-semibold uppercase tracking-[0.06em] ${mutedText}`}>
          {tr("Warna Latar & Teks", "Background & Text Colors")}
        </span>
        <button
          type="button"
          onClick={onResetThemeColors}
          className={`px-2.5 py-1 rounded-[9px] border text-[11px] font-medium flex items-center gap-1.5 cursor-pointer transition-colors focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff] ${
            isLightMode
              ? "border-black/20 text-neutral-800 hover:bg-black/[0.05]"
              : "border-white/20 text-zinc-200 hover:bg-white/[0.08]"
          }`}
        >
          <RotateCcw size={11} aria-hidden="true" />
          {tr("Reset warna tema", "Reset theme colors")}
        </button>
      </div>

      <div className="grid grid-cols-2 sm:grid-cols-4 gap-2">
        {roles.map((role) => {
          const selected = activeRole === role.key;
          const color = resolvedColors[role.key];
          const hex = rgbaToHex(color);
          const statusText = describeStatus(role.key, hex);
          const swatchBg =
            role.key === "card_color" && backgroundMode === "none"
              ? "repeating-conic-gradient(#6b7280 0% 25%, transparent 0% 50%) 50% / 8px 8px"
              : `rgba(${color.r}, ${color.g}, ${color.b}, 1)`;

          return (
            <div
              key={role.key}
              className={`flex items-center justify-between gap-2 p-2 rounded-[12px] border transition-colors ${
                selected
                  ? isLightMode
                    ? "border-[#0066cc] bg-[#0a84ff]/10"
                    : "border-[#3898ff] bg-[#0a84ff]/15"
                  : isLightMode
                    ? "border-black/15 bg-black/[0.025] hover:border-black/30"
                    : "border-white/15 bg-white/[0.03] hover:border-white/30"
              }`}
            >
              <button
                type="button"
                aria-pressed={selected}
                onClick={() => onSelectRole(role.key)}
                className="flex-1 min-w-0 text-left flex flex-col gap-0.5 cursor-pointer rounded-[6px] focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff]"
              >
                <span
                  className={`text-[11px] font-semibold flex items-center gap-1 truncate ${
                    isLightMode ? "text-neutral-900" : "text-white"
                  }`}
                >
                  {role.icon}
                  <span className="truncate">{role.label}</span>
                </span>
                <span className={`text-[10.5px] font-mono truncate ${mutedText}`}>
                  {statusText}
                </span>
              </button>

              <label
                title={tr(`Pilih cepat ${role.label}`, `Quick pick ${role.label}`)}
                className={`relative w-7 h-7 rounded-[8px] border shrink-0 cursor-pointer overflow-hidden shadow-inner focus-within:ring-2 focus-within:ring-[#0a84ff] ${
                  isLightMode ? "border-black/25" : "border-white/25"
                }`}
                style={{ background: swatchBg }}
              >
                <input
                  type="color"
                  value={hex}
                  aria-label={tr(`Ubah ${role.label}`, `Change ${role.label}`)}
                  onChange={(e) => {
                    onSelectRole(role.key);
                    onQuickPickColor(role.key, e.target.value);
                  }}
                  className="sr-only"
                />
              </label>
            </div>
          );
        })}
      </div>
    </div>
  );
};

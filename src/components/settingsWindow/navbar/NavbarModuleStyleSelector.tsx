import React from "react";
import { Layers, Paintbrush, Palette } from "lucide-react";
import { hexToRgba } from "../../../services/navbarConfigService";
import { NavbarConfig, NavbarModuleStyle } from "../../../types/navbar";
import { CustomColorPicker } from "./CustomColorPicker";

interface NavbarModuleStyleSelectorProps {
  config: NavbarConfig;
  isLightMode: boolean;
  isId: boolean;
  onChange: (patch: Partial<NavbarConfig>) => void;
}

export const NavbarModuleStyleSelector: React.FC<
  NavbarModuleStyleSelectorProps
> = ({ config, isLightMode, isId, onChange }) => {
  const activeStyle: NavbarModuleStyle =
    config.moduleStyle === "followTaskbar" || config.moduleStyle === "custom"
      ? config.moduleStyle
      : "colorful";
  const resolvedCustomColor = config.moduleCustomColor || "#1d4ed8";

  const surfaceBadge =
    config.style === "followNotch" || config.background === "followNotch"
      ? isId
        ? "Mengikuti: Ikut Notch"
        : "Following: Follow Notch"
      : config.style === "liquid"
      ? isId
        ? "Mengikuti: Liquid"
        : "Following: Liquid"
      : isId
      ? "Mengikuti: Solid"
      : "Following: Solid";

  const textTitle = isLightMode ? "text-neutral-700" : "text-zinc-300";
  const textSub = isLightMode ? "text-neutral-500" : "text-zinc-400";

  const options: Array<{
    id: NavbarModuleStyle;
    label: string;
    desc: string;
    icon: React.ReactNode;
  }> = [
    {
      id: "colorful",
      label: isId ? "Kartu Warna" : "Colorful Cards",
      desc: isId
        ? "Tiap modul punya warna & gradien khas sendiri."
        : "Each module keeps its own distinct color gradient.",
      icon: <Palette size={14} />,
    },
    {
      id: "followTaskbar",
      label: isId ? "Ikut Gaya Taskbar" : "Follow Taskbar Style",
      desc: isId
        ? "Frame modul ikut Liquid, Solid, atau Notch taskbar."
        : "Module frames match Liquid, Solid, or Notch style.",
      icon: <Layers size={14} />,
    },
    {
      id: "custom",
      label: isId ? "Warna Kustom" : "Custom Color",
      desc: isId
        ? "Ubah warna latar semua bingkai modul sesuai pilihanmu."
        : "Set a custom background color for all module frames.",
      icon: <Paintbrush size={14} />,
    },
  ];

  return (
    <div
      className={`flex flex-col gap-2 pt-2 border-t ${
        isLightMode ? "border-black/[0.07]" : "border-white/[0.06]"
      }`}
    >
      <div className="flex items-center justify-between gap-2">
        <label className={`text-[11.5px] font-medium ${textTitle}`}>
          {isId ? "Gaya Bingkai Modul" : "Module Frame Style"}
        </label>
        {activeStyle === "followTaskbar" && (
          <span
            style={{
              backgroundColor: hexToRgba(config.accent, 0.12),
              borderColor: hexToRgba(config.accent, 0.35),
              color: config.accent,
            }}
            className="text-[10px] font-medium px-2 py-0.5 rounded-full border shrink-0"
          >
            {surfaceBadge}
          </span>
        )}
        {activeStyle === "custom" && (
          <span
            className={`inline-flex items-center gap-1.5 text-[10px] font-medium px-2 py-0.5 rounded-full border shrink-0 ${
              isLightMode
                ? "bg-black/[0.04] border-black/10 text-neutral-700"
                : "bg-white/[0.06] border-white/10 text-zinc-200"
            }`}
          >
            <span
              style={{ backgroundColor: resolvedCustomColor }}
              className={`w-2.5 h-2.5 rounded-full border ${
                isLightMode ? "border-black/20" : "border-white/30"
              }`}
            />
            <span className="font-mono uppercase">{resolvedCustomColor}</span>
          </span>
        )}
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-3 gap-2">
        {options.map((opt) => {
          const isSelected = activeStyle === opt.id;
          return (
            <button
              key={opt.id}
              type="button"
              aria-pressed={isSelected}
              onClick={() =>
                onChange({
                  moduleStyle: opt.id,
                  ...(opt.id === "custom" && !config.moduleCustomColor
                    ? { moduleCustomColor: resolvedCustomColor }
                    : {}),
                })
              }
              style={
                isSelected
                  ? {
                      backgroundColor: hexToRgba(config.accent, 0.12),
                      borderColor: config.accent,
                      color: config.accent,
                    }
                  : undefined
              }
              className={`flex flex-col items-start p-2.5 rounded-[11px] border text-left transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                isSelected
                  ? "shadow-sm"
                  : isLightMode
                  ? "bg-black/[0.03] border-black/[0.06] hover:bg-black/[0.06] text-neutral-700"
                  : "bg-white/[0.04] border-white/[0.06] hover:bg-white/[0.08] text-zinc-300"
              }`}
            >
              <div className="flex items-center gap-1.5 mb-0.5">
                <span style={{ color: isSelected ? config.accent : undefined }}>
                  {opt.icon}
                </span>
                <span className="text-[12px] font-semibold">{opt.label}</span>
              </div>
              <span
                style={{
                  color: isSelected
                    ? hexToRgba(config.accent, 0.85)
                    : undefined,
                }}
                className={`text-[10px] ${!isSelected ? textSub : ""}`}
              >
                {opt.desc}
              </span>
            </button>
          );
        })}
      </div>

      {activeStyle === "custom" && (
        <div className="flex flex-col gap-2 mt-1">
          <CustomColorPicker
            value={resolvedCustomColor}
            onChange={(nextHex) => onChange({ moduleCustomColor: nextHex })}
            isLightMode={isLightMode}
            isId={isId}
          />
        </div>
      )}
    </div>
  );
};

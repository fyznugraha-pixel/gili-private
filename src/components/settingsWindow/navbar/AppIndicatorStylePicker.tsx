import React from "react";
import type { NavbarAppIndicatorStyle } from "../../../types/navbar";

interface AppIndicatorStylePickerProps {
  value: NavbarAppIndicatorStyle;
  accentColor: string;
  onChange: (style: NavbarAppIndicatorStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface IndicatorOption {
  id: NavbarAppIndicatorStyle;
  labelId: string;
  labelEn: string;
}

const INDICATOR_OPTIONS: IndicatorOption[] = [
  { id: "pill", labelId: "Win11 Pill", labelEn: "Win11 Pill" },
  { id: "dot", labelId: "macOS Dot", labelEn: "macOS Dot" },
  { id: "glow_bar", labelId: "Glow Bar", labelEn: "Glow Bar" },
  { id: "frame", labelId: "Bingkai Aktif", labelEn: "Active Frame" },
];

const IndicatorPreview: React.FC<{
  id: NavbarAppIndicatorStyle;
  accentColor: string;
  isLightMode: boolean;
}> = ({ id, accentColor, isLightMode }) => {
  const tileBg = isLightMode ? "bg-slate-300/80" : "bg-white/20";
  const runDot = isLightMode ? "bg-slate-500/70" : "bg-white/55";

  return (
    <div className="h-[32px] flex items-center justify-center gap-3">
      {/* Active app tile */}
      <div
        style={
          id === "frame"
            ? { borderColor: accentColor, backgroundColor: `${accentColor}1f` }
            : undefined
        }
        className={`relative w-[24px] h-[24px] rounded-[7px] flex items-center justify-center ${
          id === "frame" ? "border-[1.5px]" : ""
        }`}
      >
        <span className={`w-[14px] h-[14px] rounded-[4px] ${tileBg}`} />
        {id === "pill" && (
          <span
            style={{ backgroundColor: accentColor }}
            className="absolute -bottom-[2px] w-[12px] h-[2.5px] rounded-full"
          />
        )}
        {id === "dot" && (
          <span
            style={{ backgroundColor: accentColor }}
            className="absolute -bottom-[3px] w-[5px] h-[5px] rounded-full"
          />
        )}
        {id === "glow_bar" && (
          <span
            style={{
              backgroundColor: accentColor,
              boxShadow: `0 0 6px ${accentColor}`,
            }}
            className="absolute -bottom-[2px] w-[18px] h-[2.5px] rounded-full"
          />
        )}
      </div>

      {/* Background running app tile */}
      <div className="relative w-[24px] h-[24px] rounded-[7px] flex items-center justify-center">
        <span className={`w-[14px] h-[14px] rounded-[4px] opacity-70 ${tileBg}`} />
        {id === "glow_bar" ? (
          <span className={`absolute -bottom-[2px] w-[8px] h-[2px] rounded-full ${runDot}`} />
        ) : id === "frame" ? (
          <span
            style={{ backgroundColor: accentColor }}
            className="absolute -bottom-[2px] w-[5px] h-[2px] rounded-full opacity-75"
          />
        ) : (
          <span className={`absolute -bottom-[2.5px] w-[3.5px] h-[3.5px] rounded-full ${runDot}`} />
        )}
      </div>
    </div>
  );
};

export const AppIndicatorStylePicker: React.FC<AppIndicatorStylePickerProps> = ({
  value,
  accentColor,
  onChange,
  isLightMode = false,
  isId = true,
}) => {
  const textTitle = isLightMode ? "text-slate-800" : "text-white/90";
  const textSub = isLightMode ? "text-slate-500" : "text-white/50";

  return (
    <div
      className={`flex flex-col gap-2.5 pt-3 border-t ${
        isLightMode ? "border-black/[0.07]" : "border-white/[0.06]"
      }`}
    >
      <div>
        <div className={`text-[11.5px] font-medium ${textTitle}`}>
          {isId ? "Variasi Indikator Aplikasi Aktif" : "Running App Indicator Style"}
        </div>
        <div className={`text-[10.5px] ${textSub}`}>
          {isId
            ? "Penanda aplikasi aktif dan berjalan di taskbar"
            : "Indicator style for focused and running apps on the dock"}
        </div>
      </div>

      <div
        className="grid grid-cols-2 gap-2"
        role="radiogroup"
        aria-label={isId ? "Variasi indikator aplikasi aktif" : "Running app indicator style"}
      >
        {INDICATOR_OPTIONS.map((opt) => {
          const active = value === opt.id;
          return (
            <button
              key={opt.id}
              type="button"
              role="radio"
              aria-checked={active}
              onClick={() => onChange(opt.id)}
              className={`flex flex-col items-center gap-1 p-2 rounded-[10px] border text-center transition-colors cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                active
                  ? isLightMode
                    ? "bg-blue-500/[0.10] border-blue-500/50"
                    : "bg-blue-500/[0.14] border-blue-400/50"
                  : isLightMode
                    ? "bg-black/[0.025] border-black/[0.07] hover:bg-black/[0.045]"
                    : "bg-white/[0.025] border-white/[0.07] hover:bg-white/[0.05]"
              }`}
            >
              <IndicatorPreview id={opt.id} accentColor={accentColor} isLightMode={isLightMode} />
              <span className={`text-[11px] font-medium truncate w-full ${textTitle}`}>
                {isId ? opt.labelId : opt.labelEn}
              </span>
            </button>
          );
        })}
      </div>
    </div>
  );
};

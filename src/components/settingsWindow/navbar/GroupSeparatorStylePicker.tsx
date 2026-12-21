import React from "react";
import type { NavbarGroupSeparatorStyle } from "../../../types/navbar";

interface GroupSeparatorStylePickerProps {
  value: NavbarGroupSeparatorStyle;
  accentColor?: string;
  onChange: (style: NavbarGroupSeparatorStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface SeparatorOption {
  id: NavbarGroupSeparatorStyle;
  labelId: string;
  labelEn: string;
}

const SEPARATOR_STYLES: SeparatorOption[] = [
  { id: "none", labelId: "Tanpa Garis", labelEn: "None" },
  { id: "hairline", labelId: "Garis Tipis", labelEn: "Hairline" },
  { id: "dot", labelId: "Titik Minimal", labelEn: "Minimal Dot" },
  { id: "accent_pill", labelId: "Garis Aksen", labelEn: "Accent Dash" },
];

const SeparatorPreview: React.FC<{
  style: NavbarGroupSeparatorStyle;
  accentColor: string;
  isLightMode: boolean;
}> = ({ style, accentColor, isLightMode }) => {
  const pillBg = isLightMode ? "rgba(15,23,42,0.06)" : "rgba(255,255,255,0.06)";
  const pillBorder = isLightMode ? "rgba(15,23,42,0.10)" : "rgba(255,255,255,0.10)";
  const tileBg = isLightMode ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.20)";
  const lineCol = isLightMode ? "rgba(15,23,42,0.26)" : "rgba(255,255,255,0.28)";

  return (
    <div
      className="h-8 w-full rounded-[9px] border flex items-center justify-center gap-2 px-2.5"
      style={{ backgroundColor: pillBg, borderColor: pillBorder }}
      aria-hidden="true"
    >
      <span className="w-3.5 h-3.5 rounded-[4px]" style={{ backgroundColor: tileBg }} />

      {style === "none" && <span className="w-1" />}
      {style === "hairline" && (
        <span className="w-[1.5px] h-4 rounded-full" style={{ backgroundColor: lineCol }} />
      )}
      {style === "dot" && (
        <span className="w-1.5 h-1.5 rounded-full" style={{ backgroundColor: lineCol }} />
      )}
      {style === "accent_pill" && (
        <span
          className="w-[2.5px] h-3.5 rounded-full"
          style={{
            backgroundColor: accentColor,
            boxShadow: `0 0 6px ${accentColor}`,
          }}
        />
      )}

      <div className="flex items-center gap-1">
        <span className="w-3.5 h-3.5 rounded-[4px]" style={{ backgroundColor: tileBg }} />
        <span className="w-3.5 h-3.5 rounded-[4px]" style={{ backgroundColor: tileBg }} />
      </div>
    </div>
  );
};

export const GroupSeparatorStylePicker: React.FC<GroupSeparatorStylePickerProps> = ({
  value,
  accentColor = "#3882F6",
  onChange,
  isLightMode = false,
  isId = true,
}) => {
  const textTitle = isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]";
  const textSub = isLightMode ? "text-[#50586A]" : "text-[#9CA3B4]";

  return (
    <div
      className={`flex flex-col gap-2.5 pt-2 border-t ${
        isLightMode ? "border-black/[0.08]" : "border-white/[0.06]"
      }`}
    >
      <div>
        <div className={`text-[11.5px] font-medium ${textTitle}`}>
          {isId ? "Pemisah Antar Grup Taskbar" : "Taskbar Group Separator"}
        </div>
        <div className={`text-[10.5px] ${textSub}`}>
          {isId
            ? "Tampilkan pembatas halus antara grup Mulai, Aplikasi, dan Sistem"
            : "Show a subtle divider between Start, Apps, and System groups"}
        </div>
      </div>

      <div
        className="grid grid-cols-2 sm:grid-cols-4 gap-2"
        role="radiogroup"
        aria-label={isId ? "Pemisah antar grup taskbar" : "Taskbar group separator"}
      >
        {SEPARATOR_STYLES.map((opt) => {
          const active = value === opt.id;
          return (
            <button
              key={opt.id}
              type="button"
              role="radio"
              aria-checked={active}
              onClick={() => onChange(opt.id)}
              className={`flex flex-col items-center gap-1.5 p-2 rounded-[10px] border transition-colors cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                active
                  ? isLightMode
                    ? "bg-blue-500/[0.10] border-blue-500/50"
                    : "bg-blue-500/[0.14] border-blue-400/50"
                  : isLightMode
                    ? "bg-black/[0.025] border-black/[0.07] hover:bg-black/[0.05]"
                    : "bg-white/[0.03] border-white/[0.07] hover:bg-white/[0.06]"
              }`}
            >
              <SeparatorPreview
                style={opt.id}
                accentColor={accentColor}
                isLightMode={isLightMode}
              />
              <span className={`text-[10.5px] font-medium truncate w-full text-center ${textTitle}`}>
                {isId ? opt.labelId : opt.labelEn}
              </span>
            </button>
          );
        })}
      </div>
    </div>
  );
};

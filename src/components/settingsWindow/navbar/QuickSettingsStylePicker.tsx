import React from "react";
import type { NavbarQuickSettingsStyle } from "../../../types/navbar";

interface QuickSettingsStylePickerProps {
  value: NavbarQuickSettingsStyle;
  onChange: (style: NavbarQuickSettingsStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface QuickSettingsOption {
  id: NavbarQuickSettingsStyle;
  labelId: string;
  labelEn: string;
  descId: string;
  descEn: string;
}

const QUICK_SETTINGS_STYLES: QuickSettingsOption[] = [
  {
    id: "classic",
    labelId: "Win11 Classic",
    labelEn: "Win11 Classic",
    descId: "Grid 2x3 & slider horizontal",
    descEn: "2x3 grid & horizontal sliders",
  },
  {
    id: "bento",
    labelId: "Bento Control Center",
    labelEn: "Bento Control Center",
    descId: "Kartu asimetris ala macOS",
    descEn: "macOS-style asymmetric cards",
  },
  {
    id: "compact",
    labelId: "Compact Pills",
    labelEn: "Compact Pills",
    descId: "Grid 3x2 ringkas & hemat ruang",
    descEn: "Slim 3x2 icon grid & sliders",
  },
  {
    id: "deck",
    labelId: "Vertical Fader Deck",
    labelEn: "Vertical Fader Deck",
    descId: "Slider vertikal ala iOS di kanan",
    descEn: "Tactile vertical faders on right",
  },
];

const QuickSettingsWireframe: React.FC<{
  id: NavbarQuickSettingsStyle;
  active: boolean;
  isLightMode: boolean;
}> = ({ id, active, isLightMode }) => {
  const bg = isLightMode ? "#e8ecf3" : "#151821";
  const card = isLightMode ? "#ffffff" : "#1d2230";
  const stroke = active
    ? "#3b82f6"
    : isLightMode
      ? "rgba(15,23,42,0.14)"
      : "rgba(255,255,255,0.12)";
  const chip = isLightMode ? "rgba(15,23,42,0.18)" : "rgba(255,255,255,0.20)";
  const chipSoft = isLightMode ? "rgba(15,23,42,0.09)" : "rgba(255,255,255,0.09)";
  const accent = active ? "#3b82f6" : isLightMode ? "rgba(15,23,42,0.32)" : "rgba(255,255,255,0.32)";

  return (
    <svg viewBox="0 0 112 64" className="w-full h-[54px]" aria-hidden="true">
      <rect x="1" y="1" width="110" height="62" rx="9" fill={bg} stroke={stroke} strokeWidth="1.2" />

      {id === "classic" && (
        <>
          <rect x="18" y="6" width="76" height="52" rx="7" fill={card} stroke={stroke} strokeWidth="0.9" />
          {[0, 1, 2].map((r) => (
            <React.Fragment key={r}>
              <rect x="23" y={10 + r * 10} width="31" height="8" rx="3" fill={r === 0 ? accent : chipSoft} />
              <rect x="58" y={10 + r * 10} width="31" height="8" rx="3" fill={r === 0 ? accent : chipSoft} />
            </React.Fragment>
          ))}
          <rect x="23" y="42" width="66" height="4.5" rx="2.25" fill={chipSoft} />
          <rect x="23" y="42" width="44" height="4.5" rx="2.25" fill={accent} />
          <rect x="23" y="49" width="66" height="4.5" rx="2.25" fill={chipSoft} />
          <rect x="23" y="49" width="52" height="4.5" rx="2.25" fill={chip} />
        </>
      )}

      {id === "bento" && (
        <>
          <rect x="18" y="6" width="76" height="52" rx="7" fill={card} stroke={stroke} strokeWidth="0.9" />
          <rect x="23" y="10" width="33" height="24" rx="4.5" fill={chipSoft} />
          <circle cx="29" cy="16" r="2.4" fill={accent} />
          <rect x="34" y="14.7" width="17" height="2.6" rx="1.3" fill={chip} />
          <circle cx="29" cy="23" r="2.4" fill={accent} />
          <rect x="34" y="21.7" width="15" height="2.6" rx="1.3" fill={chip} />
          <circle cx="29" cy="29.5" r="2.4" fill={chip} />
          <rect x="34" y="28.2" width="14" height="2.6" rx="1.3" fill={chipSoft} />
          <rect x="60" y="10" width="29" height="10.5" rx="4" fill={chipSoft} />
          <rect x="60" y="23" width="13" height="11" rx="3.5" fill={accent} fillOpacity="0.28" />
          <rect x="76" y="23" width="13" height="11" rx="3.5" fill={chipSoft} />
          <rect x="23" y="37.5" width="66" height="7.5" rx="3.5" fill={chipSoft} />
          <rect x="25" y="40" width="40" height="2.8" rx="1.4" fill={accent} />
          <rect x="23" y="47" width="66" height="7.5" rx="3.5" fill={chipSoft} />
          <rect x="25" y="49.5" width="48" height="2.8" rx="1.4" fill={chip} />
        </>
      )}

      {id === "compact" && (
        <>
          <rect x="22" y="8" width="68" height="48" rx="7" fill={card} stroke={stroke} strokeWidth="0.9" />
          {[0, 1, 2].map((c) => (
            <React.Fragment key={c}>
              <rect x={27 + c * 20} y="12" width="18" height="11" rx="3.5" fill={c < 2 ? accent : chipSoft} />
              <rect x={27 + c * 20} y="25.5" width="18" height="11" rx="3.5" fill={chipSoft} />
            </React.Fragment>
          ))}
          <rect x="27" y="40" width="58" height="4" rx="2" fill={chipSoft} />
          <rect x="27" y="40" width="38" height="4" rx="2" fill={accent} />
          <rect x="27" y="46.5" width="58" height="4" rx="2" fill={chipSoft} />
          <rect x="27" y="46.5" width="45" height="4" rx="2" fill={chip} />
        </>
      )}

      {id === "deck" && (
        <>
          <rect x="16" y="7" width="80" height="50" rx="7" fill={card} stroke={stroke} strokeWidth="0.9" />
          {[0, 1, 2].map((r) => (
            <React.Fragment key={r}>
              <rect x="21" y={12 + r * 12} width="20" height="9.5" rx="3.2" fill={r === 0 ? accent : chipSoft} />
              <rect x="44" y={12 + r * 12} width="20" height="9.5" rx="3.2" fill={r === 0 ? accent : chipSoft} />
            </React.Fragment>
          ))}
          <rect x="68.5" y="12" width="10" height="34" rx="4.5" fill={chipSoft} />
          <rect x="68.5" y="23" width="10" height="23" rx="4.5" fill={accent} />
          <rect x="81.5" y="12" width="10" height="34" rx="4.5" fill={chipSoft} />
          <rect x="81.5" y="19" width="10" height="27" rx="4.5" fill={chip} />
        </>
      )}
    </svg>
  );
};

export const QuickSettingsStylePicker: React.FC<QuickSettingsStylePickerProps> = ({
  value,
  onChange,
  isLightMode = false,
  isId = true,
}) => {
  const textMain = isLightMode ? "text-slate-800" : "text-white";
  const textSub = isLightMode ? "text-slate-500" : "text-white/55";

  return (
    <div
      className={`p-3 rounded-[12px] border space-y-2.5 ${
        isLightMode
          ? "bg-black/[0.025] border-black/[0.07]"
          : "bg-white/[0.02] border-white/[0.06]"
      }`}
    >
      <div>
        <div className={`text-[12px] font-medium ${textMain}`}>
          {isId ? "Variasi Layout Pengaturan Cepat" : "Quick Settings Layout Style"}
        </div>
        <div className={`text-[11px] ${textSub}`}>
          {isId
            ? "Pilih tampilan Win11, Bento Control Center, Compact Pills, atau Vertical Fader"
            : "Choose Win11, Bento Control Center, Compact Pills, or Vertical Fader layout"}
        </div>
      </div>

      <div
        className="grid grid-cols-2 gap-2"
        role="radiogroup"
        aria-label={isId ? "Variasi layout Pengaturan Cepat" : "Quick Settings layout style"}
      >
        {QUICK_SETTINGS_STYLES.map((opt) => {
          const active = value === opt.id;
          return (
            <button
              key={opt.id}
              type="button"
              role="radio"
              aria-checked={active}
              onClick={() => onChange(opt.id)}
              className={`flex flex-col items-start gap-1.5 p-2 rounded-[10px] border text-left transition-colors cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                active
                  ? isLightMode
                    ? "bg-blue-500/[0.10] border-blue-500/50"
                    : "bg-blue-500/[0.14] border-blue-400/50"
                  : isLightMode
                    ? "bg-white/70 border-black/[0.07] hover:bg-white"
                    : "bg-white/[0.025] border-white/[0.07] hover:bg-white/[0.05]"
              }`}
            >
              <QuickSettingsWireframe id={opt.id} active={active} isLightMode={isLightMode} />
              <div className="w-full min-w-0 px-0.5">
                <div className={`text-[11.5px] font-medium truncate ${textMain}`}>
                  {isId ? opt.labelId : opt.labelEn}
                </div>
                <div className={`text-[10.5px] truncate ${textSub}`}>
                  {isId ? opt.descId : opt.descEn}
                </div>
              </div>
            </button>
          );
        })}
      </div>
    </div>
  );
};

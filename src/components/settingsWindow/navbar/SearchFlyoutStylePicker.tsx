import React from "react";
import type { NavbarSearchFlyoutStyle } from "../../../types/navbar";

interface SearchFlyoutStylePickerProps {
  value: NavbarSearchFlyoutStyle;
  onChange: (style: NavbarSearchFlyoutStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface SearchFlyoutOption {
  id: NavbarSearchFlyoutStyle;
  labelId: string;
  labelEn: string;
  descId: string;
  descEn: string;
}

const SEARCH_FLYOUT_STYLES: SearchFlyoutOption[] = [
  {
    id: "panel",
    labelId: "Win11 Panel",
    labelEn: "Win11 Panel",
    descId: "Panel 2 kolom & pratinjau kanan",
    descEn: "2-column panel & right preview",
  },
  {
    id: "spotlight",
    labelId: "Spotlight Bar",
    labelEn: "Spotlight Bar",
    descId: "Command bar ringkas & aksi cepat",
    descEn: "Sleek command bar & quick actions",
  },
  {
    id: "spotlight_split",
    labelId: "Spotlight Split",
    labelEn: "Spotlight Split",
    descId: "Command bar dengan daftar & pratinjau",
    descEn: "Command bar with list & preview",
  },
  {
    id: "compact",
    labelId: "Compact Launcher",
    labelEn: "Compact Launcher",
    descId: "Daftar 1 kolom hemat ruang",
    descEn: "Slim single-column launcher",
  },
];

const SearchWireframe: React.FC<{
  id: NavbarSearchFlyoutStyle;
  active: boolean;
  isLightMode: boolean;
}> = ({ id, active, isLightMode }) => {
  const screenBg = isLightMode ? "#e8ecf3" : "#151821";
  const panelBg = isLightMode ? "#ffffff" : "#1d2230";
  const frameStroke = active
    ? "#3b82f6"
    : isLightMode
      ? "rgba(15,23,42,0.14)"
      : "rgba(255,255,255,0.12)";
  const chip = isLightMode ? "rgba(15,23,42,0.18)" : "rgba(255,255,255,0.20)";
  const chipSoft = isLightMode ? "rgba(15,23,42,0.09)" : "rgba(255,255,255,0.09)";
  const accent = active ? "#3b82f6" : isLightMode ? "rgba(15,23,42,0.28)" : "rgba(255,255,255,0.28)";

  return (
    <svg viewBox="0 0 112 64" className="w-full h-[54px]" aria-hidden="true">
      <rect x="1" y="1" width="110" height="62" rx="9" fill={screenBg} stroke={frameStroke} strokeWidth="1.2" />

      {id === "panel" && (
        <>
          <rect x="9" y="7" width="94" height="50" rx="6" fill={panelBg} stroke={frameStroke} strokeWidth="0.9" />
          <rect x="14" y="11" width="84" height="6.5" rx="3.25" fill={chipSoft} />
          <rect x="14" y="20" width="14" height="3.5" rx="1.75" fill={accent} />
          <rect x="30" y="20" width="14" height="3.5" rx="1.75" fill={chipSoft} />
          <rect x="46" y="20" width="14" height="3.5" rx="1.75" fill={chipSoft} />
          <rect x="14" y="27" width="44" height="6" rx="2.5" fill={chip} />
          <rect x="14" y="35" width="44" height="6" rx="2.5" fill={chipSoft} />
          <rect x="14" y="43" width="44" height="6" rx="2.5" fill={chipSoft} />
          <rect x="63" y="27" width="35" height="25" rx="4" fill={chipSoft} />
          <rect x="74" y="31" width="13" height="9" rx="2.5" fill={accent} />
          <rect x="68" y="44" width="25" height="4" rx="2" fill={chip} />
        </>
      )}

      {id === "spotlight" && (
        <>
          <rect x="14" y="16" width="84" height="35" rx="7" fill={panelBg} stroke={frameStroke} strokeWidth="1" />
          <circle cx="22.5" cy="23.5" r="2.6" fill="none" stroke={accent} strokeWidth="1.3" />
          <rect x="28" y="21.8" width="46" height="3.4" rx="1.7" fill={chip} />
          <rect x="82" y="21.5" width="11" height="4" rx="2" fill={chipSoft} />
          <line x1="18" y1="29.5" x2="94" y2="29.5" stroke={chipSoft} strokeWidth="1" />
          <rect x="18" y="32.5" width="76" height="5.5" rx="2.2" fill={accent} fillOpacity="0.22" />
          <rect x="21" y="34" width="30" height="2.6" rx="1.3" fill={accent} />
          <rect x="18" y="40.5" width="76" height="5.5" rx="2.2" fill={chipSoft} />
          <rect x="34" y="55" width="44" height="3.5" rx="1.75" fill={chipSoft} />
        </>
      )}

      {id === "spotlight_split" && (
        <>
          <rect x="11" y="11" width="90" height="40" rx="7" fill={panelBg} stroke={frameStroke} strokeWidth="1" />
          <circle cx="19" cy="17.5" r="2.3" fill="none" stroke={accent} strokeWidth="1.2" />
          <rect x="24" y="16" width="44" height="3" rx="1.5" fill={chip} />
          <line x1="15" y1="22.5" x2="97" y2="22.5" stroke={chipSoft} strokeWidth="1" />
          <rect x="15" y="25.5" width="43" height="5.5" rx="2" fill={accent} fillOpacity="0.24" />
          <rect x="15" y="33" width="43" height="5.5" rx="2" fill={chipSoft} />
          <rect x="15" y="40.5" width="43" height="5.5" rx="2" fill={chipSoft} />
          <rect x="62" y="25.5" width="35" height="21" rx="4" fill={chipSoft} />
          <rect x="74" y="28.5" width="11" height="8" rx="2.2" fill={accent} />
          <rect x="67" y="39.5" width="25" height="3.5" rx="1.75" fill={chip} />
          <rect x="34" y="55" width="44" height="3.5" rx="1.75" fill={chipSoft} />
        </>
      )}

      {id === "compact" && (
        <>
          <rect x="24" y="7" width="64" height="50" rx="6" fill={panelBg} stroke={frameStroke} strokeWidth="0.9" />
          <rect x="29" y="11" width="54" height="6" rx="3" fill={chipSoft} />
          {[0, 1, 2, 3].map((i) => (
            <rect key={i} x={30 + i * 13.5} y="20" width="10" height="8" rx="2.5" fill={i === 0 ? accent : chip} />
          ))}
          <rect x="29" y="31.5" width="54" height="5.5" rx="2.2" fill={chip} />
          <rect x="29" y="39" width="54" height="5.5" rx="2.2" fill={chipSoft} />
          <rect x="29" y="46.5" width="54" height="5.5" rx="2.2" fill={chipSoft} />
        </>
      )}
    </svg>
  );
};

export const SearchFlyoutStylePicker: React.FC<SearchFlyoutStylePickerProps> = ({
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
          {isId ? "Variasi Desain Flyout Cari" : "Search Flyout Layout Style"}
        </div>
        <div className={`text-[11px] ${textSub}`}>
          {isId
            ? "Pilih panel Win11, command bar Spotlight, atau launcher ringkas"
            : "Choose Win11 panel, Spotlight command bar, or compact launcher"}
        </div>
      </div>

      <div
        className="grid grid-cols-2 gap-2"
        role="radiogroup"
        aria-label={isId ? "Variasi desain flyout Cari" : "Search flyout layout style"}
      >
        {SEARCH_FLYOUT_STYLES.map((opt) => {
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
              <SearchWireframe id={opt.id} active={active} isLightMode={isLightMode} />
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

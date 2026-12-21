import React from "react";
import type { NavbarStartMenuStyle } from "../../../types/navbar";

interface StartMenuStylePickerProps {
  value: NavbarStartMenuStyle;
  onChange: (style: NavbarStartMenuStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface StyleOption {
  id: NavbarStartMenuStyle;
  labelId: string;
  labelEn: string;
  descId: string;
  descEn: string;
}

const START_MENU_STYLES: StyleOption[] = [
  {
    id: "classic",
    labelId: "Win11 Classic",
    labelEn: "Win11 Classic",
    descId: "Cari, disematkan & terbaru",
    descEn: "Search, pinned & recent",
  },
  {
    id: "launchpad",
    labelId: "Launchpad Grid",
    labelEn: "Launchpad Grid",
    descId: "Grid aplikasi penuh & bersih",
    descEn: "Clean full app grid",
  },
  {
    id: "dual_pane",
    labelId: "Dual-Pane",
    labelEn: "Dual-Pane",
    descId: "Sidebar pintasan & grid kanan",
    descEn: "Quick sidebar & app grid",
  },
  {
    id: "compact",
    labelId: "Compact Minimal",
    labelEn: "Compact Minimal",
    descId: "Ringkas & hemat ruang layar",
    descEn: "Smaller focused layout",
  },
];

const StyleWireframe: React.FC<{
  id: NavbarStartMenuStyle;
  active: boolean;
  isLightMode: boolean;
}> = ({ id, active, isLightMode }) => {
  const frameBg = isLightMode ? "#e8ecf3" : "#151821";
  const frameStroke = active
    ? "#3b82f6"
    : isLightMode
      ? "rgba(15,23,42,0.14)"
      : "rgba(255,255,255,0.12)";
  const chip = isLightMode ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.18)";
  const chipSoft = isLightMode ? "rgba(15,23,42,0.09)" : "rgba(255,255,255,0.09)";
  const accent = active ? "#3b82f6" : isLightMode ? "rgba(15,23,42,0.28)" : "rgba(255,255,255,0.28)";

  return (
    <svg viewBox="0 0 112 64" className="w-full h-[54px]" aria-hidden="true">
      <rect x="1" y="1" width="110" height="62" rx="9" fill={frameBg} stroke={frameStroke} strokeWidth="1.2" />
      {id === "classic" && (
        <>
          <rect x="10" y="8" width="92" height="7" rx="3.5" fill={chipSoft} />
          {[0, 1, 2, 3, 4].map((c) => (
            <React.Fragment key={c}>
              <rect x={12 + c * 18.5} y="20" width="12" height="9" rx="2.5" fill={c === 0 ? accent : chip} />
              <rect x={12 + c * 18.5} y="32" width="12" height="9" rx="2.5" fill={chip} />
            </React.Fragment>
          ))}
          <rect x="10" y="46" width="43" height="6" rx="2" fill={chipSoft} />
          <rect x="59" y="46" width="43" height="6" rx="2" fill={chipSoft} />
          <rect x="10" y="55.5" width="22" height="3.5" rx="1.75" fill={chipSoft} />
          <circle cx="99" cy="57.2" r="2.2" fill={accent} />
        </>
      )}
      {id === "launchpad" && (
        <>
          <rect x="26" y="7" width="60" height="6.5" rx="3.25" fill={chipSoft} />
          {[0, 1, 2, 3, 4].map((c) => (
            <React.Fragment key={c}>
              <rect x={12 + c * 18.5} y="18" width="12.5" height="10" rx="3" fill={c === 2 ? accent : chip} />
              <rect x={12 + c * 18.5} y="31" width="12.5" height="10" rx="3" fill={chip} />
              <rect x={12 + c * 18.5} y="44" width="12.5" height="10" rx="3" fill={chipSoft} />
            </React.Fragment>
          ))}
        </>
      )}
      {id === "dual_pane" && (
        <>
          <rect x="6" y="6" width="32" height="52" rx="6" fill={chipSoft} />
          <circle cx="14" cy="14" r="3.5" fill={accent} />
          <rect x="20" y="12.5" width="14" height="3" rx="1.5" fill={chip} />
          <rect x="10" y="23" width="24" height="4" rx="2" fill={chip} />
          <rect x="10" y="30" width="20" height="4" rx="2" fill={chipSoft} />
          <rect x="10" y="37" width="22" height="4" rx="2" fill={chipSoft} />
          <circle cx="13" cy="52" r="2.2" fill={accent} />
          <rect x="44" y="8" width="60" height="6.5" rx="3.25" fill={chipSoft} />
          {[0, 1, 2, 3].map((c) => (
            <React.Fragment key={c}>
              <rect x={45 + c * 15} y="20" width="11" height="10" rx="2.5" fill={c === 0 ? accent : chip} />
              <rect x={45 + c * 15} y="33" width="11" height="10" rx="2.5" fill={chip} />
              <rect x={45 + c * 15} y="46" width="11" height="10" rx="2.5" fill={chipSoft} />
            </React.Fragment>
          ))}
        </>
      )}
      {id === "compact" && (
        <>
          <rect x="22" y="6" width="68" height="52" rx="7" fill={chipSoft} stroke={frameStroke} strokeWidth="0.9" />
          <rect x="28" y="11" width="56" height="6" rx="3" fill={chip} />
          {[0, 1, 2, 3].map((c) => (
            <React.Fragment key={c}>
              <rect x={29 + c * 14} y="21" width="10" height="9" rx="2.5" fill={c === 0 ? accent : chip} />
              <rect x={29 + c * 14} y="33" width="10" height="9" rx="2.5" fill={chip} />
            </React.Fragment>
          ))}
          <rect x="28" y="48" width="22" height="4" rx="2" fill={chip} />
          <circle cx="81" cy="50" r="2.2" fill={accent} />
        </>
      )}
    </svg>
  );
};

export const StartMenuStylePicker: React.FC<StartMenuStylePickerProps> = ({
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
      <div className="flex items-center justify-between gap-2">
        <div>
          <div className={`text-[12px] font-medium ${textMain}`}>
            {isId ? "Variasi Desain Menu Mulai" : "Start Menu Layout Style"}
          </div>
          <div className={`text-[11px] ${textSub}`}>
            {isId
              ? "Pilih tampilan flyout Menu Mulai Gili"
              : "Choose the Gili Start Menu flyout layout"}
          </div>
        </div>
      </div>

      <div className="grid grid-cols-2 gap-2" role="radiogroup" aria-label={isId ? "Variasi desain Menu Mulai" : "Start Menu layout style"}>
        {START_MENU_STYLES.map((opt) => {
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
              <StyleWireframe id={opt.id} active={active} isLightMode={isLightMode} />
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

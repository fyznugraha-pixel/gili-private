import React from "react";
import { Search } from "lucide-react";
import type { NavbarSearchButtonStyle } from "../../../types/navbar";

interface SearchButtonStylePickerProps {
  value: NavbarSearchButtonStyle;
  accentColor: string;
  onChange: (style: NavbarSearchButtonStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface SearchStyleOption {
  id: NavbarSearchButtonStyle;
  labelId: string;
  labelEn: string;
  descId: string;
  descEn: string;
}

const SEARCH_STYLE_OPTIONS: SearchStyleOption[] = [
  {
    id: "icon",
    labelId: "Ikon Saja",
    labelEn: "Icon Only",
    descId: "Kaca pembesar minimalis",
    descEn: "Minimal magnifying glass",
  },
  {
    id: "pill",
    labelId: "Search Pill",
    labelEn: "Search Pill",
    descId: "Kapsul pencarian ala Win11",
    descEn: "Win11 search capsule",
  },
  {
    id: "spotlight",
    labelId: "Spotlight Pill",
    labelEn: "Spotlight Pill",
    descId: "Kapsul + hint Win+S",
    descEn: "Capsule with Win+S hint",
  },
  {
    id: "circle",
    labelId: "Glass Circle",
    labelEn: "Glass Circle",
    descId: "Lencana bulat dengan aksen",
    descEn: "Circular badge with accent",
  },
];

const SearchStylePreview: React.FC<{
  id: NavbarSearchButtonStyle;
  accentColor: string;
  isLightMode: boolean;
  isId: boolean;
}> = ({ id, accentColor, isLightMode, isId }) => {
  const iconCol = isLightMode ? "text-slate-700" : "text-white/85";
  const subCol = isLightMode ? "text-slate-500" : "text-white/55";
  const pillBg = isLightMode
    ? "bg-white/85 border-black/[0.10]"
    : "bg-white/[0.08] border-white/[0.12]";

  if (id === "icon") {
    return (
      <div className="h-[28px] flex items-center justify-center">
        <Search size={15} strokeWidth={1.9} className={iconCol} aria-hidden="true" />
      </div>
    );
  }

  if (id === "circle") {
    return (
      <div className="h-[28px] flex items-center justify-center">
        <span
          style={{ borderColor: accentColor }}
          className={`w-[26px] h-[26px] rounded-full border flex items-center justify-center ${
            isLightMode ? "bg-white/80" : "bg-white/[0.07]"
          }`}
        >
          <Search size={13} strokeWidth={2} className={iconCol} aria-hidden="true" />
        </span>
      </div>
    );
  }

  if (id === "spotlight") {
    return (
      <div className="h-[28px] flex items-center">
        <span className={`inline-flex items-center gap-1.5 h-[24px] px-2 rounded-full border ${pillBg}`}>
          <Search size={11.5} strokeWidth={2} className={iconCol} aria-hidden="true" />
          <span className={`text-[10px] font-medium ${subCol}`}>{isId ? "Cari" : "Search"}</span>
          <span
            className={`ml-1 px-1.5 py-[1px] rounded-[5px] text-[8.5px] font-semibold border ${
              isLightMode
                ? "bg-black/[0.05] border-black/[0.08] text-slate-600"
                : "bg-white/[0.08] border-white/[0.10] text-white/70"
            }`}
          >
            Win+S
          </span>
        </span>
      </div>
    );
  }

  return (
    <div className="h-[28px] flex items-center">
      <span className={`inline-flex items-center gap-1.5 h-[24px] px-2.5 pr-4 rounded-full border ${pillBg}`}>
        <Search size={11.5} strokeWidth={2} className={iconCol} aria-hidden="true" />
        <span className={`text-[10px] font-medium ${subCol}`}>{isId ? "Cari..." : "Search..."}</span>
      </span>
    </div>
  );
};

export const SearchButtonStylePicker: React.FC<SearchButtonStylePickerProps> = ({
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
          {isId ? "Variasi Tombol Pencarian" : "Search Button Style"}
        </div>
        <div className={`text-[10.5px] ${textSub}`}>
          {isId
            ? "Ubah bentuk tombol Search di taskbar (otomatis ringkas saat dock vertikal)"
            : "Customize the Search trigger on the taskbar (automatically compacts on vertical docks)"}
        </div>
      </div>

      <div
        className="grid grid-cols-2 gap-2"
        role="radiogroup"
        aria-label={isId ? "Variasi tombol pencarian" : "Search button style"}
      >
        {SEARCH_STYLE_OPTIONS.map((opt) => {
          const active = value === opt.id;
          return (
            <button
              key={opt.id}
              type="button"
              role="radio"
              aria-checked={active}
              onClick={() => onChange(opt.id)}
              className={`flex flex-col items-start gap-1.5 p-2.5 rounded-[10px] border text-left transition-colors cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                active
                  ? isLightMode
                    ? "bg-blue-500/[0.10] border-blue-500/50"
                    : "bg-blue-500/[0.14] border-blue-400/50"
                  : isLightMode
                    ? "bg-black/[0.025] border-black/[0.07] hover:bg-black/[0.045]"
                    : "bg-white/[0.025] border-white/[0.07] hover:bg-white/[0.05]"
              }`}
            >
              <SearchStylePreview
                id={opt.id}
                accentColor={accentColor}
                isLightMode={isLightMode}
                isId={isId}
              />
              <div className="w-full min-w-0">
                <div className={`text-[11.5px] font-medium truncate ${textTitle}`}>
                  {isId ? opt.labelId : opt.labelEn}
                </div>
                <div className={`text-[10px] truncate ${textSub}`}>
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

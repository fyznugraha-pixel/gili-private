import React from "react";
import type { NavbarClockStyle } from "../../../types/navbar";

interface ClockStylePickerProps {
  value: NavbarClockStyle;
  accentColor: string;
  onChange: (style: NavbarClockStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface ClockStyleOption {
  id: NavbarClockStyle;
  labelId: string;
  labelEn: string;
}

const CLOCK_STYLE_OPTIONS: ClockStyleOption[] = [
  { id: "stacked", labelId: "Tumpuk", labelEn: "Stacked" },
  { id: "inline", labelId: "Sebaris", labelEn: "Inline" },
  { id: "clock_only", labelId: "Jam Saja", labelEn: "Clock Only" },
  { id: "pill", labelId: "Kapsul", labelEn: "Pill" },
  { id: "analog_digital", labelId: "Analog + Jam", labelEn: "Analog + Time" },
  { id: "with_seconds", labelId: "Detik Aktif", labelEn: "Live Seconds" },
  { id: "split_badge", labelId: "Badge Tanggal", labelEn: "Date Badge" },
  { id: "analog_only", labelId: "Analog Dial", labelEn: "Analog Dial" },
  { id: "flip_tiles", labelId: "Flip Retro", labelEn: "Flip Cards" },
  { id: "day_pill", labelId: "Tag Hari", labelEn: "Day Accent" },
  { id: "editorial", labelId: "Editorial Serif", labelEn: "Editorial" },
  { id: "mono_code", labelId: "Terminal Mono", labelEn: "Mono Tech" },
];

const ClockStylePreview: React.FC<{
  id: NavbarClockStyle;
  accentColor: string;
  isLightMode: boolean;
  isId: boolean;
}> = ({ id, accentColor, isLightMode, isId }) => {
  const main = isLightMode ? "text-slate-800" : "text-white/95";
  const sub = isLightMode ? "text-slate-500" : "text-white/55";
  const day = isId ? "Min, 20 Des" : "Sun, 20 Dec";
  const shortDay = isId ? "Min 20" : "Sun 20";
  const dayCode = isId ? "MIN" : "SUN";
  const monCode = isId ? "DES" : "DEC";
  const stroke = isLightMode ? "#1e293b" : "#f8fafc";

  if (id === "inline") {
    return (
      <div className="h-[30px] flex items-center gap-1.5 tabular-nums">
        <span className={`text-[11.5px] font-semibold ${main}`}>18:24</span>
        <span className={`text-[10px] ${sub}`}>· {shortDay}</span>
      </div>
    );
  }

  if (id === "clock_only") {
    return (
      <div className="h-[30px] flex items-center tabular-nums">
        <span className={`text-[13.5px] font-semibold tracking-tight ${main}`}>18:24</span>
      </div>
    );
  }

  if (id === "pill") {
    return (
      <div className="h-[30px] flex items-center">
        <span
          className={`inline-flex flex-col items-center justify-center px-2.5 py-0.5 rounded-full border leading-none tabular-nums ${
            isLightMode
              ? "bg-white/85 border-black/[0.10]"
              : "bg-white/[0.08] border-white/[0.12]"
          }`}
        >
          <span className={`text-[10.5px] font-semibold ${main}`}>18:24</span>
          <span className={`text-[8.5px] mt-[1px] ${sub}`}>{shortDay}</span>
        </span>
      </div>
    );
  }

  if (id === "analog_digital") {
    return (
      <div className="h-[30px] flex items-center gap-1.5 tabular-nums">
        <svg width="18" height="18" viewBox="0 0 20 20" aria-hidden="true" className="shrink-0">
          <circle cx="10" cy="10" r="8" fill="none" stroke={stroke} strokeOpacity="0.82" strokeWidth="1.4" />
          <line x1="10" y1="10" x2="10" y2="5.6" stroke={stroke} strokeWidth="1.4" strokeLinecap="round" />
          <line x1="10" y1="10" x2="13.8" y2="11.6" stroke={accentColor} strokeWidth="1.35" strokeLinecap="round" />
          <circle cx="10" cy="10" r="1.2" fill={accentColor} />
        </svg>
        <span className={`text-[11.5px] font-semibold ${main}`}>18:24</span>
      </div>
    );
  }

  if (id === "with_seconds") {
    return (
      <div className="h-[30px] flex flex-col items-end justify-center leading-tight tabular-nums">
        <div className="flex items-baseline gap-0.5">
          <span className={`text-[11.5px] font-semibold ${main}`}>18:24</span>
          <span className="text-[9px] font-semibold" style={{ color: accentColor }}>
            :09
          </span>
        </div>
        <span className={`text-[8.5px] ${sub}`}>{day}</span>
      </div>
    );
  }

  if (id === "split_badge") {
    return (
      <div className="h-[30px] flex items-center gap-1.5 tabular-nums">
        <span
          className={`w-[21px] h-[22px] rounded-[5px] border overflow-hidden flex flex-col items-center justify-between ${
            isLightMode
              ? "bg-white/90 border-black/[0.12]"
              : "bg-white/[0.08] border-white/[0.14]"
          }`}
        >
          <span
            className="w-full text-[6px] font-bold text-white text-center leading-[8px] tracking-tight"
            style={{ backgroundColor: accentColor }}
          >
            {monCode}
          </span>
          <span className={`text-[9.5px] font-bold leading-[12px] ${main}`}>20</span>
        </span>
        <div className="flex flex-col items-start justify-center leading-tight">
          <span className={`text-[11px] font-semibold ${main}`}>18:24</span>
          <span className={`text-[8.5px] ${sub}`}>{dayCode}</span>
        </div>
      </div>
    );
  }

  if (id === "analog_only") {
    return (
      <div className="h-[30px] flex items-center justify-center">
        <svg width="24" height="24" viewBox="0 0 24 24" aria-hidden="true">
          <circle
            cx="12"
            cy="12"
            r="9.8"
            fill={stroke}
            fillOpacity={isLightMode ? "0.06" : "0.09"}
            stroke={stroke}
            strokeOpacity="0.82"
            strokeWidth="1.4"
          />
          <line x1="12" y1="3.6" x2="12" y2="5.1" stroke={stroke} strokeOpacity="0.6" strokeWidth="1.2" strokeLinecap="round" />
          <line x1="12" y1="18.9" x2="12" y2="20.4" stroke={stroke} strokeOpacity="0.6" strokeWidth="1.2" strokeLinecap="round" />
          <line x1="3.6" y1="12" x2="5.1" y2="12" stroke={stroke} strokeOpacity="0.6" strokeWidth="1.2" strokeLinecap="round" />
          <line x1="18.9" y1="12" x2="20.4" y2="12" stroke={stroke} strokeOpacity="0.6" strokeWidth="1.2" strokeLinecap="round" />
          <line x1="12" y1="12" x2="12" y2="6.8" stroke={stroke} strokeWidth="1.6" strokeLinecap="round" />
          <line x1="12" y1="12" x2="16.4" y2="14.2" stroke={stroke} strokeOpacity="0.88" strokeWidth="1.35" strokeLinecap="round" />
          <line x1="12" y1="12" x2="8.8" y2="16.4" stroke={accentColor} strokeWidth="1.0" strokeLinecap="round" />
          <circle cx="12" cy="12" r="1.4" fill={accentColor} />
        </svg>
      </div>
    );
  }

  if (id === "flip_tiles") {
    const tileCls = isLightMode
      ? "bg-slate-900/[0.08] border-black/[0.12] text-slate-900"
      : "bg-white/[0.11] border-white/[0.16] text-white";
    const splitCls = isLightMode ? "bg-black/15" : "bg-black/45";
    return (
      <div className="h-[30px] flex items-center gap-1 tabular-nums">
        {["18", "24"].map((seg, i) => (
          <React.Fragment key={seg}>
            <span className={`relative inline-flex items-center justify-center w-[22px] h-[22px] rounded-[5px] border text-[11px] font-bold ${tileCls}`}>
              {seg}
              <span className={`absolute inset-x-0 top-1/2 h-[1px] ${splitCls}`} />
            </span>
            {i === 0 && <span className="text-[11px] font-bold leading-none" style={{ color: accentColor }}>:</span>}
          </React.Fragment>
        ))}
      </div>
    );
  }

  if (id === "day_pill") {
    return (
      <div className="h-[30px] flex items-center gap-1.5 tabular-nums">
        <span
          className="px-1.5 py-[2px] rounded-[5px] text-[8.5px] font-bold text-white leading-none tracking-wide"
          style={{ backgroundColor: accentColor }}
        >
          {dayCode}
        </span>
        <div className="flex flex-col items-start justify-center leading-tight">
          <span className={`text-[11px] font-semibold ${main}`}>18:24</span>
          <span className={`text-[8.5px] ${sub}`}>20 {monCode}</span>
        </div>
      </div>
    );
  }

  if (id === "editorial") {
    return (
      <div className="h-[30px] flex flex-col items-center justify-center leading-tight tabular-nums">
        <span className={`text-[13px] font-semibold tracking-tight ${main}`} style={{ fontFamily: "Georgia, Cambria, serif" }}>
          18:24
        </span>
        <span className={`text-[7.5px] uppercase tracking-[0.12em] ${sub}`}>
          {dayCode} · 20 {monCode}
        </span>
      </div>
    );
  }

  if (id === "mono_code") {
    return (
      <div className="h-[30px] flex items-center">
        <span
          className={`inline-flex items-center gap-0.5 px-1.5 py-1 rounded-[5px] border text-[10px] font-semibold leading-none tabular-nums ${
            isLightMode
              ? "bg-slate-900/[0.06] border-black/[0.12] text-slate-900"
              : "bg-white/[0.07] border-white/[0.14] text-white/95"
          }`}
          style={{ fontFamily: "Consolas, monospace" }}
        >
          18<span style={{ color: accentColor }}>:</span>24<span style={{ color: accentColor }}>:</span>09
        </span>
      </div>
    );
  }

  return (
    <div className="h-[30px] flex flex-col items-end justify-center leading-tight tabular-nums">
      <span className={`text-[11px] font-semibold ${main}`}>18:24</span>
      <span className={`text-[9px] ${sub}`}>{day}</span>
    </div>
  );
};

export const ClockStylePicker: React.FC<ClockStylePickerProps> = ({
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
          {isId ? "Variasi Jam & Tanggal" : "Clock & Date Style"}
        </div>
        <div className={`text-[10.5px] ${textSub}`}>
          {isId
            ? "Atur tampilan jam & tanggal di sudut taskbar"
            : "Customize the taskbar clock and date display"}
        </div>
      </div>

      <div
        className="grid grid-cols-3 gap-2"
        role="radiogroup"
        aria-label={isId ? "Variasi jam dan tanggal" : "Clock and date style"}
      >
        {CLOCK_STYLE_OPTIONS.map((opt) => {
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
              <ClockStylePreview
                id={opt.id}
                accentColor={accentColor}
                isLightMode={isLightMode}
                isId={isId}
              />
              <span className={`text-[10.5px] font-medium truncate w-full ${textTitle}`}>
                {isId ? opt.labelId : opt.labelEn}
              </span>
            </button>
          );
        })}
      </div>
    </div>
  );
};

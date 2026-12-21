import React, { useId } from "react";
import type { NavbarStartIconStyle } from "../../../types/navbar";

interface StartIconStylePickerProps {
  value: NavbarStartIconStyle;
  accentColor: string;
  onChange: (style: NavbarStartIconStyle) => void;
  isLightMode?: boolean;
  isId?: boolean;
}

interface StartIconOption {
  id: NavbarStartIconStyle;
  labelId: string;
  labelEn: string;
}

const START_ICON_OPTIONS: StartIconOption[] = [
  { id: "windows11", labelId: "Windows 11", labelEn: "Windows 11" },
  { id: "monochrome", labelId: "Monokrom", labelEn: "Monochrome" },
  { id: "classic", labelId: "Windows 10", labelEn: "Windows 10" },
  { id: "win7_orb", labelId: "Win 7 Orb", labelEn: "Win 7 Orb" },
  { id: "win_retro", labelId: "Win Retro", labelEn: "Win Retro" },
  { id: "win_accent", labelId: "Accent Panes", labelEn: "Accent Panes" },
  { id: "win_outline", labelId: "Fluent Outline", labelEn: "Fluent Outline" },
  { id: "aurora_tile", labelId: "Fluent Glass", labelEn: "Fluent Glass" },
  { id: "win_bloom", labelId: "Fluent Bloom", labelEn: "Fluent Bloom" },
  { id: "win_pearl", labelId: "Vista Pearl", labelEn: "Vista Pearl" },
  { id: "win_metro", labelId: "Metro Tiles", labelEn: "Metro Tiles" },
  { id: "grid", labelId: "App Grid", labelEn: "App Grid" },
];

export const StartButtonGlyphSvg: React.FC<{
  style: NavbarStartIconStyle;
  accentColor?: string;
  isLightMode?: boolean;
  size?: number;
}> = ({ style, accentColor = "#38bdf8", isLightMode = false, size = 18 }) => {
  const uid = useId().replace(/:/g, "");
  const ink = isLightMode ? "#0f172a" : "#f8fafc";
  const inkMuted = isLightMode ? "rgba(15,23,42,0.58)" : "rgba(248,250,252,0.68)";

  switch (style) {
    case "monochrome":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <rect x="2.5" y="2.5" width="8.6" height="8.6" rx="1.8" fill={ink} />
          <rect x="12.9" y="2.5" width="8.6" height="8.6" rx="1.8" fill={inkMuted} />
          <rect x="2.5" y="12.9" width="8.6" height="8.6" rx="1.8" fill={inkMuted} />
          <rect x="12.9" y="12.9" width="8.6" height="8.6" rx="1.8" fill={ink} />
        </svg>
      );

    case "classic":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <polygon points="3,5.6 11,4.4 11,11.3 3,11.3" fill="#7dd3fc" />
          <polygon points="12.4,4.2 21,3 21,11.3 12.4,11.3" fill="#38bdf8" />
          <polygon points="3,12.7 11,12.7 11,19.6 3,18.4" fill="#38bdf8" />
          <polygon points="12.4,12.7 21,12.7 21,21 12.4,19.8" fill="#0ea5e9" />
        </svg>
      );

    case "win7_orb":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <defs>
            <radialGradient id={`w7bg-${uid}`} cx="50%" cy="88%" r="75%">
              <stop offset="0%" stopColor="#38bdf8" />
              <stop offset="48%" stopColor="#075985" />
              <stop offset="100%" stopColor="#0b1526" />
            </radialGradient>
            <linearGradient id={`w7gloss-${uid}`} x1="0" y1="0" x2="0" y2="1">
              <stop offset="0%" stopColor="#ffffff" stopOpacity="0.62" />
              <stop offset="100%" stopColor="#ffffff" stopOpacity="0.04" />
            </linearGradient>
          </defs>
          <circle cx="12" cy="12" r="9.6" fill={`url(#w7bg-${uid})`} stroke="#7dd3fc" strokeOpacity="0.58" strokeWidth="1.15" />
          <ellipse cx="12" cy="7.4" rx="6.6" ry="3.6" fill={`url(#w7gloss-${uid})`} />
          <path d="M7.2 8.2 Q9.3 7.3 11.4 8.2 L11.1 11.5 Q9.2 10.7 7.0 11.5 Z" fill="#f25022" />
          <path d="M12.5 8.5 Q14.7 9.4 16.9 8.5 L16.6 11.8 Q14.6 12.6 12.3 11.8 Z" fill="#7fba00" />
          <path d="M6.9 12.5 Q9.0 11.6 11.1 12.5 L10.8 15.8 Q8.8 15.0 6.7 15.8 Z" fill="#00a4ef" />
          <path d="M12.2 12.8 Q14.4 13.7 16.6 12.8 L16.3 16.1 Q14.2 16.9 12.0 16.1 Z" fill="#ffb900" />
        </svg>
      );

    case "win_retro":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <path d="M3.2 5.4 Q7.2 3.8 11.2 5.4 L10.4 11.3 Q6.8 9.9 2.8 11.3 Z" fill="#f25022" />
          <path d="M12.9 5.9 Q16.9 7.5 21.0 5.9 L20.2 11.8 Q16.5 13.2 12.2 11.8 Z" fill="#7fba00" />
          <path d="M2.6 12.8 Q6.6 11.2 10.6 12.8 L9.8 18.7 Q6.2 17.3 2.2 18.7 Z" fill="#00a4ef" />
          <path d="M12.2 13.3 Q16.2 14.9 20.4 13.3 L19.6 19.2 Q15.9 20.6 11.5 19.2 Z" fill="#ffb900" />
        </svg>
      );

    case "win_accent":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <rect x="2.5" y="2.5" width="8.6" height="8.6" rx="1.8" fill={accentColor} />
          <rect x="2.5" y="2.5" width="8.6" height="8.6" rx="1.8" fill="#ffffff" fillOpacity="0.28" />
          <rect x="12.9" y="2.5" width="8.6" height="8.6" rx="1.8" fill={accentColor} fillOpacity="0.82" />
          <rect x="2.5" y="12.9" width="8.6" height="8.6" rx="1.8" fill={accentColor} fillOpacity="0.82" />
          <rect x="12.9" y="12.9" width="8.6" height="8.6" rx="1.8" fill={accentColor} />
        </svg>
      );

    case "win_outline":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <rect x="3" y="3" width="7.9" height="7.9" rx="1.8" fill={ink} fillOpacity="0.14" stroke={ink} strokeWidth="1.5" />
          <rect x="13.1" y="3" width="7.9" height="7.9" rx="1.8" fill="none" stroke={ink} strokeOpacity="0.72" strokeWidth="1.5" />
          <rect x="3" y="13.1" width="7.9" height="7.9" rx="1.8" fill="none" stroke={ink} strokeOpacity="0.72" strokeWidth="1.5" />
          <rect x="13.1" y="13.1" width="7.9" height="7.9" rx="1.8" fill={ink} fillOpacity="0.14" stroke={ink} strokeWidth="1.5" />
        </svg>
      );

    case "aurora_tile":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <defs>
            <linearGradient id={`fglass-${uid}`} x1="0" y1="0" x2="1" y2="1">
              <stop offset="0%" stopColor="#38bdf8" />
              <stop offset="55%" stopColor="#0284c7" />
              <stop offset="100%" stopColor="#1d4ed8" />
            </linearGradient>
          </defs>
          <rect x="2" y="2" width="20" height="20" rx="5.5" fill={`url(#fglass-${uid})`} />
          <rect x="2.6" y="2.6" width="18.8" height="18.8" rx="4.9" fill="none" stroke="#ffffff" strokeOpacity="0.34" strokeWidth="1" />
          <rect x="6.7" y="6.7" width="4.7" height="4.7" rx="1.1" fill="#ffffff" fillOpacity="0.96" />
          <rect x="12.6" y="6.7" width="4.7" height="4.7" rx="1.1" fill="#ffffff" fillOpacity="0.78" />
          <rect x="6.7" y="12.6" width="4.7" height="4.7" rx="1.1" fill="#ffffff" fillOpacity="0.78" />
          <rect x="12.6" y="12.6" width="4.7" height="4.7" rx="1.1" fill="#ffffff" fillOpacity="0.96" />
        </svg>
      );

    case "win_bloom":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <defs>
            <linearGradient id={`blTL-${uid}`} x1="0" y1="0" x2="1" y2="1">
              <stop offset="0%" stopColor="#e0f2fe" />
              <stop offset="100%" stopColor="#7dd3fc" />
            </linearGradient>
            <linearGradient id={`blMid-${uid}`} x1="0" y1="0" x2="1" y2="1">
              <stop offset="0%" stopColor="#7dd3fc" />
              <stop offset="100%" stopColor="#0ea5e9" />
            </linearGradient>
            <linearGradient id={`blBR-${uid}`} x1="0" y1="0" x2="1" y2="1">
              <stop offset="0%" stopColor="#0284c7" />
              <stop offset="100%" stopColor="#1e40af" />
            </linearGradient>
          </defs>
          <rect x="2.5" y="2.5" width="8.6" height="8.6" rx="2.1" fill={`url(#blTL-${uid})`} stroke="#ffffff" strokeOpacity="0.48" strokeWidth="0.75" />
          <rect x="12.9" y="2.5" width="8.6" height="8.6" rx="2.1" fill={`url(#blMid-${uid})`} stroke="#ffffff" strokeOpacity="0.30" strokeWidth="0.75" />
          <rect x="2.5" y="12.9" width="8.6" height="8.6" rx="2.1" fill={`url(#blMid-${uid})`} stroke="#ffffff" strokeOpacity="0.30" strokeWidth="0.75" />
          <rect x="12.9" y="12.9" width="8.6" height="8.6" rx="2.1" fill={`url(#blBR-${uid})`} stroke="#ffffff" strokeOpacity="0.22" strokeWidth="0.75" />
        </svg>
      );

    case "win_pearl":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <defs>
            <linearGradient id={`prl-${uid}`} x1="0" y1="0" x2="0" y2="1">
              <stop offset="0%" stopColor="#334155" />
              <stop offset="100%" stopColor="#0f172a" />
            </linearGradient>
          </defs>
          <circle cx="12" cy="12" r="9.6" fill={`url(#prl-${uid})`} stroke={ink} strokeOpacity="0.50" strokeWidth="1.3" />
          <rect x="7.1" y="7.1" width="4.3" height="4.3" rx="1" fill="#7dd3fc" />
          <rect x="12.6" y="7.1" width="4.3" height="4.3" rx="1" fill="#38bdf8" fillOpacity="0.86" />
          <rect x="7.1" y="12.6" width="4.3" height="4.3" rx="1" fill="#38bdf8" fillOpacity="0.86" />
          <rect x="12.6" y="12.6" width="4.3" height="4.3" rx="1" fill="#0ea5e9" />
        </svg>
      );

    case "win_metro":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <rect x="2.5" y="2.5" width="8.0" height="19.0" rx="1.8" fill="#38bdf8" />
          <rect x="12.1" y="2.5" width="9.4" height="8.7" rx="1.8" fill="#0ea5e9" />
          <rect x="12.1" y="12.8" width="4.1" height="8.7" rx="1.5" fill={accentColor} />
          <rect x="17.4" y="12.8" width="4.1" height="8.7" rx="1.5" fill="#7dd3fc" />
        </svg>
      );

    case "grid":
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          {[4, 10, 16].map((y, r) =>
            [4, 10, 16].map((x, c) => (
              <rect
                key={`${r}-${c}`}
                x={x}
                y={y}
                width="4"
                height="4"
                rx="1.2"
                fill={r === 1 && c === 1 ? accentColor : ink}
                fillOpacity={r === 1 && c === 1 ? 1 : 0.86}
              />
            ))
          )}
        </svg>
      );

    case "windows11":
    default:
      return (
        <svg width={size} height={size} viewBox="0 0 24 24" aria-hidden="true">
          <rect x="2.5" y="2.5" width="8.6" height="8.6" rx="1.8" fill="#7dd3fc" />
          <rect x="12.9" y="2.5" width="8.6" height="8.6" rx="1.8" fill="#38bdf8" fillOpacity="0.82" />
          <rect x="2.5" y="12.9" width="8.6" height="8.6" rx="1.8" fill="#38bdf8" fillOpacity="0.82" />
          <rect x="12.9" y="12.9" width="8.6" height="8.6" rx="1.8" fill="#38bdf8" />
        </svg>
      );
  }
};

export const StartIconStylePicker: React.FC<StartIconStylePickerProps> = ({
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
          {isId ? "Variasi Ikon Tombol Start" : "Start Button Icon Style"}
        </div>
        <div className={`text-[10.5px] ${textSub}`}>
          {isId
            ? "Pilih gaya ikon Windows untuk tombol Start di taskbar"
            : "Choose a Windows emblem style for the taskbar Start button"}
        </div>
      </div>

      <div
        className="grid grid-cols-3 gap-2"
        role="radiogroup"
        aria-label={isId ? "Variasi ikon tombol Start" : "Start button icon style"}
      >
        {START_ICON_OPTIONS.map((opt) => {
          const active = value === opt.id;
          return (
            <button
              key={opt.id}
              type="button"
              role="radio"
              aria-checked={active}
              onClick={() => onChange(opt.id)}
              className={`flex items-center gap-2 px-2.5 py-2 rounded-[10px] border text-left transition-colors cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                active
                  ? isLightMode
                    ? "bg-blue-500/[0.10] border-blue-500/50"
                    : "bg-blue-500/[0.14] border-blue-400/50"
                  : isLightMode
                    ? "bg-black/[0.025] border-black/[0.07] hover:bg-black/[0.045]"
                    : "bg-white/[0.025] border-white/[0.07] hover:bg-white/[0.05]"
              }`}
            >
              <span className="shrink-0 flex items-center justify-center w-6 h-6">
                <StartButtonGlyphSvg
                  style={opt.id}
                  accentColor={accentColor}
                  isLightMode={isLightMode}
                  size={18}
                />
              </span>
              <span className={`text-[11px] font-medium truncate ${textTitle}`}>
                {isId ? opt.labelId : opt.labelEn}
              </span>
            </button>
          );
        })}
      </div>
    </div>
  );
};

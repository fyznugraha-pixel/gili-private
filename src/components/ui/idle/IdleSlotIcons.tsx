import React, { useId } from "react";
import type { IdleContentStyle } from "./idleStyleTypes";
import {
  ExtraBatteryGlyph,
  ExtraCalendarTile,
  ExtraCpuGlyph,
  ExtraFocusGlyph,
  ExtraIdleStyle,
  ExtraNetGlyph,
  ExtraNotifGlyph,
  ExtraPingGlyph,
  ExtraPrayerGlyph,
  ExtraRamGlyph,
  ExtraShelfGlyph,
  ExtraTodoGlyph,
  ExtraWeatherGlyph,
} from "./IdleExtraStyleIcons";

function isExtraStyle(style: IdleContentStyle): style is ExtraIdleStyle {
  return style === "pixel" || style === "dot_matrix" || style === "compact_badge";
}

interface BaseGlyphProps {
  style: IdleContentStyle;
  isLight: boolean;
  customColor?: string | null;
}

function clampPct(val: number): number {
  return Math.max(0, Math.min(100, Number.isFinite(val) ? val : 0));
}

export const IdleBatteryGlyph: React.FC<
  BaseGlyphProps & { percent: number; isCharging: boolean }
> = ({ style, isLight, customColor, percent, isCharging }) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraBatteryGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        percent={percent}
        isCharging={isCharging}
      />
    );
  }
  const pct = clampPct(percent);
  const isLow = !isCharging && pct <= 20;

  const neutralFg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const neutralTrack = isLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.20)";
  const accentColor = isCharging
    ? isLight
      ? "#059669"
      : "#34d399"
    : isLow
    ? isLight
      ? "#dc2626"
      : "#f87171"
    : neutralFg;
  const trackColor = isCharging
    ? isLight
      ? "rgba(5,150,105,0.22)"
      : "rgba(52,211,153,0.24)"
    : isLow
    ? isLight
      ? "rgba(220,38,38,0.22)"
      : "rgba(248,113,113,0.26)"
    : neutralTrack;

  if (style === "swiss") {
    const activePips = pct >= 85 ? 4 : pct >= 55 ? 3 : pct >= 25 ? 2 : 1;
    return (
      <svg width="15" height="8" viewBox="0 0 18 8" fill="none" className="shrink-0">
        {[0.5, 5, 9.5, 14].map((x, idx) => (
          <rect
            key={x}
            x={x}
            y="1"
            width="3"
            height="6"
            rx="1.5"
            fill={idx < activePips ? accentColor : neutralTrack}
          />
        ))}
      </svg>
    );
  }

  if (style === "jewels") {
    const fillW = Math.max(2.2, (pct / 100) * 12.6);
    const fillId = `${gid}-bat`;
    const stopA = isCharging
      ? "#6ee7b7"
      : isLow
      ? "#fca5a5"
      : customColor || (isLight ? "#334155" : "#ffffff");
    const stopB = isCharging
      ? "#10b981"
      : isLow
      ? "#ef4444"
      : customColor || (isLight ? "#0f172a" : "#a8b3c7");
    return (
      <svg width="18" height="10.5" viewBox="0 0 20 11" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={fillId} x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stopColor={stopA} />
            <stop offset="100%" stopColor={stopB} />
          </linearGradient>
        </defs>
        <rect
          x="0.7"
          y="0.9"
          width="16"
          height="9.2"
          rx="3.1"
          fill={isLight ? "rgba(15,23,42,0.06)" : "rgba(255,255,255,0.07)"}
          stroke={isLight ? "rgba(15,23,42,0.30)" : "rgba(255,255,255,0.30)"}
          strokeWidth="1"
        />
        <rect x="2.2" y="2.3" width={fillW} height="6.4" rx="1.9" fill={`url(#${fillId})`} />
        <rect
          x="2.6"
          y="2.6"
          width={Math.max(1.2, fillW - 0.8)}
          height="1.6"
          rx="0.8"
          fill="#ffffff"
          fillOpacity={isLight ? 0.32 : 0.44}
        />
        {isCharging && (
          <path
            d="M9.6 2.3 L6.8 5.8 H8.9 L8.2 8.7 L11 5.2 H8.9 Z"
            fill={isLight ? "#ffffff" : "#07090d"}
          />
        )}
        <path
          d="M18.1 3.7v3.6"
          stroke={isLight ? "rgba(15,23,42,0.38)" : "rgba(255,255,255,0.42)"}
          strokeWidth="1.4"
          strokeLinecap="round"
        />
      </svg>
    );
  }

  // duotone & split_wing: Watch-style circular ring (bold, high-visibility 17px dial)
  const circ = 2 * Math.PI * 7.4;
  const dashOffset = circ * (1 - pct / 100);
  return (
    <svg width="17" height="17" viewBox="0 0 18 18" fill="none" className="shrink-0">
      <circle cx="9" cy="9" r="7.4" stroke={trackColor} strokeWidth="2.45" />
      <circle
        cx="9"
        cy="9"
        r="7.4"
        stroke={accentColor}
        strokeWidth="2.45"
        strokeDasharray={circ}
        strokeDashoffset={dashOffset}
        strokeLinecap="round"
        transform="rotate(-90 9 9)"
      />
      {isCharging && (
        <path
          d="M9.8 4.8 L6.8 9.2 H8.9 L8.1 13.2 L11.2 8.8 H9.1 Z"
          fill={accentColor}
        />
      )}
    </svg>
  );
};

export const IdleCalendarTile: React.FC<{
  style: IdleContentStyle;
  isLight: boolean;
  customColor?: string | null;
  dayNum: string;
  dayLabel?: string;
}> = ({ style, isLight, customColor, dayNum, dayLabel }) => {
  if (isExtraStyle(style)) {
    return (
      <ExtraCalendarTile
        style={style}
        isLight={isLight}
        customColor={customColor}
        dayNum={dayNum}
        dayLabel={dayLabel}
      />
    );
  }

  // swiss: Bauhaus monochrome hairline wireframe square [29] (zero red header)
  if (style === "swiss") {
    const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
    return (
      <span
        data-custom-color={customColor ? "1" : undefined}
        className="inline-flex items-center justify-center shrink-0 rounded-[2.5px] font-mono font-bold leading-none tabular-nums idle-cal-num"
        style={{
          width: 15,
          height: 14,
          fontSize: 8.2,
          color: fg,
          border: `1.25px solid ${customColor || (isLight ? "rgba(15,23,42,0.5)" : "rgba(255,255,255,0.52)")}`,
        }}
      >
        {dayNum}
      </span>
    );
  }

  // jewels: 3D metallic flip-calendar jewel with twin top binder pins + center split crease
  if (style === "jewels") {
    const pinColor = customColor || (isLight ? "#64748b" : "#cbd5e1");
    return (
      <span className="relative inline-flex items-end shrink-0" style={{ width: 15.5, height: 16 }}>
        <span
          className="absolute top-0 left-[3.5px] rounded-full"
          style={{ width: 2, height: 3.5, backgroundColor: pinColor }}
        />
        <span
          className="absolute top-0 right-[3.5px] rounded-full"
          style={{ width: 2, height: 3.5, backgroundColor: pinColor }}
        />
        <span
          className="relative w-full inline-flex items-center justify-center overflow-hidden rounded-[4px]"
          style={{
            height: 14,
            background: isLight
              ? "linear-gradient(180deg, #ffffff 0%, #e2e8f0 100%)"
              : "linear-gradient(180deg, #2d3448 0%, #12151f 100%)",
            border: isLight
              ? "1px solid rgba(15,23,42,0.18)"
              : "1px solid rgba(255,255,255,0.22)",
            boxShadow: isLight
              ? "inset 0 1px 0 rgba(255,255,255,0.9), 0 1px 2px rgba(0,0,0,0.08)"
              : "inset 0 1px 0 rgba(255,255,255,0.28)",
          }}
        >
          {/* Flip-clock center crease */}
          <span
            className="absolute inset-x-0 top-1/2 -translate-y-1/2 pointer-events-none"
            style={{
              height: 1,
              backgroundColor: isLight ? "rgba(15,23,42,0.10)" : "rgba(0,0,0,0.45)",
            }}
          />
          <span
            data-custom-color={customColor ? "1" : undefined}
            className="relative z-10 font-extrabold leading-none tabular-nums idle-cal-num"
            style={{
              fontSize: 8.5,
              color: customColor || (isLight ? "#0f172a" : "#fef08a"),
            }}
          >
            {dayNum}
          </span>
        </span>
      </span>
    );
  }

  // split_wing: Frosted circular date orb matching the rounded wing capsule silhouette
  if (style === "split_wing") {
    return (
      <span
        data-custom-color={customColor ? "1" : undefined}
        className="inline-flex items-center justify-center shrink-0 rounded-full font-bold leading-none tabular-nums idle-cal-num"
        style={{
          width: 15.5,
          height: 15.5,
          fontSize: 8.2,
          backgroundColor: isLight ? "rgba(2,132,199,0.14)" : "rgba(56,189,248,0.22)",
          border: isLight
            ? "1px solid rgba(2,132,199,0.28)"
            : "1px solid rgba(125,211,252,0.34)",
          color: customColor || (isLight ? "#0369a1" : "#e0f2fe"),
        }}
      >
        {dayNum}
      </span>
    );
  }

  // duotone: Classic Apple SF sculpted crimson-header calendar tile
  return (
    <span
      className="inline-flex flex-col overflow-hidden shrink-0 rounded-[3.8px]"
      style={{
        width: 15,
        height: 15,
        backgroundColor: isLight ? "rgba(15,23,42,0.08)" : "rgba(255,255,255,0.12)",
        border: isLight
          ? "1px solid rgba(15,23,42,0.15)"
          : "1px solid rgba(255,255,255,0.16)",
      }}
    >
      <span
        className="w-full shrink-0"
        style={{
          height: 3.8,
          backgroundColor: "#ef4444",
        }}
      />
      <span
        data-custom-color={customColor ? "1" : undefined}
        className="flex-1 flex items-center justify-center font-bold leading-none tabular-nums idle-cal-num"
        style={{
          fontSize: 8.2,
          color: customColor || (isLight ? "#0f172a" : "#ffffff"),
        }}
      >
        {dayNum}
      </span>
    </span>
  );
};

export const IdleCpuGlyph: React.FC<BaseGlyphProps & { usage: number }> = ({
  style,
  isLight,
  customColor,
  usage,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraCpuGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        usage={usage}
      />
    );
  }
  const pct = clampPct(usage);
  const isCrit = pct >= 90;
  const isHigh = pct >= 75;
  const fg = isCrit
    ? isLight
      ? "#dc2626"
      : "#f87171"
    : isHigh
    ? isLight
      ? "#d97706"
      : "#fbbf24"
    : customColor || (isLight ? "#0f172a" : "#ffffff");

  if (style === "swiss" || style === "split_wing") {
    const scale = Math.max(0.22, pct / 100);
    const barHeights = [0.42, 0.72, 1.0, 0.58, 0.84].map((w) =>
      Math.max(2.2, Math.min(9.5, w * scale * 9.5 + 1.4))
    );
    const highlightBar =
      style === "split_wing" && !isHigh && !isCrit && !customColor
        ? isLight
          ? "#0284c7"
          : "#38bdf8"
        : fg;
    return (
      <svg width="15" height="11" viewBox="0 0 18 12" fill="none" className="shrink-0">
        {barHeights.map((h, i) => {
          const x = 0.5 + i * 3.7;
          const opacity = i === 2 ? 1 : i === 4 ? 0.85 : i === 3 ? 0.68 : i === 1 ? 0.56 : 0.36;
          return (
            <rect
              key={i}
              x={x}
              y={11.5 - h}
              width="2.2"
              height={h}
              rx="1.1"
              fill={i === 2 ? highlightBar : fg}
              fillOpacity={opacity}
            />
          );
        })}
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-cpu`;
    const circ = 2 * Math.PI * 5.4;
    const dashOffset = circ * (1 - Math.max(0.08, pct / 100));
    const stopA = isCrit ? "#fca5a5" : isHigh ? "#fde68a" : customColor || "#7dd3fc";
    const stopB = isCrit ? "#ef4444" : isHigh ? "#f59e0b" : customColor || "#0284c7";
    return (
      <svg width="13.5" height="13.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor={stopA} />
            <stop offset="100%" stopColor={stopB} />
          </linearGradient>
        </defs>
        <circle
          cx="8"
          cy="8"
          r="5.4"
          stroke={isLight ? "rgba(15,23,42,0.14)" : "rgba(255,255,255,0.14)"}
          strokeWidth="2.1"
        />
        <circle
          cx="8"
          cy="8"
          r="5.4"
          stroke={`url(#${gradId})`}
          strokeWidth="2.1"
          strokeDasharray={circ}
          strokeDashoffset={dashOffset}
          strokeLinecap="round"
          transform="rotate(-90 8 8)"
        />
        <circle cx="8" cy="8" r="1.9" fill={fg} fillOpacity={0.85} />
      </svg>
    );
  }

  // duotone: Sculpted 2-layer microchip core
  return (
    <svg width="13.5" height="13.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <rect x="3" y="3" width="10" height="10" rx="2.6" fill={fg} fillOpacity={0.22} />
      <rect x="5.6" y="5.6" width="4.8" height="4.8" rx="1.2" fill={fg} />
      <path
        d="M6 1.2v1.3M10 1.2v1.3M6 13.5v1.3M10 13.5v1.3M1.2 6h1.3M1.2 10h1.3M13.5 6h1.3M13.5 10h1.3"
        stroke={fg}
        strokeOpacity={0.48}
        strokeWidth="1.2"
        strokeLinecap="round"
      />
    </svg>
  );
};

export const IdleRamGlyph: React.FC<BaseGlyphProps & { usage: number }> = ({
  style,
  isLight,
  customColor,
  usage,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraRamGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        usage={usage}
      />
    );
  }
  const pct = clampPct(usage);
  const isCrit = pct >= 88;
  const isHigh = pct >= 75;
  const fg = isCrit
    ? isLight
      ? "#dc2626"
      : "#f87171"
    : isHigh
    ? isLight
      ? "#d97706"
      : "#fbbf24"
    : customColor || (isLight ? "#0f172a" : "#ffffff");
  const track = isLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.18)";

  if (style === "swiss") {
    const topW = Math.max(2.5, (pct / 100) * 16.5);
    const botW = Math.max(2, Math.min(16.5, topW * 0.72));
    return (
      <svg width="15" height="9" viewBox="0 0 18 9" fill="none" className="shrink-0">
        <rect x="0.5" y="1.4" width="17" height="2.4" rx="1.2" fill={track} />
        <rect x="0.5" y="1.4" width={topW} height="2.4" rx="1.2" fill={fg} />
        <rect x="0.5" y="5.4" width="17" height="2.4" rx="1.2" fill={track} />
        <rect x="0.5" y="5.4" width={botW} height="2.4" rx="1.2" fill={fg} fillOpacity={0.62} />
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-ram`;
    return (
      <svg width="14" height="12.5" viewBox="0 0 16 14" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="0" y2="1">
            <stop
              offset="0%"
              stopColor={isCrit ? "#fca5a5" : isHigh ? "#fde68a" : customColor || (isLight ? "#334155" : "#ffffff")}
            />
            <stop
              offset="100%"
              stopColor={isCrit ? "#ef4444" : isHigh ? "#f59e0b" : customColor || (isLight ? "#0f172a" : "#9ca6ba")}
            />
          </linearGradient>
        </defs>
        <rect x="1.8" y="1.6" width="12.4" height="4.4" rx="2.2" fill={`url(#${gradId})`} fillOpacity={0.32} />
        <rect x="1.8" y="8" width="12.4" height="4.4" rx="2.2" fill={`url(#${gradId})`} />
        <rect x="3.5" y="9.1" width="6.5" height="1.1" rx="0.55" fill="#ffffff" fillOpacity={0.55} />
      </svg>
    );
  }

  if (style === "split_wing") {
    const activeBars = pct >= 75 ? 3 : pct >= 40 ? 2 : 1;
    return (
      <svg width="11.5" height="10" viewBox="0 0 12 10" fill="none" className="shrink-0">
        <rect x="0.5" y="6" width="2.4" height="3.5" rx="0.8" fill={activeBars >= 1 ? fg : track} />
        <rect x="4.5" y="3.5" width="2.4" height="6" rx="0.8" fill={activeBars >= 2 ? fg : track} />
        <rect x="8.5" y="1" width="2.4" height="8.5" rx="0.8" fill={activeBars >= 3 ? fg : track} />
      </svg>
    );
  }

  // duotone: Stacked dual memory bars
  return (
    <svg width="13.5" height="12.5" viewBox="0 0 16 15" fill="none" className="shrink-0">
      <rect x="2" y="2.2" width="12" height="4.2" rx="1.6" fill={fg} fillOpacity={0.32} />
      <rect x="2" y="8.4" width="12" height="4.2" rx="1.6" fill={fg} fillOpacity={0.92} />
      <rect
        x="3.5"
        y="9.8"
        width="5.5"
        height="1.4"
        rx="0.7"
        fill={isLight ? "#ffffff" : "#06070b"}
      />
    </svg>
  );
};

export const IdleNetGlyph: React.FC<
  BaseGlyphProps & { isActive: boolean; hasUpload: boolean }
> = ({ style, isLight, customColor, isActive, hasUpload }) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraNetGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        isActive={isActive}
        hasUpload={hasUpload}
      />
    );
  }
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const sky = customColor || (isLight ? "#0284c7" : "#38bdf8");

  if (style === "swiss") {
    return (
      <svg width="11.5" height="11" viewBox="0 0 12 12" fill="none" className="shrink-0">
        <path
          d="M3.5 2.5v6.5M1.6 7.1L3.5 9l1.9-1.9"
          stroke={fg}
          strokeOpacity={isActive ? 0.95 : 0.45}
          strokeWidth="1.45"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
        <circle
          cx="9.2"
          cy="4.2"
          r="1.45"
          fill={hasUpload ? sky : fg}
          fillOpacity={hasUpload ? 0.9 : 0.28}
        />
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-net`;
    return (
      <svg width="13" height="13" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor={customColor || "#7dd3fc"} />
            <stop offset="100%" stopColor={customColor || "#0284c7"} />
          </linearGradient>
        </defs>
        <circle cx="8" cy="8" r="6.2" fill={`url(#${gradId})`} fillOpacity={isActive ? 0.24 : 0.12} />
        <path
          d="M8 4.4v6.8M5.4 8.8L8 11.4l2.6-2.6"
          stroke={`url(#${gradId})`}
          strokeOpacity={isActive ? 1 : 0.55}
          strokeWidth="1.9"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
      </svg>
    );
  }

  // duotone & split_wing
  return (
    <svg width="13" height="13" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <path
        d="M5.5 3v8.5M3 9l2.5 2.5L8 9"
        stroke={isActive ? sky : fg}
        strokeOpacity={isActive ? 1 : 0.48}
        strokeWidth="1.8"
        strokeLinecap="round"
        strokeLinejoin="round"
      />
      <path
        d="M11 12.5V4M8.8 6.2L11 4l2.2 2.2"
        stroke={fg}
        strokeOpacity={hasUpload ? 0.72 : 0.28}
        strokeWidth="1.5"
        strokeLinecap="round"
        strokeLinejoin="round"
      />
    </svg>
  );
};

export const IdlePingGlyph: React.FC<
  BaseGlyphProps & { ping: number | null }
> = ({ style, isLight, ping }) => {
  if (isExtraStyle(style)) {
    return <ExtraPingGlyph style={style} isLight={isLight} ping={ping} />;
  }
  const isOffline = ping === null;
  const isGood = ping !== null && ping <= 60;
  const isMed = ping !== null && ping > 60 && ping <= 130;

  const color = isOffline
    ? isLight
      ? "#dc2626"
      : "#f87171"
    : isGood
    ? isLight
      ? "#059669"
      : "#34d399"
    : isMed
    ? isLight
      ? "#d97706"
      : "#fbbf24"
    : isLight
    ? "#dc2626"
    : "#f87171";

  if (style === "swiss" || style === "split_wing") {
    return (
      <svg width="12" height="12" viewBox="0 0 14 14" fill="none" className="shrink-0">
        <circle cx="7" cy="7" r="5.3" stroke={color} strokeOpacity={0.30} strokeWidth="1.25" />
        <circle cx="7" cy="7" r="2.4" fill={color} />
      </svg>
    );
  }

  // duotone & jewels: 3-arc signal waves
  return (
    <svg width="13.5" height="12" viewBox="0 0 16 14" fill="none" className="shrink-0">
      <path
        d="M2.2 5.4a8.2 8.2 0 0 1 11.6 0"
        stroke={color}
        strokeOpacity={isGood ? 0.42 : 0.16}
        strokeWidth="1.7"
        strokeLinecap="round"
      />
      <path
        d="M4.6 8.2a4.8 4.8 0 0 1 6.8 0"
        stroke={color}
        strokeOpacity={isOffline ? 0.18 : isGood || isMed ? 0.80 : 0.25}
        strokeWidth="1.7"
        strokeLinecap="round"
      />
      <circle cx="8" cy="11.2" r="1.55" fill={color} />
    </svg>
  );
};

export const IdleWeatherGlyph: React.FC<BaseGlyphProps & { code: number }> = ({
  style,
  isLight,
  customColor,
  code,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraWeatherGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        code={code}
      />
    );
  }
  const isClear = code === 0;
  const isPartly = code === 1 || code === 2;
  const isRain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
  const isStorm = code >= 95;
  const isSnow = (code >= 71 && code <= 77) || code === 85 || code === 86;

  if (style === "swiss") {
    const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
    if (isRain || isStorm) {
      return (
        <svg width="13.5" height="12" viewBox="0 0 16 14" fill="none" className="shrink-0">
          <path d="M3 8.5h10" stroke={fg} strokeOpacity={0.45} strokeWidth="1.4" strokeLinecap="round" />
          <path d="M5.2 10.6l-.8 2M8.4 10.6l-.8 2M11.6 10.6l-.8 2" stroke={isLight ? "#0284c7" : "#38bdf8"} strokeWidth="1.4" strokeLinecap="round" />
          <path d="M4.8 8.5a3.2 3.2 0 0 1 6.4 0" fill={fg} fillOpacity={0.85} />
        </svg>
      );
    }
    return (
      <svg width="13.5" height="12" viewBox="0 0 16 14" fill="none" className="shrink-0">
        <path d="M2 10.5h12" stroke={fg} strokeOpacity={0.38} strokeWidth="1.3" strokeLinecap="round" />
        <path d="M4.5 10.5a3.5 3.5 0 0 1 7 0" fill={fg} />
        <circle cx="8" cy="3.2" r="1.15" fill={fg} fillOpacity={0.55} />
      </svg>
    );
  }

  const sunId = `${gid}-sun`;
  const cloudId = `${gid}-cld`;
  const cloudFill = style === "jewels" ? `url(#${cloudId})` : isLight ? "#475569" : "#f1f5f9";
  const sunFill = style === "jewels" ? `url(#${sunId})` : "#fbbf24";

  return (
    <svg width="15" height="13.5" viewBox="0 0 24 22" fill="none" className="shrink-0">
      {style === "jewels" && (
        <defs>
          <linearGradient id={sunId} x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stopColor="#fef08a" />
            <stop offset="100%" stopColor="#f59e0b" />
          </linearGradient>
          <linearGradient id={cloudId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor={isLight ? "#64748b" : "#ffffff"} stopOpacity="0.96" />
            <stop offset="100%" stopColor={isLight ? "#334155" : "#cbd5e1"} stopOpacity="0.80" />
          </linearGradient>
        </defs>
      )}
      {isClear ? (
        <>
          <circle cx="12" cy="11" r="6" fill={sunFill} />
          <circle cx="12" cy="11" r="8.6" fill="#fbbf24" fillOpacity={0.22} />
        </>
      ) : (
        <>
          {isPartly && <circle cx="15.5" cy="7.4" r="4.8" fill={sunFill} />}
          <path
            d="M7 17.6h10.2a3.7 3.7 0 0 0 .5-7.35 5.2 5.2 0 0 0-10.1-1.15A3.5 3.5 0 0 0 7 17.6Z"
            fill={cloudFill}
            fillOpacity={0.94}
          />
          {isRain && (
            <path
              d="M9 19.2l-.9 2M13 19.2l-.9 2M17 19.2l-.9 2"
              stroke={isLight ? "#0284c7" : "#38bdf8"}
              strokeWidth="1.9"
              strokeLinecap="round"
            />
          )}
          {isStorm && (
            <path
              d="M13 15.2l-2.2 3.2h1.8l-.8 3 2.8-3.6h-1.8l.9-2.6Z"
              fill="#fbbf24"
            />
          )}
          {isSnow && (
            <>
              <circle cx="9.2" cy="20.2" r="1.2" fill="#bae6fd" />
              <circle cx="13" cy="20.2" r="1.2" fill="#bae6fd" />
              <circle cx="16.8" cy="20.2" r="1.2" fill="#bae6fd" />
            </>
          )}
        </>
      )}
    </svg>
  );
};

export const IdlePrayerGlyph: React.FC<BaseGlyphProps> = ({
  style,
  isLight,
  customColor,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraPrayerGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
      />
    );
  }
  const emerald = isLight ? "#059669" : "#34d399";

  if (style === "swiss") {
    return (
      <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <path
          d="M10.8 10.5a4.6 4.6 0 0 1-5.3-5.3 4.6 4.6 0 1 0 5.3 5.3Z"
          stroke={customColor || (isLight ? "#0f172a" : "#ffffff")}
          strokeWidth="1.45"
          strokeLinejoin="round"
        />
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-pray`;
    return (
      <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stopColor="#6ee7b7" />
            <stop offset="100%" stopColor="#10b981" />
          </linearGradient>
        </defs>
        <path d="M10.8 10.6a4.8 4.8 0 0 1-5.4-5.4 4.8 4.8 0 1 0 5.4 5.4Z" fill={`url(#${gradId})`} />
        <circle cx="10.8" cy="4.4" r="1.15" fill="#a7f3d0" fillOpacity={0.85} />
      </svg>
    );
  }

  // duotone & split_wing
  return (
    <svg width="13" height="13" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <circle cx="8" cy="8" r="5.5" fill={emerald} fillOpacity={0.16} />
      <path d="M10.8 10.6a4.7 4.7 0 0 1-5.4-5.4 4.7 4.7 0 1 0 5.4 5.4Z" fill={emerald} />
    </svg>
  );
};

export const IdleTodoGlyph: React.FC<BaseGlyphProps & { active: boolean }> = ({
  style,
  isLight,
  customColor,
  active,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraTodoGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        active={active}
      />
    );
  }
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const amber = isLight ? "#d97706" : "#fbbf24";

  if (style === "swiss") {
    return (
      <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <circle cx="8" cy="8" r="5.6" stroke={active ? amber : fg} strokeOpacity={active ? 0.55 : 0.34} strokeWidth="1.35" />
        <path
          d="M5.4 8.2L7.2 10L10.8 6.2"
          stroke={active ? amber : fg}
          strokeWidth="1.65"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-todo`;
    return (
      <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor={active ? "#fde68a" : customColor || (isLight ? "#64748b" : "#cbd5e1")} />
            <stop offset="100%" stopColor={active ? "#f59e0b" : customColor || (isLight ? "#334155" : "#64748b")} />
          </linearGradient>
        </defs>
        <circle cx="8" cy="8" r="6.1" fill={`url(#${gradId})`} fillOpacity={active ? 1 : 0.55} />
        <path
          d="M5.2 8.2L7.1 10.1L10.9 6.1"
          stroke={isLight ? "#ffffff" : "#090a0e"}
          strokeWidth="1.9"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
      </svg>
    );
  }

  // duotone & split_wing
  const color = active ? amber : fg;
  return (
    <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <rect x="2" y="2" width="12" height="12" rx="3.5" fill={color} fillOpacity={active ? 0.24 : 0.16} />
      <rect x="2" y="2" width="12" height="12" rx="3.5" stroke={color} strokeOpacity={active ? 0.52 : 0.28} strokeWidth="1" />
      <path
        d="M5.3 8.2 L7.2 10.1 L10.8 6.1"
        stroke={active ? (isLight ? "#b45309" : "#fde68a") : fg}
        strokeWidth="1.8"
        strokeLinecap="round"
        strokeLinejoin="round"
      />
    </svg>
  );
};

export const IdleNotifGlyph: React.FC<BaseGlyphProps & { active: boolean }> = ({
  style,
  isLight,
  customColor,
  active,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraNotifGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        active={active}
      />
    );
  }
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const dotColor = isLight ? "#4f46e5" : "#818cf8";
  const cutoutStroke = isLight ? "#ffffff" : "#06070a";

  if (style === "swiss") {
    return (
      <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <rect x="2.6" y="3.2" width="10.8" height="9.6" rx="3" stroke={fg} strokeOpacity={active ? 0.72 : 0.38} strokeWidth="1.35" />
        {active && (
          <circle cx="11.8" cy="4.2" r="2.3" fill={dotColor} stroke={cutoutStroke} strokeWidth="1.15" />
        )}
      </svg>
    );
  }

  const bellId = `${gid}-bell`;
  const bellFill = style === "jewels" && !customColor ? `url(#${bellId})` : fg;
  return (
    <svg width="13" height="13" viewBox="0 0 16 16" fill="none" className="shrink-0">
      {style === "jewels" && !customColor && (
        <defs>
          <linearGradient id={bellId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor={isLight ? "#334155" : "#ffffff"} />
            <stop offset="100%" stopColor={isLight ? "#0f172a" : "#9ca6ba"} />
          </linearGradient>
        </defs>
      )}
      <path
        d="M8 2.2c-2.3 0-4 1.7-4 4v2.6l-1 1.4c-.3.4 0 1 .5 1h9c.5 0 .8-.6.5-1l-1-1.4V6.2c0-2.3-1.7-4-4-4Z"
        fill={bellFill}
        fillOpacity={active ? 0.92 : 0.65}
      />
      <path d="M6.6 12.2a1.5 1.5 0 0 0 2.8 0" fill={fg} fillOpacity={0.42} />
      {active && (
        <circle cx="12.1" cy="4.2" r="2.3" fill={dotColor} stroke={cutoutStroke} strokeWidth="1.15" />
      )}
    </svg>
  );
};

export const IdleShelfGlyph: React.FC<BaseGlyphProps & { active: boolean }> = ({
  style,
  isLight,
  customColor,
  active,
}) => {
  const gid = useId();
  if (isExtraStyle(style)) {
    return (
      <ExtraShelfGlyph
        style={style}
        isLight={isLight}
        customColor={customColor}
        active={active}
      />
    );
  }
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");

  if (style === "swiss") {
    return (
      <svg width="13.5" height="12" viewBox="0 0 16 14" fill="none" className="shrink-0">
        <path
          d="M2.5 8.5v2.2c0 1 .8 1.8 1.8 1.8h7.4c1 0 1.8-.8 1.8-1.8V8.5"
          stroke={fg}
          strokeOpacity={active ? 0.92 : 0.55}
          strokeWidth="1.5"
          strokeLinecap="round"
        />
        <rect
          x="4.6"
          y="2.4"
          width="6.8"
          height="4"
          rx="1.2"
          fill={active ? (isLight ? "#0284c7" : "#38bdf8") : fg}
          fillOpacity={active ? 0.85 : 0.35}
        />
      </svg>
    );
  }

  const folderId = `${gid}-fld`;
  const backColor = active ? (isLight ? "#0284c7" : "#38bdf8") : fg;
  const frontFill =
    style === "jewels" && active
      ? `url(#${folderId})`
      : active
      ? isLight
        ? "#0ea5e9"
        : "#7dd3fc"
      : fg;

  return (
    <svg width="13.5" height="12" viewBox="0 0 18 15" fill="none" className="shrink-0">
      {style === "jewels" && (
        <defs>
          <linearGradient id={folderId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor="#7dd3fc" />
            <stop offset="100%" stopColor="#0284c7" />
          </linearGradient>
        </defs>
      )}
      <path
        d="M2 4.2C2 3 2.9 2 4.1 2h3l1.4 1.6H14c1.1 0 2 .9 2 2v6.2c0 1.2-.9 2.2-2.1 2.2H4.1C2.9 14 2 13 2 11.8V4.2Z"
        fill={backColor}
        fillOpacity={active ? 0.34 : 0.20}
      />
      <rect x="2" y="5.6" width="14" height="8.4" rx="2.2" fill={frontFill} fillOpacity={active ? 1 : 0.65} />
      {style === "jewels" && active && (
        <rect x="3.4" y="6.6" width="11.2" height="1.2" rx="0.6" fill="#ffffff" fillOpacity={0.36} />
      )}
    </svg>
  );
};

export const IdleFocusGlyph: React.FC<
  BaseGlyphProps & { mode: "DND" | "Gaming" | "Sleep" }
> = ({ style, isLight, mode }) => {
  if (style === "pixel" || style === "dot_matrix") {
    return <ExtraFocusGlyph style={style} isLight={isLight} mode={mode} />;
  }
  if (mode === "DND") {
    const c = isLight ? "#4f46e5" : "#a5b4fc";
    return (
      <svg width="12" height="12" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <circle cx="8" cy="8" r="6" fill={c} fillOpacity={0.22} />
        <rect x="4.6" y="7.1" width="6.8" height="1.8" rx="0.9" fill={c} />
      </svg>
    );
  }
  if (mode === "Gaming") {
    const c = isLight ? "#e11d48" : "#fda4af";
    return (
      <svg width="13" height="11" viewBox="0 0 18 14" fill="none" className="shrink-0">
        <rect x="1.5" y="2.5" width="15" height="9" rx="4.5" fill={c} fillOpacity={0.25} stroke={c} strokeOpacity={0.55} strokeWidth="1" />
        <path d="M5.8 5.4v3.2M4.2 7h3.2" stroke={c} strokeWidth="1.35" strokeLinecap="round" />
        <circle cx="12.2" cy="6.1" r="0.95" fill={c} />
        <circle cx="13.8" cy="7.8" r="0.95" fill={c} />
      </svg>
    );
  }
  const c = isLight ? "#0d9488" : "#5eead4";
  return (
    <svg width="12" height="12" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <circle cx="8" cy="8" r="5.5" fill={c} fillOpacity={0.18} />
      <path d="M10.8 10.6a4.6 4.6 0 0 1-5.4-5.4 4.6 4.6 0 1 0 5.4 5.4Z" fill={c} />
    </svg>
  );
};

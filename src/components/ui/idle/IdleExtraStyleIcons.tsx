import React, { useId } from "react";

export type ExtraIdleStyle = "pixel" | "dot_matrix" | "compact_badge";

interface ExtraGlyphProps {
  style: ExtraIdleStyle;
  isLight: boolean;
  customColor?: string | null;
}

function clampPct(val: number): number {
  return Math.max(0, Math.min(100, Number.isFinite(val) ? val : 0));
}

function isHexLightColor(hex: string): boolean {
  const clean = hex.trim().replace(/^#/, "");
  const full =
    clean.length === 3
      ? clean
          .split("")
          .map((c) => c + c)
          .join("")
      : clean;
  if (!/^[0-9a-fA-F]{6}$/.test(full)) return true;
  const r = parseInt(full.slice(0, 2), 16) / 255;
  const g = parseInt(full.slice(2, 4), 16) / 255;
  const b = parseInt(full.slice(4, 6), 16) / 255;
  return 0.2126 * r + 0.7152 * g + 0.0722 * b >= 0.52;
}

export const ExtraBatteryGlyph: React.FC<
  ExtraGlyphProps & { percent: number; isCharging: boolean }
> = ({ style, isLight, customColor, percent, isCharging }) => {
  const clipId = useId();
  const pct = clampPct(percent);
  const isLow = !isCharging && pct <= 20;
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const track = isLight ? "rgba(15,23,42,0.18)" : "rgba(255,255,255,0.22)";
  const accent = isCharging
    ? isLight
      ? "#059669"
      : "#4ade80"
    : isLow
    ? isLight
      ? "#dc2626"
      : "#f87171"
    : fg;

  if (style === "pixel") {
    const blocks = pct >= 80 ? 3 : pct >= 45 ? 2 : 1;
    return (
      <svg width="16" height="10" viewBox="0 0 16 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="0" y="1" width="14" height="8" fill={accent} fillOpacity={0.18} />
        <rect x="1" y="0" width="12" height="1" fill={accent} />
        <rect x="1" y="9" width="12" height="1" fill={accent} />
        <rect x="0" y="1" width="1" height="8" fill={accent} />
        <rect x="13" y="1" width="1" height="8" fill={accent} />
        <rect x="14" y="3" width="2" height="4" fill={accent} />
        <rect x="2" y="2" width="2" height="6" fill={accent} />
        {blocks >= 2 && <rect x="5" y="2" width="2" height="6" fill={accent} />}
        {blocks >= 3 && <rect x="8" y="2" width="2" height="6" fill={accent} />}
        {pct >= 96 && <rect x="11" y="2" width="1" height="6" fill={accent} />}
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const activeCols = pct >= 85 ? 5 : pct >= 65 ? 4 : pct >= 45 ? 3 : pct >= 22 ? 2 : 1;
    const cols = [1.5, 5, 8.5, 12, 15.5];
    return (
      <svg width="17" height="7" viewBox="0 0 17 7" className="shrink-0">
        {cols.map((cx, i) => {
          const fill = i < activeCols ? accent : track;
          return (
            <React.Fragment key={cx}>
              <circle cx={cx} cy="1.5" r="1.2" fill={fill} />
              <circle cx={cx} cy="5.5" r="1.2" fill={fill} />
            </React.Fragment>
          );
        })}
      </svg>
    );
  }

  // compact_badge: iOS 16+ percentage rendered INSIDE the capsule with split clipPath contrast
  const fillW = pct > 0 ? Math.max(2.5, (pct / 100) * 20.6) : 0;
  const capsuleFill = isCharging
    ? "#34d399"
    : isLow
    ? "#f87171"
    : customColor || (isLight ? "#0f172a" : "#ffffff");
  const emptyTextColor = isLight
    ? isLow
      ? "#dc2626"
      : "#0f172a"
    : "#ffffff";
  const filledTextColor = isCharging
    ? "#052014"
    : isLow
    ? "#ffffff"
    : customColor
    ? isHexLightColor(customColor)
      ? "#07090d"
      : "#ffffff"
    : isLight
    ? "#ffffff"
    : "#07090d";
  const fontSize = pct >= 100 ? "7.2" : "8.2";

  return (
    <svg width="25" height="13.5" viewBox="0 0 27 14" fill="none" className="shrink-0">
      <defs>
        <clipPath id={clipId}>
          <rect x="1.5" y="1.9" width={fillW} height="10.2" rx="3" />
        </clipPath>
      </defs>
      <rect
        x="0.7"
        y="1.1"
        width="22.8"
        height="11.8"
        rx="3.8"
        fill={isLight ? "rgba(15,23,42,0.12)" : "rgba(255,255,255,0.16)"}
        stroke={isCharging ? "rgba(52,211,153,0.55)" : isLow ? "rgba(248,113,113,0.65)" : isLight ? "rgba(15,23,42,0.28)" : "rgba(255,255,255,0.34)"}
        strokeWidth="1"
      />
      {fillW > 0 && (
        <rect x="1.5" y="1.9" width={fillW} height="10.2" rx="3" fill={capsuleFill} />
      )}
      <path
        d="M25.2 4.8v4.4"
        stroke={isLight ? "rgba(15,23,42,0.38)" : "rgba(255,255,255,0.44)"}
        strokeWidth="1.5"
        strokeLinecap="round"
      />
      <text
        x="12.1"
        y="10"
        textAnchor="middle"
        fill={emptyTextColor}
        fontSize={fontSize}
        fontWeight="800"
        fontFamily="Segoe UI Variable, Inter, sans-serif"
      >
        {pct}
      </text>
      {fillW > 0 && (
        <text
          x="12.1"
          y="10"
          textAnchor="middle"
          fill={filledTextColor}
          fontSize={fontSize}
          fontWeight="800"
          fontFamily="Segoe UI Variable, Inter, sans-serif"
          clipPath={`url(#${clipId})`}
        >
          {pct}
        </text>
      )}
    </svg>
  );
};

export const ExtraCalendarTile: React.FC<
  ExtraGlyphProps & { dayNum: string; dayLabel?: string }
> = ({ style, isLight, customColor, dayNum, dayLabel }) => {
  if (style === "pixel") {
    const fg = customColor || (isLight ? "#0f172a" : "#fff4d6");
    const header = customColor || "#ff5a79";
    return (
      <svg width="13" height="13" viewBox="0 0 13 13" shapeRendering="crispEdges" className="shrink-0">
        {/* Twin 8-bit binder hooks */}
        <rect x="3" y="0" width="2" height="2" fill={fg} />
        <rect x="8" y="0" width="2" height="2" fill={fg} />
        {/* Stepped coral arcade header */}
        <rect x="1" y="2" width="11" height="3" fill={header} />
        {/* Crisp pixel body with stepped border and dog-ear bottom-right corner */}
        <rect x="1" y="5" width="11" height="7" fill={fg} fillOpacity={0.18} />
        <rect x="0" y="3" width="1" height="8" fill={fg} fillOpacity={0.7} />
        <rect x="12" y="3" width="1" height="6" fill={fg} fillOpacity={0.7} />
        <rect x="1" y="12" width="8" height="1" fill={fg} fillOpacity={0.7} />
        {/* Dog-ear fold */}
        <rect x="9" y="9" width="3" height="1" fill={fg} fillOpacity={0.75} />
        <rect x="9" y="10" width="1" height="2" fill={fg} fillOpacity={0.75} />
        <rect x="10" y="10" width="1" height="1" fill={header} fillOpacity={0.85} />
        {/* 2x2 date grid pips */}
        <rect x="3" y="7" width="2" height="2" fill={fg} />
        <rect x="6" y="7" width="2" height="2" fill={fg} fillOpacity={0.65} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
    const redLed = customColor || (isLight ? "#dc2626" : "#ef4444");
    const cols = [1.8, 5, 8.2, 11.4];
    return (
      <svg width="13" height="10.5" viewBox="0 0 13.2 10.5" className="shrink-0">
        {/* Top glowing red LED header bar */}
        {cols.map((cx) => (
          <circle key={`h-${cx}`} cx={cx} cy="1.8" r="1.15" fill={redLed} />
        ))}
        {/* Middle row LEDs */}
        {cols.map((cx, i) => (
          <circle
            key={`m-${cx}`}
            cx={cx}
            cy="5.3"
            r="1.1"
            fill={fg}
            fillOpacity={i === 2 ? 0.32 : 0.92}
          />
        ))}
        {/* Bottom row LEDs with highlighted "today" dot */}
        {cols.map((cx, i) => (
          <circle
            key={`b-${cx}`}
            cx={cx}
            cy="8.8"
            r="1.1"
            fill={i === 1 ? redLed : fg}
            fillOpacity={i === 3 ? 0.28 : 0.9}
          />
        ))}
      </svg>
    );
  }

  // compact_badge: Apple Watch complication micro-stamp (weekday + day BOTH baked inside one 19x17 stamp)
  const shortDay = (dayLabel || "MIN").slice(0, 3).toUpperCase();
  const stampBg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const stampLight = customColor ? isHexLightColor(customColor) : !isLight;
  const numColor = stampLight ? "#07090d" : "#ffffff";
  const weekdayColor = customColor
    ? stampLight
      ? "rgba(7,9,13,0.68)"
      : "rgba(255,255,255,0.75)"
    : stampLight
    ? "#dc2626"
    : "#f87171";

  return (
    <span
      data-custom-color="1"
      className="inline-flex flex-col items-center justify-center overflow-hidden shrink-0 rounded-[5px]"
      style={{
        width: 19,
        height: 17,
        backgroundColor: stampBg,
        boxShadow: isLight
          ? "0 1px 2px rgba(0,0,0,0.14)"
          : "0 1px 3px rgba(0,0,0,0.45)",
      }}
    >
      <span
        className="font-extrabold uppercase leading-none tracking-[0.02em]"
        style={{
          fontSize: 5.2,
          color: weekdayColor,
          marginTop: 1,
        }}
      >
        {shortDay}
      </span>
      <span
        className="font-black leading-none tabular-nums"
        style={{
          fontSize: 9.2,
          color: numColor,
          marginTop: 0.5,
        }}
      >
        {dayNum}
      </span>
    </span>
  );
};

export const ExtraCpuGlyph: React.FC<ExtraGlyphProps & { usage: number }> = ({
  style,
  isLight,
  customColor,
  usage,
}) => {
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
  const track = isLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.18)";

  if (style === "pixel") {
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" shapeRendering="crispEdges" className="shrink-0">
        <rect x="2" y="2" width="7" height="7" fill={fg} fillOpacity={0.22} />
        <rect x="4" y="4" width="3" height="3" fill={fg} />
        <rect x="3" y="0" width="1" height="2" fill={fg} fillOpacity={0.65} />
        <rect x="7" y="0" width="1" height="2" fill={fg} fillOpacity={0.65} />
        <rect x="3" y="9" width="1" height="2" fill={fg} fillOpacity={0.65} />
        <rect x="7" y="9" width="1" height="2" fill={fg} fillOpacity={0.65} />
        <rect x="0" y="3" width="2" height="1" fill={fg} fillOpacity={0.65} />
        <rect x="0" y="7" width="2" height="1" fill={fg} fillOpacity={0.65} />
        <rect x="9" y="3" width="2" height="1" fill={fg} fillOpacity={0.65} />
        <rect x="9" y="7" width="2" height="1" fill={fg} fillOpacity={0.65} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const lit = Math.max(2, Math.round((pct / 100) * 9));
    // Fill bottom-up across a 3x3 LED grid
    const cells: Array<[number, number]> = [
      [1.5, 9.5], [5.5, 9.5], [9.5, 9.5],
      [1.5, 5.5], [5.5, 5.5], [9.5, 5.5],
      [5.5, 1.5], [1.5, 1.5], [9.5, 1.5],
    ];
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" className="shrink-0">
        {cells.map(([cx, cy], idx) => (
          <circle
            key={`${cx}-${cy}`}
            cx={cx}
            cy={cy}
            r="1.15"
            fill={idx < lit ? fg : track}
          />
        ))}
      </svg>
    );
  }

  // compact_badge: Slim horizontal pill progress bar
  const barColor = isCrit || isHigh ? fg : customColor || (isLight ? "#0284c7" : "#38bdf8");
  const fillW = Math.max(4, (pct / 100) * 20);
  return (
    <svg width="20" height="7" viewBox="0 0 20 7" className="shrink-0">
      <rect x="0" y="0.5" width="20" height="6" rx="3" fill={track} />
      <rect x="0" y="0.5" width={fillW} height="6" rx="3" fill={barColor} />
    </svg>
  );
};

export const ExtraRamGlyph: React.FC<ExtraGlyphProps & { usage: number }> = ({
  style,
  isLight,
  customColor,
  usage,
}) => {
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

  if (style === "pixel") {
    return (
      <svg width="13" height="9" viewBox="0 0 13 9" shapeRendering="crispEdges" className="shrink-0">
        <rect x="0" y="0" width="13" height="7" fill={fg} fillOpacity={0.22} />
        <rect x="1" y="1" width="3" height="4" fill={fg} />
        <rect x="5" y="1" width="3" height="4" fill={fg} />
        <rect x="9" y="1" width="3" height="4" fill={fg} fillOpacity={0.45} />
        <rect x="2" y="7" width="1" height="2" fill={fg} />
        <rect x="6" y="7" width="1" height="2" fill={fg} />
        <rect x="10" y="7" width="1" height="2" fill={fg} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const lit = Math.max(1, Math.round((pct / 100) * 5));
    return (
      <svg width="15" height="8" viewBox="0 0 15 8" className="shrink-0">
        {[1.5, 4.5, 7.5, 10.5, 13.5].map((cx, i) => (
          <React.Fragment key={cx}>
            <circle cx={cx} cy="2" r="1.15" fill={i < lit ? fg : track} />
            <circle cx={cx} cy="6" r="1.15" fill={i < Math.max(1, lit - 1) ? fg : track} fillOpacity={0.7} />
          </React.Fragment>
        ))}
      </svg>
    );
  }

  // compact_badge: Slim horizontal violet/neutral bar
  const barColor = isCrit || isHigh ? fg : customColor || (isLight ? "#7c3aed" : "#a78bfa");
  const fillW = Math.max(4, (pct / 100) * 20);
  return (
    <svg width="20" height="7" viewBox="0 0 20 7" className="shrink-0">
      <rect x="0" y="0.5" width="20" height="6" rx="3" fill={track} />
      <rect x="0" y="0.5" width={fillW} height="6" rx="3" fill={barColor} />
    </svg>
  );
};

export const ExtraNetGlyph: React.FC<
  ExtraGlyphProps & { isActive: boolean; hasUpload: boolean }
> = ({ style, isLight, customColor, isActive, hasUpload }) => {
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const sky = customColor || (isLight ? "#0284c7" : "#38bdf8");

  if (style === "pixel") {
    const c = isActive ? sky : fg;
    return (
      <svg width="10" height="10" viewBox="0 0 10 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="4" y="1" width="2" height="6" fill={c} />
        <rect x="2" y="5" width="2" height="2" fill={c} />
        <rect x="6" y="5" width="2" height="2" fill={c} />
        <rect x="4" y="7" width="2" height="2" fill={c} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const c = isActive ? sky : fg;
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" className="shrink-0">
        <circle cx="4.5" cy="1.8" r="1.1" fill={c} fillOpacity={0.55} />
        <circle cx="4.5" cy="5" r="1.1" fill={c} />
        <circle cx="4.5" cy="8.2" r="1.15" fill={c} />
        <circle cx="1.8" cy="6.2" r="1.05" fill={c} />
        <circle cx="7.2" cy="6.2" r="1.05" fill={c} />
        <circle cx="9.4" cy="2.6" r="1.1" fill={hasUpload ? "#ef4444" : fg} fillOpacity={hasUpload ? 0.95 : 0.25} />
      </svg>
    );
  }

  // compact_badge: crisp twin vertical pulse bars
  return (
    <svg width="10" height="10" viewBox="0 0 10 10" className="shrink-0">
      <rect x="1.5" y={isActive ? 1.5 : 5} width="2.6" height={isActive ? 7.5 : 4} rx="1.3" fill={isActive ? sky : fg} fillOpacity={isActive ? 1 : 0.4} />
      <rect x="6" y={hasUpload ? 2.5 : 6} width="2.6" height={hasUpload ? 6.5 : 3} rx="1.3" fill={fg} fillOpacity={hasUpload ? 0.8 : 0.28} />
    </svg>
  );
};

export const ExtraPingGlyph: React.FC<ExtraGlyphProps & { ping: number | null }> = ({
  style,
  isLight,
  ping,
}) => {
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
  const dim = isLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.18)";

  if (style === "pixel") {
    return (
      <svg width="11" height="9" viewBox="0 0 11 9" shapeRendering="crispEdges" className="shrink-0">
        <rect x="0" y="6" width="3" height="3" fill={isOffline ? dim : color} />
        <rect x="4" y="3" width="3" height="6" fill={isGood || isMed ? color : dim} />
        <rect x="8" y="0" width="3" height="9" fill={isGood ? color : dim} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    return (
      <svg width="11" height="9" viewBox="0 0 11 9" className="shrink-0">
        <circle cx="1.5" cy="7.5" r="1.2" fill={isOffline ? dim : color} />
        <circle cx="5.5" cy="7.5" r="1.2" fill={isGood || isMed ? color : dim} />
        <circle cx="5.5" cy="4.5" r="1.2" fill={isGood || isMed ? color : dim} />
        <circle cx="9.5" cy="7.5" r="1.2" fill={isGood ? color : dim} />
        <circle cx="9.5" cy="4.5" r="1.2" fill={isGood ? color : dim} />
        <circle cx="9.5" cy="1.5" r="1.2" fill={isGood ? color : dim} />
      </svg>
    );
  }

  // compact_badge: clean semantic status dot
  return (
    <svg width="8" height="8" viewBox="0 0 8 8" className="shrink-0">
      <circle cx="4" cy="4" r="3" fill={color} />
    </svg>
  );
};

export const ExtraWeatherGlyph: React.FC<ExtraGlyphProps & { code: number }> = ({
  style,
  isLight,
  customColor,
  code,
}) => {
  const isClear = code === 0;
  const isRain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82) || code >= 95;
  const cloud = customColor || (isLight ? "#475569" : "#f8fafc");

  if (style === "pixel") {
    return (
      <svg width="14" height="11" viewBox="0 0 14 11" shapeRendering="crispEdges" className="shrink-0">
        {isClear ? (
          <>
            <rect x="5" y="1" width="4" height="2" fill="#facc15" />
            <rect x="3" y="3" width="8" height="5" fill="#facc15" />
            <rect x="5" y="8" width="4" height="2" fill="#facc15" />
          </>
        ) : (
          <>
            {!isRain && <rect x="8" y="0" width="4" height="4" fill="#facc15" />}
            <rect x="3" y="3" width="6" height="2" fill={cloud} />
            <rect x="1" y="5" width="10" height="4" fill={cloud} />
            {isRain && (
              <>
                <rect x="3" y="9" width="2" height="2" fill="#38bdf8" />
                <rect x="8" y="9" width="2" height="2" fill="#38bdf8" />
              </>
            )}
          </>
        )}
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
    return (
      <svg width="15" height="11" viewBox="0 0 16 11" className="shrink-0">
        {!isRain && (
          <>
            <circle cx="11.5" cy="2.2" r="1.2" fill="#ef4444" />
            <circle cx="14.2" cy="4.2" r="1.1" fill="#ef4444" fillOpacity={0.65} />
          </>
        )}
        <circle cx="5" cy="4.5" r="1.2" fill={fg} />
        <circle cx="8" cy="4.5" r="1.2" fill={fg} />
        <circle cx="2" cy="7.5" r="1.2" fill={fg} />
        <circle cx="5" cy="7.5" r="1.2" fill={fg} />
        <circle cx="8" cy="7.5" r="1.2" fill={fg} />
        <circle cx="11" cy="7.5" r="1.2" fill={fg} />
        {isRain && (
          <>
            <circle cx="4" cy="10" r="1" fill="#38bdf8" />
            <circle cx="9" cy="10" r="1" fill="#38bdf8" />
          </>
        )}
      </svg>
    );
  }

  // compact_badge: crisp mini volumetric glyph
  return (
    <svg width="13.5" height="12" viewBox="0 0 24 22" fill="none" className="shrink-0">
      {isClear ? (
        <circle cx="12" cy="11" r="6.2" fill="#fbbf24" />
      ) : (
        <>
          {!isRain && <circle cx="15.5" cy="7.4" r="4.8" fill="#fbbf24" />}
          <path
            d="M7 17.6h10.2a3.7 3.7 0 0 0 .5-7.35 5.2 5.2 0 0 0-10.1-1.15A3.5 3.5 0 0 0 7 17.6Z"
            fill={cloud}
          />
          {isRain && (
            <path
              d="M9 19.2l-.9 2M13 19.2l-.9 2M17 19.2l-.9 2"
              stroke={isLight ? "#0284c7" : "#38bdf8"}
              strokeWidth="1.9"
              strokeLinecap="round"
            />
          )}
        </>
      )}
    </svg>
  );
};

export const ExtraPrayerGlyph: React.FC<ExtraGlyphProps> = ({
  style,
  isLight,
  customColor,
}) => {
  const emerald = isLight ? "#059669" : "#34d399";
  if (style === "pixel") {
    return (
      <svg width="10" height="10" viewBox="0 0 10 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="4" y="1" width="3" height="2" fill={emerald} />
        <rect x="2" y="3" width="3" height="4" fill={emerald} />
        <rect x="4" y="7" width="4" height="2" fill={emerald} />
      </svg>
    );
  }
  if (style === "dot_matrix") {
    const c = customColor || emerald;
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" className="shrink-0">
        <circle cx="5.5" cy="1.8" r="1.2" fill={c} />
        <circle cx="2.8" cy="4.2" r="1.2" fill={c} />
        <circle cx="2.8" cy="7.2" r="1.2" fill={c} />
        <circle cx="5.5" cy="9.4" r="1.2" fill={c} />
        <circle cx="8.4" cy="8.4" r="1.1" fill={c} fillOpacity={0.75} />
      </svg>
    );
  }
  return (
    <svg width="11.5" height="11.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <path d="M10.8 10.6a4.7 4.7 0 0 1-5.4-5.4 4.7 4.7 0 1 0 5.4 5.4Z" fill={emerald} />
    </svg>
  );
};

export const ExtraTodoGlyph: React.FC<ExtraGlyphProps & { active: boolean }> = ({
  style,
  isLight,
  customColor,
  active,
}) => {
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const amber = isLight ? "#d97706" : "#fde047";

  if (style === "pixel") {
    const c = active ? amber : fg;
    return (
      <svg width="10" height="10" viewBox="0 0 10 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="0" y="0" width="10" height="10" fill={c} fillOpacity={active ? 0.22 : 0.14} />
        <rect x="2" y="5" width="2" height="2" fill={c} />
        <rect x="4" y="7" width="2" height="2" fill={c} />
        <rect x="6" y="4" width="2" height="3" fill={c} />
        <rect x="8" y="2" width="1" height="2" fill={c} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const c = active ? amber : fg;
    return (
      <svg width="11" height="9" viewBox="0 0 11 9" className="shrink-0">
        <circle cx="1.8" cy="5" r="1.15" fill={c} />
        <circle cx="4.2" cy="7.4" r="1.15" fill={c} />
        <circle cx="6.8" cy="4.8" r="1.15" fill={c} />
        <circle cx="9.3" cy="2.2" r="1.15" fill={c} />
      </svg>
    );
  }

  // compact_badge dimmed zero icon
  return (
    <svg width="11.5" height="11.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <circle cx="8" cy="8" r="5.5" stroke={fg} strokeOpacity={0.5} strokeWidth="1.5" />
      <path d="M5.4 8.2L7.2 10L10.8 6.2" stroke={fg} strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
};

export const ExtraNotifGlyph: React.FC<ExtraGlyphProps & { active: boolean }> = ({
  style,
  isLight,
  customColor,
  active,
}) => {
  const fg = customColor || (isLight ? "#0f172a" : "#e2e8f0");
  const dotColor = isLight ? "#4f46e5" : "#818cf8";

  if (style === "pixel") {
    return (
      <svg width="10" height="11" viewBox="0 0 10 11" shapeRendering="crispEdges" className="shrink-0">
        <rect x="3" y="1" width="4" height="2" fill={fg} />
        <rect x="2" y="3" width="6" height="4" fill={fg} />
        <rect x="1" y="7" width="8" height="2" fill={fg} />
        <rect x="4" y="9" width="2" height="2" fill={fg} fillOpacity={0.5} />
        {active && <rect x="7" y="1" width="3" height="3" fill={dotColor} />}
      </svg>
    );
  }

  if (style === "dot_matrix") {
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" className="shrink-0">
        <circle cx="5.5" cy="1.8" r="1.1" fill={fg} />
        <circle cx="3.2" cy="4.6" r="1.1" fill={fg} />
        <circle cx="7.8" cy="4.6" r="1.1" fill={fg} />
        <circle cx="2" cy="7.6" r="1.1" fill={fg} />
        <circle cx="5.5" cy="7.6" r="1.1" fill={fg} />
        <circle cx="9" cy="7.6" r="1.1" fill={fg} />
        {active && <circle cx="9.2" cy="2" r="1.7" fill="#ef4444" />}
      </svg>
    );
  }

  // compact_badge dimmed zero icon
  return (
    <svg width="11.5" height="11.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <path d="M8 2.2c-2.3 0-4 1.7-4 4v2.6l-1 1.4c-.3.4 0 1 .5 1h9c.5 0 .8-.6.5-1l-1-1.4V6.2c0-2.3-1.7-4-4-4Z" fill={fg} fillOpacity={0.65} />
    </svg>
  );
};

export const ExtraShelfGlyph: React.FC<ExtraGlyphProps & { active: boolean }> = ({
  style,
  isLight,
  customColor,
  active,
}) => {
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const sky = isLight ? "#0284c7" : "#38bdf8";

  if (style === "pixel") {
    const c = active ? sky : fg;
    return (
      <svg width="12" height="10" viewBox="0 0 12 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="0" y="1" width="5" height="2" fill={c} fillOpacity={0.65} />
        <rect x="0" y="3" width="12" height="7" fill={c} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const c = active ? sky : fg;
    return (
      <svg width="11" height="9" viewBox="0 0 11 9" className="shrink-0">
        <circle cx="2.2" cy="2" r="1.1" fill={c} fillOpacity={0.65} />
        <circle cx="5.5" cy="2" r="1.1" fill={c} fillOpacity={0.65} />
        <circle cx="2.2" cy="5" r="1.1" fill={c} />
        <circle cx="5.5" cy="5" r="1.1" fill={c} />
        <circle cx="8.8" cy="5" r="1.1" fill={c} />
        <circle cx="2.2" cy="8" r="1.1" fill={c} />
        <circle cx="5.5" cy="8" r="1.1" fill={c} />
        <circle cx="8.8" cy="8" r="1.1" fill={c} />
      </svg>
    );
  }

  return (
    <svg width="12" height="10.5" viewBox="0 0 18 15" fill="none" className="shrink-0">
      <path d="M2 4.2C2 3 2.9 2 4.1 2h3l1.4 1.6H14c1.1 0 2 .9 2 2v6.2c0 1.2-.9 2.2-2.1 2.2H4.1C2.9 14 2 13 2 11.8V4.2Z" fill={fg} fillOpacity={0.32} />
      <rect x="2" y="5.6" width="14" height="8.4" rx="2.2" fill={fg} fillOpacity={0.65} />
    </svg>
  );
};

export const ExtraFocusGlyph: React.FC<{
  style: "pixel" | "dot_matrix";
  isLight: boolean;
  mode: "DND" | "Gaming" | "Sleep";
}> = ({ style, isLight, mode }) => {
  const c =
    mode === "DND"
      ? isLight
        ? "#4f46e5"
        : "#a5b4fc"
      : mode === "Gaming"
      ? isLight
        ? "#e11d48"
        : "#fda4af"
      : isLight
      ? "#0d9488"
      : "#5eead4";

  if (style === "pixel") {
    if (mode === "DND") {
      return (
        <svg width="10" height="10" viewBox="0 0 10 10" shapeRendering="crispEdges" className="shrink-0">
          <rect x="1" y="1" width="8" height="8" fill={c} fillOpacity={0.22} />
          <rect x="2" y="4" width="6" height="2" fill={c} />
        </svg>
      );
    }
    if (mode === "Gaming") {
      return (
        <svg width="12" height="9" viewBox="0 0 12 9" shapeRendering="crispEdges" className="shrink-0">
          <rect x="1" y="1" width="10" height="7" fill={c} fillOpacity={0.24} />
          <rect x="3" y="3" width="1" height="3" fill={c} />
          <rect x="2" y="4" width="3" height="1" fill={c} />
          <rect x="8" y="3" width="1" height="1" fill={c} />
          <rect x="9" y="5" width="1" height="1" fill={c} />
        </svg>
      );
    }
    return (
      <svg width="10" height="10" viewBox="0 0 10 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="4" y="1" width="3" height="2" fill={c} />
        <rect x="2" y="3" width="3" height="4" fill={c} />
        <rect x="4" y="7" width="4" height="2" fill={c} />
      </svg>
    );
  }

  // dot_matrix LED variants
  if (mode === "DND") {
    return (
      <svg width="11" height="9" viewBox="0 0 11 9" className="shrink-0">
        <circle cx="2" cy="4.5" r="1.2" fill={c} />
        <circle cx="5.5" cy="4.5" r="1.2" fill={c} />
        <circle cx="9" cy="4.5" r="1.2" fill={c} />
      </svg>
    );
  }
  if (mode === "Gaming") {
    return (
      <svg width="12" height="9" viewBox="0 0 12 9" className="shrink-0">
        <circle cx="3" cy="2.5" r="1.1" fill={c} />
        <circle cx="3" cy="5.5" r="1.1" fill={c} />
        <circle cx="1.2" cy="4" r="1.1" fill={c} />
        <circle cx="4.8" cy="4" r="1.1" fill={c} />
        <circle cx="8.8" cy="3" r="1.15" fill={c} />
        <circle cx="10.4" cy="5.5" r="1.15" fill={c} />
      </svg>
    );
  }
  return (
    <svg width="11" height="11" viewBox="0 0 11 11" className="shrink-0">
      <circle cx="5.5" cy="1.8" r="1.2" fill={c} />
      <circle cx="2.8" cy="4.2" r="1.2" fill={c} />
      <circle cx="2.8" cy="7.2" r="1.2" fill={c} />
      <circle cx="5.5" cy="9.4" r="1.2" fill={c} />
      <circle cx="8.4" cy="8.4" r="1.1" fill={c} fillOpacity={0.75} />
    </svg>
  );
};

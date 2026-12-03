import React, { useId } from "react";
import { isUniformModuleSurface, useNavbarModuleAppearance } from "./navbarModuleThemeContext";

function useIsFollowLight(): boolean {
  const appearance = useNavbarModuleAppearance();
  return isUniformModuleSurface(appearance) && appearance.isLightSurface;
}

function sanitizeSvgId(raw: string): string {
  return raw.replace(/[^a-zA-Z0-9_-]/g, "");
}

function buildSmoothSparkline(
  values: number[],
  width: number,
  height: number,
  maxOverride?: number
): { line: string; area: string } {
  const safe = values.length >= 2 ? values : [values[0] ?? 0, values[0] ?? 0];
  const rawMax = maxOverride ?? Math.max(100, ...safe);
  const maxVal = rawMax > 0 ? rawMax : 100;
  const padTop = 9;
  const usableHeight = Math.max(1, height - padTop - 2);
  const stepX = width / Math.max(1, safe.length - 1);

  const coords = safe.map((val, idx) => {
    const clamped = Math.max(0, Math.min(maxVal, val));
    return {
      x: idx * stepX,
      y: padTop + usableHeight * (1 - clamped / maxVal),
    };
  });

  let line = `M${coords[0].x.toFixed(1)},${coords[0].y.toFixed(1)}`;
  for (let i = 1; i < coords.length; i++) {
    const prev = coords[i - 1];
    const curr = coords[i];
    const midX = ((prev.x + curr.x) / 2).toFixed(1);
    line += ` C${midX},${prev.y.toFixed(1)} ${midX},${curr.y.toFixed(1)} ${curr.x.toFixed(1)},${curr.y.toFixed(1)}`;
  }

  const area = `${line} L${width},${height} L0,${height} Z`;
  return { line, area };
}

export const IosAreaSparkline: React.FC<{
  values: number[];
  color: string;
  secondaryValues?: number[];
  secondaryColor?: string;
  maxVal?: number;
  className?: string;
}> = ({
  values,
  color,
  secondaryValues,
  secondaryColor = "#a78bfa",
  maxVal,
  className = "w-full h-full",
}) => {
  const uid = sanitizeSvgId(useId());
  const w = 120;
  const h = 40;
  const primary = buildSmoothSparkline(values, w, h, maxVal);
  const secondary =
    secondaryValues && secondaryValues.length > 0
      ? buildSmoothSparkline(secondaryValues, w, h, maxVal)
      : null;

  return (
    <svg
      viewBox={`0 0 ${w} ${h}`}
      preserveAspectRatio="none"
      className={`gili-ios-visual-svg ${className}`}
    >
      <defs>
        <linearGradient id={`ios-sp-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor={color} stopOpacity="0.46" />
          <stop offset="100%" stopColor={color} stopOpacity="0.03" />
        </linearGradient>
      </defs>
      <path d={primary.area} fill={`url(#ios-sp-${uid})`} />
      <path
        d={primary.line}
        fill="none"
        stroke={color}
        strokeWidth="2.4"
        strokeLinecap="round"
        strokeOpacity="0.28"
      />
      <path
        d={primary.line}
        fill="none"
        stroke={color}
        strokeWidth="1.5"
        strokeLinecap="round"
      />
      {secondary ? (
        <path
          d={secondary.line}
          fill="none"
          stroke={secondaryColor}
          strokeWidth="1.3"
          strokeLinecap="round"
          strokeOpacity="0.88"
        />
      ) : null}
    </svg>
  );
};

export const IosProgressRing: React.FC<{
  pct: number;
  size?: number;
  strokeWidth?: number;
  color: string;
  trackColor?: string;
  children?: React.ReactNode;
}> = ({
  pct,
  size = 24,
  strokeWidth = 2.6,
  color,
  trackColor,
  children,
}) => {
  const isFollowLight = useIsFollowLight();
  const resolvedTrackColor =
    trackColor ?? (isFollowLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.18)");
  const r = (size - strokeWidth) / 2;
  const circ = 2 * Math.PI * r;
  const clamped = Math.max(0, Math.min(100, pct));
  const offset = circ * (1 - clamped / 100);

  return (
    <span
      className="relative inline-flex items-center justify-center shrink-0"
      style={{ width: size, height: size }}
    >
      <svg
        width={size}
        height={size}
        viewBox={`0 0 ${size} ${size}`}
        className="gili-ios-visual-svg -rotate-90"
      >
        <circle
          cx={size / 2}
          cy={size / 2}
          r={r}
          fill="none"
          stroke={resolvedTrackColor}
          strokeWidth={strokeWidth}
        />
        <circle
          cx={size / 2}
          cy={size / 2}
          r={r}
          fill="none"
          stroke={color}
          strokeWidth={strokeWidth}
          strokeLinecap="round"
          strokeDasharray={circ}
          strokeDashoffset={offset}
          style={{ transition: "stroke-dashoffset 0.35s ease" }}
        />
      </svg>
      {children ? (
        <span className="absolute inset-0 flex items-center justify-center">
          {children}
        </span>
      ) : null}
    </span>
  );
};

export const IosMultiBarChart: React.FC<{
  bars: { pct: number; color: string }[];
  height?: number;
  barWidth?: number;
  gap?: number;
}> = ({ bars, height = 20, barWidth = 4, gap = 2.5 }) => {
  const isFollowLight = useIsFollowLight();
  const safeBars = bars.length > 0 ? bars : [{ pct: 25, color: "#818cf8" }];
  const w = safeBars.length * barWidth + (safeBars.length - 1) * gap;
  return (
    <svg
      width={w}
      height={height}
      viewBox={`0 0 ${w} ${height}`}
      className="gili-ios-visual-svg shrink-0"
    >
      {safeBars.map((bar, idx) => {
        const clamped = Math.max(12, Math.min(100, bar.pct));
        const bh = (clamped / 100) * height;
        const x = idx * (barWidth + gap);
        const y = height - bh;
        return (
          <g key={idx}>
            <rect
              x={x}
              y={0}
              width={barWidth}
              height={height}
              rx={barWidth / 2}
              fill={isFollowLight ? "rgba(15,23,42,0.1)" : "rgba(255,255,255,0.1)"}
            />
            <rect
              x={x}
              y={y}
              width={barWidth}
              height={bh}
              rx={barWidth / 2}
              fill={bar.color}
            />
          </g>
        );
      })}
    </svg>
  );
};

export const IosLiquidWave: React.FC<{ fillPct: number }> = ({ fillPct }) => {
  const uid = sanitizeSvgId(useId());
  const clamped = Math.max(12, Math.min(94, fillPct));
  const yBase = 40 - (clamped / 100) * 32;
  return (
    <svg
      viewBox="0 0 120 40"
      preserveAspectRatio="none"
      className="gili-ios-visual-svg w-full h-full"
    >
      <defs>
        <linearGradient id={`ios-wl1-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor="#38bdf8" stopOpacity="0.68" />
          <stop offset="100%" stopColor="#0284c7" stopOpacity="0.9" />
        </linearGradient>
        <linearGradient id={`ios-wl2-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor="#a5f3fc" stopOpacity="0.45" />
          <stop offset="100%" stopColor="#0ea5e9" stopOpacity="0.62" />
        </linearGradient>
      </defs>
      <path
        d={`M0,${(yBase + 1.5).toFixed(1)} Q30,${(yBase - 3).toFixed(1)} 60,${(yBase + 1).toFixed(1)} T120,${(yBase + 0.5).toFixed(1)} L120,40 L0,40 Z`}
        fill={`url(#ios-wl2-${uid})`}
      />
      <path
        d={`M0,${yBase.toFixed(1)} Q30,${(yBase + 3).toFixed(1)} 60,${(yBase - 1.5).toFixed(1)} T120,${(yBase + 1).toFixed(1)} L120,40 L0,40 Z`}
        fill={`url(#ios-wl1-${uid})`}
      />
    </svg>
  );
};

export const IosVerticalSliders: React.FC<{
  levels: { pct: number; color: string; muted?: boolean }[];
  compact?: boolean;
}> = ({ levels, compact = false }) => {
  const barW = 3;
  const barH = compact ? 18 : 20;
  const gap = 3;
  const list = levels.slice(0, compact ? 4 : 5);
  return (
    <span className="inline-flex items-end shrink-0" style={{ gap }}>
      {list.map((lvl, idx) => {
        const clamped = lvl.muted ? 12 : Math.max(14, Math.min(100, lvl.pct));
        return (
          <span
            key={idx}
            className="relative rounded-full overflow-hidden"
            style={{
              width: barW,
              height: barH,
              background: "rgba(0, 0, 0, 0.52)",
              boxShadow: "inset 0 1px 2px rgba(0, 0, 0, 0.72)",
            }}
          >
            <span
              className="absolute bottom-0 left-0 right-0 rounded-full transition-all duration-200"
              style={{
                height: `${clamped}%`,
                background: lvl.muted
                  ? "rgba(255, 255, 255, 0.18)"
                  : `linear-gradient(180deg, #ffffff66 0%, ${lvl.color} 26%, ${lvl.color} 100%)`,
                boxShadow: lvl.muted ? "none" : `0 0 4px ${lvl.color}66`,
              }}
            />
          </span>
        );
      })}
    </span>
  );
};

export {
  classifyWeatherKind,
  getWeatherSkyGradient,
  IosWeatherScene,
  type IosWeatherKind,
} from "./iosFancyWeatherVisual";

export const IosSegmentedStorageBar: React.FC<{ usedPct: number }> = ({
  usedPct,
}) => {
  const clamped = Math.max(4, Math.min(98, usedPct));
  const segA = clamped * 0.45;
  const segB = clamped * 0.25;
  const segC = clamped * 0.18;
  const segD = Math.max(0, clamped - segA - segB - segC);
  return (
    <span className="flex w-full h-[7px] rounded-full overflow-hidden bg-white/15">
      <span style={{ width: `${segA}%`, background: "#38bdf8" }} />
      <span style={{ width: `${segB}%`, background: "#fbbf24" }} />
      <span style={{ width: `${segC}%`, background: "#c084fc" }} />
      <span style={{ width: `${segD}%`, background: "#94a3b8" }} />
    </span>
  );
};

export const IosSegmentedStorageRing: React.FC<{
  usedPct: number;
  size?: number;
}> = ({ usedPct, size = 28 }) => {
  const isFollowLight = useIsFollowLight();
  const strokeWidth = 3.5;
  const r = (size - strokeWidth) / 2;
  const circ = 2 * Math.PI * r;
  const clamped = Math.max(5, Math.min(98, usedPct));
  const usedLen = (clamped / 100) * circ;
  const s1 = usedLen * 0.45;
  const s2 = usedLen * 0.28;
  const s3 = Math.max(0, usedLen - s1 - s2);
  return (
    <svg
      width={size}
      height={size}
      viewBox={`0 0 ${size} ${size}`}
      className="gili-ios-visual-svg -rotate-90 shrink-0"
    >
      <circle
        cx={size / 2}
        cy={size / 2}
        r={r}
        fill="none"
        stroke={isFollowLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.16)"}
        strokeWidth={strokeWidth}
      />
      <circle
        cx={size / 2}
        cy={size / 2}
        r={r}
        fill="none"
        stroke="#38bdf8"
        strokeWidth={strokeWidth}
        strokeDasharray={`${s1} ${circ}`}
        strokeDashoffset={0}
      />
      <circle
        cx={size / 2}
        cy={size / 2}
        r={r}
        fill="none"
        stroke="#fbbf24"
        strokeWidth={strokeWidth}
        strokeDasharray={`${s2} ${circ}`}
        strokeDashoffset={-s1}
      />
      <circle
        cx={size / 2}
        cy={size / 2}
        r={r}
        fill="none"
        stroke="#c084fc"
        strokeWidth={strokeWidth}
        strokeDasharray={`${s3} ${circ}`}
        strokeDashoffset={-(s1 + s2)}
      />
    </svg>
  );
};

export const IosAqiSpectrumBar: React.FC<{
  aqi: number;
  className?: string;
}> = ({ aqi, className = "w-full" }) => {
  const pct = Math.max(4, Math.min(96, (Math.max(0, aqi) / 250) * 100));
  return (
    <span
      className={`relative block h-[4.5px] rounded-full ${className}`}
      style={{
        background:
          "linear-gradient(90deg, #22c55e 0%, #eab308 35%, #f97316 62%, #ef4444 82%, #a855f7 100%)",
      }}
    >
      <span
        className="gili-preserve-white absolute top-1/2 -translate-y-1/2 -translate-x-1/2 w-[7px] h-[7px] rounded-full bg-white ring-1 ring-black/20 shadow"
        style={{
          left: `${pct}%`,
          boxShadow: "0 0 6px rgba(255,255,255,0.95)",
        }}
      />
    </span>
  );
};

export const IosAnalogMiniClock: React.FC<{
  hours: number;
  minutes: number;
  size?: number;
}> = ({ hours, minutes, size = 28 }) => {
  const minAngle = (minutes % 60) * 6;
  const hourAngle = ((hours % 12) + (minutes % 60) / 60) * 30;
  const c = size / 2;
  const rOuter = c - 1.5;
  return (
    <svg
      width={size}
      height={size}
      viewBox={`0 0 ${size} ${size}`}
      className="gili-ios-visual-svg shrink-0"
    >
      <circle
        cx={c}
        cy={c}
        r={rOuter}
        fill="#090c16"
        stroke="rgba(255,255,255,0.34)"
        strokeWidth="1"
      />
      {Array.from({ length: 12 }, (_, idx) => {
        const a = (idx * 30 * Math.PI) / 180;
        const r1 = rOuter - 2.4;
        const r2 = rOuter - 0.8;
        return (
          <line
            key={idx}
            x1={(c + r1 * Math.sin(a)).toFixed(1)}
            y1={(c - r1 * Math.cos(a)).toFixed(1)}
            x2={(c + r2 * Math.sin(a)).toFixed(1)}
            y2={(c - r2 * Math.cos(a)).toFixed(1)}
            stroke={idx % 3 === 0 ? "rgba(255,255,255,0.72)" : "rgba(255,255,255,0.34)"}
            strokeWidth={idx % 3 === 0 ? "1" : "0.7"}
            strokeLinecap="round"
          />
        );
      })}
      <line
        x1={c}
        y1={c}
        x2={c}
        y2={c - size * 0.24}
        stroke="#ffffff"
        strokeWidth="1.6"
        strokeLinecap="round"
        transform={`rotate(${hourAngle.toFixed(1)} ${c} ${c})`}
      />
      <line
        x1={c}
        y1={c}
        x2={c}
        y2={c - size * 0.34}
        stroke="#fb923c"
        strokeWidth="1.2"
        strokeLinecap="round"
        transform={`rotate(${minAngle.toFixed(1)} ${c} ${c})`}
      />
      <circle cx={c} cy={c} r="1.3" fill="#fb923c" />
    </svg>
  );
};

export const IosViewfinderCorners: React.FC<{ color?: string }> = ({
  color,
}) => {
  const isFollowLight = useIsFollowLight();
  const resolvedColor = color ?? (isFollowLight ? "#1e293b" : "#e2e8f0");
  return (
    <svg
      viewBox="0 0 120 40"
      preserveAspectRatio="none"
      className="gili-ios-visual-svg w-full h-full opacity-80"
    >
      <g stroke={resolvedColor} strokeWidth="2.2" fill="none" strokeLinecap="round">
        <path d="M5 12 V5 H14" />
        <path d="M106 5 H115 V12" />
        <path d="M5 28 V35 H14" />
        <path d="M106 35 H115 V28" />
      </g>
    </svg>
  );
};

export const IosCalendarDotMatrix: React.FC<{ activeIndex?: number }> = ({
  activeIndex = 5,
}) => {
  const isFollowLight = useIsFollowLight();
  return (
    <svg
      width="26"
      height="20"
      viewBox="0 0 26 20"
      className="gili-ios-visual-svg shrink-0 opacity-85"
    >
      {Array.from({ length: 12 }, (_, idx) => {
        const col = idx % 4;
        const row = Math.floor(idx / 4);
        const isHot = idx === activeIndex;
        return (
          <circle
            key={idx}
            cx={3 + col * 6.5}
            cy={3 + row * 6.5}
            r={isHot ? 2.4 : 1.7}
            fill={
              isHot
                ? isFollowLight
                  ? "#0284c7"
                  : "#38bdf8"
                : isFollowLight
                ? "rgba(15,23,42,0.28)"
                : "rgba(255,255,255,0.28)"
            }
          />
        );
      })}
    </svg>
  );
};

export const IosThermalArcGauge: React.FC<{ pct: number }> = ({ pct }) => {
  const isFollowLight = useIsFollowLight();
  const uid = sanitizeSvgId(useId());
  const clamped = Math.max(0, Math.min(100, pct));
  const rad = Math.PI * (1 - clamped / 100);
  const cx = 16 + 11 * Math.cos(rad);
  const cy = 13 - 11 * Math.sin(rad);
  return (
    <svg width="32" height="14" viewBox="0 0 32 14" className="gili-ios-visual-svg shrink-0">
      <defs>
        <linearGradient id={`ios-th-${uid}`} x1="0" y1="0" x2="1" y2="0">
          <stop offset="0%" stopColor="#fde047" />
          <stop offset="55%" stopColor="#f97316" />
          <stop offset="100%" stopColor="#ef4444" />
        </linearGradient>
      </defs>
      <path
        d="M5 13 A11 11 0 0 1 27 13"
        fill="none"
        stroke={isFollowLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.16)"}
        strokeWidth="2.8"
        strokeLinecap="round"
      />
      <path
        d="M5 13 A11 11 0 0 1 27 13"
        fill="none"
        stroke={`url(#ios-th-${uid})`}
        strokeWidth="2.8"
        strokeLinecap="round"
      />
      <circle cx={cx.toFixed(1)} cy={cy.toFixed(1)} r="2.2" fill={isFollowLight ? "#0f172a" : "#ffffff"} />
    </svg>
  );
};

export const IosSymmetricWaveform: React.FC<{ active?: boolean; compact?: boolean }> = ({
  active = true,
  compact = false,
}) => {
  const isFollowLight = useIsFollowLight();
  const heights = compact
    ? [3, 6, 9, 10, 8, 5, 3]
    : [4, 7, 12, 8, 15, 11, 16, 9, 13, 7, 10, 6, 4];
  const width = compact ? 28 : 56;
  const height = compact ? 10 : 16;
  const step = compact ? 3.8 : 4.2;
  const barW = compact ? 2 : 2.2;
  return (
    <svg width={width} height={height} viewBox={`0 0 ${width} ${height}`} className="gili-ios-visual-svg shrink-0">
      {heights.map((h, i) => {
        const barH = active ? h : Math.max(2, Math.round(h * 0.45));
        return (
          <rect
            key={i}
            x={i * step + 1}
            y={(height - barH) / 2}
            width={barW}
            height={barH}
            rx={barW / 2}
            fill={
              isFollowLight
                ? active
                  ? "rgba(3, 105, 161, 0.85)"
                  : "rgba(15, 23, 42, 0.34)"
                : active
                ? "rgba(186, 230, 253, 0.9)"
                : "rgba(255,255,255,0.38)"
            }
          />
        );
      })}
    </svg>
  );
};

export const IosSoundwaveArcs: React.FC<{
  color?: string;
  mirrored?: boolean;
}> = ({ color = "rgba(15, 23, 42, 0.35)", mirrored = false }) => (
  <svg
    width="14"
    height="22"
    viewBox="0 0 14 22"
    className={`gili-ios-visual-svg shrink-0 ${mirrored ? "-scale-x-100" : ""}`}
  >
    <path
      d="M2.5 7 A6.5 6.5 0 0 1 2.5 15"
      fill="none"
      stroke={color}
      strokeWidth="1.5"
      strokeLinecap="round"
    />
    <path
      d="M6.5 4 A10 10 0 0 1 6.5 18"
      fill="none"
      stroke={color}
      strokeWidth="1.5"
      strokeLinecap="round"
    />
    <path
      d="M10.5 1.5 A13.5 13.5 0 0 1 10.5 20.5"
      fill="none"
      stroke={color}
      strokeWidth="1.4"
      strokeLinecap="round"
    />
  </svg>
);

export const IosPrivacyShieldSvg: React.FC<{ size?: number }> = ({
  size = 16,
}) => {
  const isFollowLight = useIsFollowLight();
  const uid = sanitizeSvgId(useId());
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 24 24"
      className="gili-ios-visual-svg shrink-0"
    >
      <defs>
        <linearGradient id={`ios-shd-${uid}`} x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stopColor={isFollowLight ? "#475569" : "#e2e8f0"} stopOpacity="0.88" />
          <stop offset="100%" stopColor={isFollowLight ? "#1e293b" : "#64748b"} stopOpacity="0.72" />
        </linearGradient>
      </defs>
      <path
        d="M12 2.5 L4.5 5.6 V11.4 C4.5 16.3 7.7 20.6 12 22 C16.3 20.6 19.5 16.3 19.5 11.4 V5.6 L12 2.5 Z"
        fill={`url(#ios-shd-${uid})`}
        stroke={isFollowLight ? "rgba(15,23,42,0.28)" : "rgba(255,255,255,0.28)"}
        strokeWidth="1"
      />
      <path
        d="M12 3.2 V21.2 C15.8 19.9 18.8 16 18.8 11.4 V6 L12 3.2 Z"
        fill="rgba(0,0,0,0.22)"
      />
    </svg>
  );
};

export const IosHorizonCurve: React.FC<{ color?: string }> = ({
  color = "#5eead4",
}) => (
  <svg
    viewBox="0 0 120 40"
    preserveAspectRatio="none"
    className="gili-ios-visual-svg w-full h-full"
  >
    <path
      d="M0 39 Q60 22 120 39"
      fill="none"
      stroke={color}
      strokeOpacity="0.45"
      strokeWidth="1.4"
    />
    <path
      d="M0 39 Q60 24 120 39 L120 40 L0 40 Z"
      fill={color}
      fillOpacity="0.14"
    />
  </svg>
);

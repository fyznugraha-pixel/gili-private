import React, { useId } from "react";

export type IosWeatherKind =
  | "sunny"
  | "partly"
  | "cloudy"
  | "rain"
  | "storm"
  | "snow"
  | "night";

const MAIN_CLOUD_PATH =
  "M 10.5 24 C 7.2 24 5 21.6 5 18.6 C 5 15.8 7 13.5 9.8 13.1 C 11.2 8.9 15.1 6.5 19.6 6.8 C 23.8 7.1 27.1 9.8 28.1 13.5 C 31.6 13.6 34.4 16.2 34.4 19.3 C 34.4 22.1 32.1 24 29.1 24 Z";

const BACK_CLOUD_PATH =
  "M 21 17.5 C 18.8 17.5 17.2 15.9 17.2 13.9 C 17.2 12 18.5 10.5 20.4 10.2 C 21.3 7.4 23.9 5.8 26.9 6 C 29.7 6.2 31.9 8 32.6 10.5 C 35 10.6 36.8 12.3 36.8 14.4 C 36.8 16.3 35.3 17.5 33.3 17.5 Z";

const DROPLET_PATH =
  "M 0 -2.5 C 1.15 -0.85 1.65 0.45 1.65 1.35 A 1.65 1.65 0 1 1 -1.65 1.35 C -1.65 0.45 -1.15 -0.85 0 -2.5 Z";

function sanitizeSvgId(raw: string): string {
  return raw.replace(/[^a-zA-Z0-9_-]/g, "");
}

export function classifyWeatherKind(
  code?: number | string | null,
  condition?: string | null
): IosWeatherKind {
  const text = String(condition || "").toLowerCase();
  if (typeof code === "number") {
    if (code >= 95) return "storm";
    if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return "rain";
    if ((code >= 71 && code <= 77) || code === 85 || code === 86) return "snow";
    if (code === 0) return "sunny";
    if (code === 1 || code === 2) return "partly";
    if (code >= 3 && code <= 48) return "cloudy";
  }
  if (text.includes("petir") || text.includes("thunder") || text.includes("storm")) {
    return "storm";
  }
  if (
    text.includes("hujan") ||
    text.includes("rain") ||
    text.includes("gerimis") ||
    text.includes("drizzle") ||
    text.includes("shower")
  ) {
    return "rain";
  }
  if (text.includes("salju") || text.includes("snow")) return "snow";
  if (text.includes("malam") || text.includes("night")) return "night";
  if (text.includes("cerah") || text.includes("clear") || text.includes("sunny")) {
    return text.includes("sebagian") || text.includes("partly") ? "partly" : "sunny";
  }
  if (text.includes("berawan") || text.includes("cloud") || text.includes("kabut") || text.includes("fog")) {
    return text.includes("sebagian") || text.includes("partly") ? "partly" : "cloudy";
  }
  return "partly";
}

export function getWeatherSkyGradient(
  kind: IosWeatherKind,
  compact = false
): string {
  switch (kind) {
    case "sunny":
      return compact
        ? "linear-gradient(155deg, #1d64c2 0%, #3b82f6 62%, #0284c7 100%)"
        : "linear-gradient(150deg, #1d64c2 0%, #4b82cf 58%, #8f8a88 100%)";
    case "cloudy":
      return "linear-gradient(155deg, #3b4b63 0%, #52647d 55%, #2b384c 100%)";
    case "rain":
      return "linear-gradient(155deg, #254670 0%, #375d8c 50%, #1c314f 100%)";
    case "storm":
      return "linear-gradient(155deg, #1e1b4b 0%, #312e81 55%, #111827 100%)";
    case "snow":
      return "linear-gradient(155deg, #3b6998 0%, #6495c2 55%, #2a496b 100%)";
    case "night":
      return "linear-gradient(155deg, #0b132b 0%, #1c2541 55%, #0f172a 100%)";
    default:
      return compact
        ? "linear-gradient(160deg, #1e57a8 0%, #2e7de0 58%, #1d5fb8 100%)"
        : "linear-gradient(155deg, #2b64b8 0%, #5b89c9 54%, #9e8d84 100%)";
  }
}

export const IosWeatherScene: React.FC<{
  kind: IosWeatherKind;
  compact?: boolean;
}> = ({ kind, compact = false }) => {
  const uid = sanitizeSvgId(useId());
  const w = compact ? 30 : 40;
  const h = compact ? 23 : 31;
  const isRainLike = kind === "rain" || kind === "storm";
  const isMultiCloud = kind === "cloudy" || isRainLike;

  return (
    <svg
      width={w}
      height={h}
      viewBox="0 0 44 34"
      preserveAspectRatio="xMidYMid meet"
      className="gili-ios-visual-svg shrink-0"
    >
      <defs>
        <radialGradient id={`ios-wsun-${uid}`} cx="38%" cy="35%" r="62%">
          <stop offset="0%" stopColor="#fff8c5" />
          <stop offset="45%" stopColor="#facc15" />
          <stop offset="82%" stopColor="#f59e0b" />
          <stop offset="100%" stopColor="#ea580c" />
        </radialGradient>

        <radialGradient id={`ios-whalo-${uid}`} cx="50%" cy="50%" r="50%">
          <stop offset="0%" stopColor="#fde047" stopOpacity="0.52" />
          <stop offset="60%" stopColor="#facc15" stopOpacity="0.18" />
          <stop offset="100%" stopColor="#f59e0b" stopOpacity="0" />
        </radialGradient>

        <linearGradient id={`ios-wback-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor={isRainLike ? "#94a3b8" : "#cbd5e1"} />
          <stop offset="65%" stopColor={isRainLike ? "#64748b" : "#94a3b8"} />
          <stop offset="100%" stopColor={isRainLike ? "#475569" : "#64748b"} />
        </linearGradient>

        <linearGradient id={`ios-wcld-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor={isRainLike ? "#f8fafc" : "#ffffff"} />
          <stop offset="56%" stopColor={isRainLike ? "#dde8f5" : "#eef4fc"} />
          <stop offset="100%" stopColor={isRainLike ? "#9db2cb" : "#bed2e8"} />
        </linearGradient>

        <radialGradient id={`ios-wpuff-${uid}`} cx="45%" cy="32%" r="62%">
          <stop offset="0%" stopColor="#ffffff" stopOpacity="0.92" />
          <stop offset="65%" stopColor="#ffffff" stopOpacity="0.32" />
          <stop offset="100%" stopColor="#ffffff" stopOpacity="0" />
        </radialGradient>

        <linearGradient id={`ios-wbase-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor="#7c96b6" stopOpacity="0" />
          <stop offset="100%" stopColor={isRainLike ? "#4c6788" : "#7896b8"} stopOpacity="0.55" />
        </linearGradient>

        <radialGradient id={`ios-wspill-${uid}`} cx="78%" cy="40%" r="50%">
          <stop offset="0%" stopColor="#fef3c7" stopOpacity="0.55" />
          <stop offset="100%" stopColor="#fef3c7" stopOpacity="0" />
        </radialGradient>

        <linearGradient id={`ios-wdrop-${uid}`} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor="#e0f2fe" />
          <stop offset="50%" stopColor="#7dd3fc" />
          <stop offset="100%" stopColor="#0ea5e9" />
        </linearGradient>

        <linearGradient id={`ios-wmoon-${uid}`} x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stopColor="#fef9c3" />
          <stop offset="100%" stopColor="#facc15" />
        </linearGradient>

        <clipPath id={`ios-wclip-${uid}`}>
          <path d={MAIN_CLOUD_PATH} />
        </clipPath>
      </defs>

      {kind === "sunny" || kind === "partly" ? (
        <>
          <circle
            cx={kind === "sunny" ? 22 : 29.5}
            cy={kind === "sunny" ? 17 : 10.8}
            r={kind === "sunny" ? 13 : 10.5}
            fill={`url(#ios-whalo-${uid})`}
          />
          <circle
            cx={kind === "sunny" ? 22 : 29.5}
            cy={kind === "sunny" ? 17 : 10.8}
            r={kind === "sunny" ? 8.2 : 6.4}
            fill={`url(#ios-wsun-${uid})`}
          />
        </>
      ) : null}

      {kind === "night" ? (
        <>
          <circle cx="30" cy="11" r="10" fill={`url(#ios-whalo-${uid})`} opacity="0.55" />
          <path
            d="M 29.5 5.2 A 6.2 6.2 0 1 0 36 14 A 4.8 4.8 0 1 1 29.5 5.2 Z"
            fill={`url(#ios-wmoon-${uid})`}
          />
          <circle cx="11" cy="7.5" r="0.9" fill="#ffffff" fillOpacity="0.72" />
          <circle cx="17" cy="4.8" r="0.7" fill="#ffffff" fillOpacity="0.55" />
        </>
      ) : null}

      {isMultiCloud ? (
        <path
          d={BACK_CLOUD_PATH}
          fill={`url(#ios-wback-${uid})`}
          opacity="0.88"
        />
      ) : null}

      {kind !== "sunny" ? (
        <>
          <ellipse
            cx="19.8"
            cy="24.6"
            rx="11.5"
            ry="1.8"
            fill="#0f172a"
            fillOpacity={isRainLike ? "0.28" : "0.18"}
          />
          <path d={MAIN_CLOUD_PATH} fill={`url(#ios-wcld-${uid})`} />
          <g clipPath={`url(#ios-wclip-${uid})`}>
            <circle cx="19.4" cy="11.6" r="8.2" fill={`url(#ios-wpuff-${uid})`} />
            <circle cx="11.2" cy="16.5" r="5.6" fill={`url(#ios-wpuff-${uid})`} opacity="0.85" />
            <circle cx="28.2" cy="16.4" r="6" fill={`url(#ios-wpuff-${uid})`} opacity="0.82" />
            {kind === "partly" ? (
              <rect x="6" y="6" width="30" height="19" fill={`url(#ios-wspill-${uid})`} />
            ) : null}
            <rect x="4" y="18.2" width="32" height="6.5" fill={`url(#ios-wbase-${uid})`} />
          </g>
        </>
      ) : null}

      {kind === "rain" ? (
        <g>
          <path
            d={DROPLET_PATH}
            transform="translate(11.5 27.6) rotate(16) scale(0.86)"
            fill={`url(#ios-wdrop-${uid})`}
          />
          <path
            d={DROPLET_PATH}
            transform="translate(17.8 29.2) rotate(16) scale(0.92)"
            fill={`url(#ios-wdrop-${uid})`}
          />
          <path
            d={DROPLET_PATH}
            transform="translate(24.2 27.1) rotate(16) scale(0.88)"
            fill={`url(#ios-wdrop-${uid})`}
          />
          <path
            d={DROPLET_PATH}
            transform="translate(30.2 28.9) rotate(16) scale(0.76)"
            fill="#7dd3fc"
            fillOpacity="0.68"
          />
        </g>
      ) : null}

      {kind === "storm" ? (
        <g>
          <path
            d={DROPLET_PATH}
            transform="translate(10.8 27.6) rotate(16) scale(0.82)"
            fill={`url(#ios-wdrop-${uid})`}
          />
          <path
            d={DROPLET_PATH}
            transform="translate(28.8 27.6) rotate(16) scale(0.82)"
            fill={`url(#ios-wdrop-${uid})`}
          />
          <path
            d="M 21.4 22.8 L 17.8 28 L 20.6 28 L 18.8 32.8 L 24.4 26.7 L 21.4 26.7 Z"
            fill="#fde047"
            stroke="#f59e0b"
            strokeWidth="0.4"
            strokeLinejoin="round"
          />
        </g>
      ) : null}

      {kind === "snow" ? (
        <g fill="#f8fafc">
          <circle cx="11.5" cy="27.2" r="1.45" fillOpacity="0.92" />
          <circle cx="17.8" cy="29.4" r="1.6" fillOpacity="0.96" />
          <circle cx="24" cy="27" r="1.45" fillOpacity="0.9" />
          <circle cx="29.8" cy="29.1" r="1.3" fillOpacity="0.72" />
          <circle cx="14.5" cy="31" r="1.15" fillOpacity="0.68" />
        </g>
      ) : null}
    </svg>
  );
};

import React, { useId } from "react";
import type { IdleContentStyle } from "./idleStyleTypes";
import type { IdleSlotItem } from "../IdleLayoutSetting";
import {
  IdleBatteryGlyph,
  IdleCalendarTile,
  IdleCpuGlyph,
  IdleNetGlyph,
  IdleNotifGlyph,
  IdlePingGlyph,
  IdlePrayerGlyph,
  IdleRamGlyph,
  IdleShelfGlyph,
  IdleTodoGlyph,
  IdleWeatherGlyph,
} from "./IdleSlotIcons";

interface IdleOptionGlyphProps {
  item: IdleSlotItem;
  style: IdleContentStyle;
  isSelected: boolean;
  isLightMode: boolean;
  dayNum?: string;
  dayLabel?: string;
}

const ClockOptionGlyph: React.FC<{
  style: IdleContentStyle;
  isLight: boolean;
  customColor?: string | null;
}> = ({ style, isLight, customColor }) => {
  const gid = useId();
  const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
  const blue = customColor || (isLight ? "#0284c7" : "#38bdf8");

  if (style === "pixel") {
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" shapeRendering="crispEdges" className="shrink-0">
        <rect x="2" y="0" width="7" height="1" fill={blue} />
        <rect x="2" y="10" width="7" height="1" fill={blue} />
        <rect x="0" y="2" width="1" height="7" fill={blue} />
        <rect x="10" y="2" width="1" height="7" fill={blue} />
        <rect x="1" y="1" width="9" height="9" fill={blue} fillOpacity={0.16} />
        <rect x="5" y="2" width="1" height="4" fill={fg} />
        <rect x="5" y="5" width="3" height="1" fill={fg} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    const ring: Array<[number, number]> = [
      [5.5, 1.3], [8.5, 2.5], [9.7, 5.5], [8.5, 8.5],
      [5.5, 9.7], [2.5, 8.5], [1.3, 5.5], [2.5, 2.5],
    ];
    return (
      <svg width="11" height="11" viewBox="0 0 11 11" className="shrink-0">
        {ring.map(([cx, cy]) => (
          <circle key={`${cx}-${cy}`} cx={cx} cy={cy} r="1" fill={fg} fillOpacity={0.78} />
        ))}
        <circle cx="5.5" cy="5.5" r="1.4" fill={customColor || (isLight ? "#dc2626" : "#ef4444")} />
      </svg>
    );
  }

  if (style === "compact_badge") {
    const badgeFill = customColor || (isLight ? "#0f172a" : "#ffffff");
    const handColor = customColor
      ? isLight
        ? "#ffffff"
        : "#0a84ff"
      : isLight
      ? "#ffffff"
      : "#07090d";
    return (
      <svg width="13.5" height="13.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <circle cx="8" cy="8" r="6.2" fill={badgeFill} />
        <path
          d="M8 4.4v3.8l2.5 1.5"
          stroke={handColor}
          strokeWidth="1.75"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
      </svg>
    );
  }

  if (style === "swiss") {
    return (
      <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <circle cx="8" cy="8" r="5.6" stroke={fg} strokeOpacity={0.5} strokeWidth="1.35" />
        <path d="M8 4.4v3.8l2.5 1.4" stroke={fg} strokeWidth="1.5" strokeLinecap="round" strokeLinejoin="round" />
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-clk`;
    return (
      <svg width="13" height="13" viewBox="0 0 16 16" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor={customColor || "#7dd3fc"} />
            <stop offset="100%" stopColor={customColor || "#0284c7"} />
          </linearGradient>
        </defs>
        <circle cx="8" cy="8" r="6" fill={`url(#${gradId})`} fillOpacity={0.28} stroke={`url(#${gradId})`} strokeWidth="1.2" />
        <path d="M8 4.5v3.6l2.4 1.3" stroke={fg} strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" />
      </svg>
    );
  }

  // duotone & split_wing
  return (
    <svg width="13" height="13" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <circle cx="8" cy="8" r="6" fill={blue} fillOpacity={0.22} />
      <circle cx="8" cy="8" r="6" stroke={blue} strokeOpacity={0.55} strokeWidth="1.1" />
      <path d="M8 4.5v3.6l2.4 1.4" stroke={blue} strokeWidth="1.65" strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
};

const SmartOptionGlyph: React.FC<{
  style: IdleContentStyle;
  isLight: boolean;
  customColor?: string | null;
}> = ({ style, isLight, customColor }) => {
  const gid = useId();
  const fg = customColor || (isLight ? "#7c3aed" : "#c084fc");

  if (style === "pixel") {
    return (
      <svg width="12" height="10" viewBox="0 0 12 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="2" y="1" width="8" height="2" fill={fg} />
        <rect x="1" y="4" width="10" height="2" fill={fg} fillOpacity={0.7} />
        <rect x="0" y="7" width="12" height="2" fill={fg} fillOpacity={0.42} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    return (
      <svg width="11" height="9" viewBox="0 0 11 9" className="shrink-0">
        <circle cx="5.5" cy="1.5" r="1.2" fill={fg} />
        <circle cx="2.5" cy="4.5" r="1.15" fill={fg} fillOpacity={0.8} />
        <circle cx="5.5" cy="4.5" r="1.15" fill={fg} fillOpacity={0.8} />
        <circle cx="8.5" cy="4.5" r="1.15" fill={fg} fillOpacity={0.8} />
        <circle cx="1.5" cy="7.5" r="1.1" fill={fg} fillOpacity={0.45} />
        <circle cx="5.5" cy="7.5" r="1.1" fill={fg} fillOpacity={0.45} />
        <circle cx="9.5" cy="7.5" r="1.1" fill={fg} fillOpacity={0.45} />
      </svg>
    );
  }

  if (style === "compact_badge") {
    return (
      <svg width="14" height="10" viewBox="0 0 16 11" fill="none" className="shrink-0">
        <rect x="2" y="1" width="12" height="3.2" rx="1.6" fill={fg} />
        <rect x="0.8" y="6.2" width="14.4" height="3.2" rx="1.6" fill={fg} fillOpacity={0.48} />
      </svg>
    );
  }

  if (style === "swiss") {
    const mono = customColor || (isLight ? "#0f172a" : "#ffffff");
    return (
      <svg width="13" height="10" viewBox="0 0 16 12" fill="none" className="shrink-0">
        <path d="M2.5 3.5h11M4.5 6.5h7M2.5 9.5h11" stroke={mono} strokeWidth="1.5" strokeLinecap="round" />
      </svg>
    );
  }

  if (style === "jewels") {
    const gradId = `${gid}-smt`;
    return (
      <svg width="13" height="12" viewBox="0 0 16 14" fill="none" className="shrink-0">
        <defs>
          <linearGradient id={gradId} x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stopColor={customColor || "#e9d5ff"} />
            <stop offset="100%" stopColor={customColor || "#9333ea"} />
          </linearGradient>
        </defs>
        <path d="M8 1.5L14 4.8L8 8.1L2 4.8L8 1.5Z" fill={`url(#${gradId})`} />
        <path d="M2.5 8.2L8 11.2L13.5 8.2" stroke={`url(#${gradId})`} strokeOpacity={0.7} strokeWidth="1.5" strokeLinecap="round" strokeLinejoin="round" />
      </svg>
    );
  }

  // duotone & split_wing
  return (
    <svg width="13" height="12" viewBox="0 0 16 14" fill="none" className="shrink-0">
      <path d="M8 1.6L14 4.8L8 8L2 4.8L8 1.6Z" fill={fg} fillOpacity={0.9} />
      <path d="M2.6 8.3L8 11.2L13.4 8.3" stroke={fg} strokeOpacity={0.5} strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
};

const FpsOptionGlyph: React.FC<{
  style: IdleContentStyle;
  isLight: boolean;
  customColor?: string | null;
}> = ({ style, isLight, customColor }) => {
  const teal = customColor || (isLight ? "#0f766e" : "#2dd4bf");

  if (style === "pixel") {
    return (
      <span
        data-custom-color="1"
        className="idle-pixel-font text-[7.5px] font-bold leading-none shrink-0"
        style={{ color: customColor || (isLight ? "#0f766e" : "#fff4d6") }}
      >
        60
      </span>
    );
  }

  if (style === "dot_matrix") {
    return (
      <svg width="12" height="9" viewBox="0 0 12 9" className="shrink-0">
        <circle cx="1.8" cy="7.2" r="1.15" fill={teal} fillOpacity={0.45} />
        <circle cx="3.2" cy="3.6" r="1.15" fill={teal} fillOpacity={0.75} />
        <circle cx="6" cy="2" r="1.15" fill={teal} />
        <circle cx="8.8" cy="3.6" r="1.15" fill={teal} />
        <circle cx="10.2" cy="7.2" r="1.15" fill={customColor || "#ef4444"} />
      </svg>
    );
  }

  if (style === "compact_badge") {
    return (
      <span
        data-custom-color="1"
        className="inline-flex items-center justify-center rounded-full font-extrabold leading-none tabular-nums shrink-0"
        style={{
          height: 15,
          padding: "0 4.5px",
          fontSize: 8.5,
          backgroundColor: customColor ? "rgba(255,255,255,0.22)" : teal,
          color: customColor || "#042f2e",
        }}
      >
        60
      </span>
    );
  }

  if (style === "swiss") {
    const fg = customColor || (isLight ? "#0f172a" : "#ffffff");
    return (
      <svg width="13" height="10" viewBox="0 0 16 12" fill="none" className="shrink-0">
        <path d="M2.2 10a5.8 5.8 0 0 1 11.6 0" stroke={fg} strokeOpacity={0.45} strokeWidth="1.4" strokeLinecap="round" />
        <path d="M8 9.8L11.2 5.4" stroke={fg} strokeWidth="1.55" strokeLinecap="round" />
      </svg>
    );
  }

  // duotone, jewels, split_wing
  return (
    <svg width="13" height="10.5" viewBox="0 0 16 12" fill="none" className="shrink-0">
      <path d="M2 10a6 6 0 0 1 12 0" fill={teal} fillOpacity={0.22} stroke={teal} strokeOpacity={0.55} strokeWidth="1.35" strokeLinecap="round" />
      <path d="M8 9.8L11.4 5.2" stroke={teal} strokeWidth="1.7" strokeLinecap="round" />
      <circle cx="8" cy="9.8" r="1.3" fill={teal} />
    </svg>
  );
};

const EmptyOptionGlyph: React.FC<{
  style: IdleContentStyle;
  isLight: boolean;
  customColor?: string | null;
}> = ({ style, isLight, customColor }) => {
  const fg = customColor || (isLight ? "#737373" : "#71717a");

  if (style === "pixel") {
    return (
      <svg width="10" height="10" viewBox="0 0 10 10" shapeRendering="crispEdges" className="shrink-0">
        <rect x="1" y="1" width="2" height="2" fill={fg} />
        <rect x="3" y="3" width="2" height="2" fill={fg} />
        <rect x="5" y="5" width="2" height="2" fill={fg} />
        <rect x="7" y="7" width="2" height="2" fill={fg} />
        <rect x="7" y="1" width="2" height="2" fill={fg} fillOpacity={0.55} />
        <rect x="1" y="7" width="2" height="2" fill={fg} fillOpacity={0.55} />
      </svg>
    );
  }

  if (style === "dot_matrix") {
    return (
      <svg width="10" height="10" viewBox="0 0 10 10" className="shrink-0">
        <circle cx="2" cy="2" r="1.1" fill={fg} />
        <circle cx="5" cy="5" r="1.1" fill={fg} />
        <circle cx="8" cy="8" r="1.1" fill={fg} />
        <circle cx="8" cy="2" r="1.1" fill={fg} fillOpacity={0.4} />
        <circle cx="2" cy="8" r="1.1" fill={fg} fillOpacity={0.4} />
      </svg>
    );
  }

  return (
    <svg width="12.5" height="12.5" viewBox="0 0 16 16" fill="none" className="shrink-0">
      <circle cx="8" cy="8" r="5.3" stroke={fg} strokeOpacity={0.55} strokeWidth="1.45" />
      <path d="M4.2 11.8L11.8 4.2" stroke={fg} strokeWidth="1.55" strokeLinecap="round" />
    </svg>
  );
};

export const IdleOptionGlyph: React.FC<IdleOptionGlyphProps> = ({
  item,
  style,
  isSelected,
  isLightMode,
  dayNum = "29",
  dayLabel = "MIN",
}) => {
  // On selected state: Light Mode uses a white tile (#ffffff), Dark Mode uses translucent white/20 on blue
  const glyphLight = isLightMode;
  const selectedTint = isSelected ? (isLightMode ? "#007aff" : "#ffffff") : null;

  switch (item) {
    case "battery":
      return (
        <span className={style === "compact_badge" ? "scale-[0.86] origin-center flex items-center" : "flex items-center"}>
          <IdleBatteryGlyph
            style={style}
            isLight={glyphLight}
            customColor={selectedTint}
            percent={86}
            isCharging={true}
          />
        </span>
      );

    case "clock":
      return (
        <span className={style === "compact_badge" ? "scale-[0.86] origin-center flex items-center" : "flex items-center"}>
          <ClockOptionGlyph style={style} isLight={glyphLight} customColor={selectedTint} />
        </span>
      );

    case "date":
      return (
        <span className={style === "compact_badge" ? "scale-[0.9] origin-center flex items-center" : "flex items-center"}>
          <IdleCalendarTile
            style={style}
            isLight={glyphLight}
            customColor={selectedTint}
            dayNum={dayNum}
            dayLabel={dayLabel}
          />
        </span>
      );

    case "cpu":
      return (
        <span className={style === "compact_badge" ? "scale-[0.88] origin-center flex items-center" : "flex items-center"}>
          <IdleCpuGlyph
            style={style}
            isLight={glyphLight}
            customColor={selectedTint}
            usage={42}
          />
        </span>
      );

    case "ram":
      return (
        <span className={style === "compact_badge" ? "scale-[0.88] origin-center flex items-center" : "flex items-center"}>
          <IdleRamGlyph
            style={style}
            isLight={glyphLight}
            customColor={selectedTint}
            usage={58}
          />
        </span>
      );

    case "netspeed":
      return (
        <IdleNetGlyph
          style={style}
          isLight={glyphLight}
          customColor={selectedTint}
          isActive={true}
          hasUpload={true}
        />
      );

    case "smart":
      return (
        <SmartOptionGlyph style={style} isLight={glyphLight} customColor={selectedTint} />
      );

    case "ping":
      return <IdlePingGlyph style={style} isLight={glyphLight} ping={18} />;

    case "weather":
      return (
        <IdleWeatherGlyph
          style={style}
          isLight={glyphLight}
          customColor={selectedTint}
          code={1}
        />
      );

    case "todo":
      if (style === "compact_badge") {
        return (
          <span
            data-custom-color="1"
            className="inline-flex items-center justify-center rounded-full font-extrabold leading-none tabular-nums shrink-0"
            style={{
              width: 15,
              height: 15,
              fontSize: 8.5,
              backgroundColor: "#fbbf24",
              color: "#090a0e",
            }}
          >
            3
          </span>
        );
      }
      return (
        <IdleTodoGlyph
          style={style}
          isLight={glyphLight}
          customColor={selectedTint}
          active={true}
        />
      );

    case "prayer":
      return (
        <IdlePrayerGlyph
          style={style}
          isLight={glyphLight}
          customColor={selectedTint}
        />
      );

    case "notifications":
      if (style === "compact_badge") {
        return (
          <span
            data-custom-color="1"
            className="inline-flex items-center justify-center rounded-full font-extrabold leading-none tabular-nums shrink-0"
            style={{
              width: 15,
              height: 15,
              fontSize: 8.5,
              backgroundColor: glyphLight ? "#6366f1" : "#818cf8",
              color: "#ffffff",
            }}
          >
            4
          </span>
        );
      }
      return (
        <IdleNotifGlyph
          style={style}
          isLight={glyphLight}
          customColor={selectedTint}
          active={true}
        />
      );

    case "shelf":
      if (style === "compact_badge") {
        return (
          <span
            data-custom-color="1"
            className="inline-flex items-center justify-center rounded-full font-extrabold leading-none tabular-nums shrink-0"
            style={{
              width: 15,
              height: 15,
              fontSize: 8.5,
              backgroundColor: "#38bdf8",
              color: "#090a0e",
            }}
          >
            2
          </span>
        );
      }
      return (
        <IdleShelfGlyph
          style={style}
          isLight={glyphLight}
          customColor={selectedTint}
          active={true}
        />
      );

    case "fps":
      return <FpsOptionGlyph style={style} isLight={glyphLight} customColor={selectedTint} />;

    case "none":
    default:
      return <EmptyOptionGlyph style={style} isLight={glyphLight} customColor={selectedTint} />;
  }
};

import React from "react";
import { Bell } from "@phosphor-icons/react/Bell";
import { ClockCountdown } from "@phosphor-icons/react/ClockCountdown";
import { FadersHorizontal } from "@phosphor-icons/react/FadersHorizontal";
import { GearSix } from "@phosphor-icons/react/GearSix";
import { HandHeart } from "@phosphor-icons/react/HandHeart";
import { Keyboard } from "@phosphor-icons/react/Keyboard";
import { Monitor } from "@phosphor-icons/react/Monitor";
import { NewspaperClipping } from "@phosphor-icons/react/NewspaperClipping";
import { Shapes } from "@phosphor-icons/react/Shapes";
import { SquaresFour } from "@phosphor-icons/react/SquaresFour";
import { Stack } from "@phosphor-icons/react/Stack";
import { Swatches } from "@phosphor-icons/react/Swatches";
import { Tabs } from "@phosphor-icons/react/Tabs";

export interface TactileIconProps {
  size?: number;
  className?: string;
}

const fillIconProps = (size: number, className?: string) => ({
  size,
  weight: "fill" as const,
  "aria-hidden": true as const,
  className,
});

export const TactileAboutIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <NewspaperClipping {...fillIconProps(size, className)} />
);

export const TactileSupportIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <HandHeart {...fillIconProps(size, className)} />
);

export const TactileTabsIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <Tabs {...fillIconProps(size, className)} />
);

export const TactileAppearanceIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <Swatches {...fillIconProps(size, className)} />
);

export const TactileIdleIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <svg
    width={size}
    height={size}
    viewBox="0 0 256 256"
    fill="currentColor"
    aria-hidden="true"
    className={className}
  >
    {/* Phosphor-fill matched horizontal Idle Bar pill with Left / Center / Right slot cutouts */}
    <path
      fillRule="evenodd"
      clipRule="evenodd"
      d="M76 68H180A60 60 0 0 1 180 188H76A60 60 0 0 1 76 68ZM64 110A18 18 0 1 0 64 146A18 18 0 1 0 64 110ZM118 112H138A16 16 0 0 1 138 144H118A16 16 0 0 1 118 112ZM192 110A18 18 0 1 0 192 146A18 18 0 1 0 192 110Z"
    />
  </svg>
);

export const TactileStandbyIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <ClockCountdown {...fillIconProps(size, className)} />
);

export const TactileTaskbarIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <svg
    width={size}
    height={size}
    viewBox="0 0 256 256"
    fill="currentColor"
    aria-hidden="true"
    className={className}
  >
    {/* Phosphor-fill matched monitor frame with solid bottom Taskbar dock and 3 app-icon cutouts */}
    <path
      fillRule="evenodd"
      clipRule="evenodd"
      d="M40 40H216A16 16 0 0 1 232 56V200A16 16 0 0 1 216 216H40A16 16 0 0 1 24 200V56A16 16 0 0 1 40 40ZM44 60V144H212V60H44ZM58 168H82V192H58V168ZM116 168H140V192H116V168ZM174 168H198V192H174V168Z"
    />
  </svg>
);

export const TactileWidgetsIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <SquaresFour {...fillIconProps(size, className)} />
);

export const TactileGeneralIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <FadersHorizontal {...fillIconProps(size, className)} />
);

export const TactileNotificationsIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <Bell {...fillIconProps(size, className)} />
);

export const TactileShortcutsIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <Keyboard {...fillIconProps(size, className)} />
);

export const TactileSystemIcon: React.FC<TactileIconProps> = ({ size = 17, className }) => (
  <GearSix {...fillIconProps(size, className)} />
);

export const TactileScreenEdgeIcon: React.FC<TactileIconProps> = ({ size = 18, className }) => (
  <Monitor {...fillIconProps(size, className)} />
);

export const TactileModulesRailIcon: React.FC<TactileIconProps> = ({ size = 18, className }) => (
  <Stack {...fillIconProps(size, className)} />
);

export const TactileAppTilesIcon: React.FC<TactileIconProps> = ({ size = 18, className }) => (
  <Shapes {...fillIconProps(size, className)} />
);

export type TactileIconTone = "cobalt" | "teal" | "amber" | "neutral";

interface TactileIconWellProps {
  children: React.ReactNode;
  isLightMode: boolean;
  isActive?: boolean;
  tone?: TactileIconTone;
  size?: "sm" | "md" | "lg";
  className?: string;
}

const ICON_TONE_CLASSES: Record<TactileIconTone, { dark: string; light: string }> = {
  cobalt: { dark: "text-[#60A5FA]", light: "text-[#1D4ED8]" },
  teal: { dark: "text-[#2DD4BF]", light: "text-[#115E59]" },
  amber: { dark: "text-[#FBBF24]", light: "text-[#92400E]" },
  neutral: { dark: "text-[#CBD5E1]", light: "text-[#334155]" },
};

export const TactileIconWell: React.FC<TactileIconWellProps> = ({
  children,
  isLightMode,
  isActive = false,
  tone = "neutral",
  size = "md",
  className = "",
}) => {
  const sizeClass =
    size === "sm"
      ? "w-7 h-7 rounded-[8px]"
      : size === "lg"
      ? "w-10 h-10 rounded-[11px]"
      : "w-9 h-9 rounded-[10px]";

  // Frame always stays neutral Tactile Matte; color lives strictly on the icon glyph.
  const frameClass = isActive
    ? isLightMode
      ? "bg-[#EEF1F6] border-black/[0.12] shadow-[inset_0_1px_0_rgba(255,255,255,0.95)]"
      : "bg-[#232733] border-white/[0.12] shadow-[inset_0_1px_0_rgba(255,255,255,0.08)]"
    : isLightMode
    ? "bg-[#E6E9F0] border-black/[0.08] shadow-[inset_0_1px_0_rgba(255,255,255,0.85)]"
    : "bg-[#1B1E26] border-white/[0.08] shadow-[inset_0_1px_0_rgba(255,255,255,0.06)]";

  const resolvedTone: TactileIconTone =
    tone === "neutral" && isActive ? "cobalt" : tone;
  const iconColorClass = isLightMode
    ? ICON_TONE_CLASSES[resolvedTone].light
    : ICON_TONE_CLASSES[resolvedTone].dark;

  return (
    <div
      className={`relative border flex items-center justify-center shrink-0 transition-colors ${sizeClass} ${frameClass} ${iconColorClass} ${className}`}
    >
      {children}
    </div>
  );
};

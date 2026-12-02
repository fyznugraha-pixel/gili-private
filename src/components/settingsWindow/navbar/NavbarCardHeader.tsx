import React from "react";
import { TactileIconTone, TactileIconWell } from "../SettingsTactileIcons";

interface NavbarCardHeaderProps {
  icon: React.ReactNode;
  tone?: TactileIconTone;
  title: React.ReactNode;
  subtitle: React.ReactNode;
  isLightMode: boolean;
  rightSlot?: React.ReactNode;
}

export const NavbarCardHeader: React.FC<NavbarCardHeaderProps> = ({
  icon,
  tone = "cobalt",
  title,
  subtitle,
  isLightMode,
  rightSlot,
}) => {
  const textTitle = isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]";
  const textSub = isLightMode ? "text-[#50586A]" : "text-[#9CA3B4]";

  return (
    <div className="flex items-center justify-between gap-3">
      <div className="flex items-center gap-3 min-w-0">
        <TactileIconWell isLightMode={isLightMode} tone={tone} size="md">
          {icon}
        </TactileIconWell>
        <div className="flex flex-col min-w-0">
          <span className={`text-[13.5px] font-semibold leading-snug ${textTitle}`}>
            {title}
          </span>
          <span className={`text-[11.5px] leading-snug ${textSub}`}>
            {subtitle}
          </span>
        </div>
      </div>
      {rightSlot}
    </div>
  );
};

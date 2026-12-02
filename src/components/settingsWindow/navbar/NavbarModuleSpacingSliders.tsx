import React from "react";
import { NavbarConfig } from "../../../types/navbar";

interface NavbarModuleSpacingSlidersProps {
  config: NavbarConfig;
  onChange: (patch: Partial<NavbarConfig>) => void;
  subCardBg: string;
  textTitle: string;
  isLightMode: boolean;
  isId: boolean;
}

export const NavbarModuleSpacingSliders: React.FC<
  NavbarModuleSpacingSlidersProps
> = ({ config, onChange, subCardBg, textTitle, isLightMode, isId }) => {
  const moduleGap = Math.max(0, Math.min(24, Math.round(config.moduleGap ?? 4)));
  const moduleAppsGap = Math.max(
    0,
    Math.min(32, Math.round(config.moduleAppsGap ?? 8))
  );

  const trackCls = isLightMode ? "bg-black/10" : "bg-white/10";
  const valueCls = isLightMode ? "text-blue-600" : "text-blue-400";

  return (
    <>
      <div
        className={`flex flex-col justify-between gap-2.5 p-3 rounded-[12px] border ${subCardBg}`}
      >
        <div className="flex justify-between items-center text-[11.5px]">
          <span className={`font-medium ${textTitle}`}>
            {isId ? "Jarak Antar Modul" : "Module Spacing"}
          </span>
          <span className={`font-semibold tabular-nums ${valueCls}`}>
            {moduleGap}px
          </span>
        </div>
        <input
          type="range"
          min={0}
          max={24}
          value={moduleGap}
          onChange={(e) => onChange({ moduleGap: Number(e.target.value) })}
          aria-label={isId ? "Jarak Antar Modul" : "Module Spacing"}
          className={`w-full h-1.5 rounded-full appearance-none cursor-pointer accent-[#0a84ff] ${trackCls}`}
        />
      </div>

      <div
        className={`flex flex-col justify-between gap-2.5 p-3 rounded-[12px] border ${subCardBg}`}
      >
        <div className="flex justify-between items-center text-[11.5px]">
          <span className={`font-medium ${textTitle}`}>
            {isId ? "Jarak Modul ke Apps" : "Module-to-Apps Spacing"}
          </span>
          <span className={`font-semibold tabular-nums ${valueCls}`}>
            {moduleAppsGap}px
          </span>
        </div>
        <input
          type="range"
          min={0}
          max={32}
          value={moduleAppsGap}
          onChange={(e) => onChange({ moduleAppsGap: Number(e.target.value) })}
          aria-label={isId ? "Jarak Modul ke Apps" : "Module-to-Apps Spacing"}
          className={`w-full h-1.5 rounded-full appearance-none cursor-pointer accent-[#0a84ff] ${trackCls}`}
        />
      </div>
    </>
  );
};

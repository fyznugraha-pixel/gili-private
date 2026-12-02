import React from "react";
import { NavbarConfig, NavbarPosition } from "../../../types/navbar";
import { ArrowDown, ArrowUp, ArrowLeft, ArrowRight } from "lucide-react";
import { MonitorSelector } from "../../ui/settings/MonitorSelector";
import { Language } from "../../../services/i18n";
import { TactileScreenEdgeIcon } from "../SettingsTactileIcons";
import { NavbarCardHeader } from "./NavbarCardHeader";

interface NavbarPositionCardProps {
  config: NavbarConfig;
  onChange: (patch: Partial<NavbarConfig>) => void;
  isLightMode?: boolean;
  optLanguage?: Language;
}

export const NavbarPositionCard: React.FC<NavbarPositionCardProps> = ({
  config,
  onChange,
  isLightMode = false,
  optLanguage = "id",
}) => {
  const isId = optLanguage === "id";
  const cardBg = isLightMode
    ? "bg-white border-black/[0.09] shadow-[0_1px_2px_rgba(15,23,42,0.04)]"
    : "bg-[#171921] border-white/[0.08] shadow-[inset_0_1px_0_rgba(255,255,255,0.04)]";
  const textTitle = isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]";

  const positions: { id: NavbarPosition; label: string; icon: React.ReactNode }[] = [
    { id: "bottom", label: isId ? "Bawah" : "Bottom", icon: <ArrowDown size={14} aria-hidden="true" /> },
    { id: "top", label: isId ? "Atas" : "Top", icon: <ArrowUp size={14} aria-hidden="true" /> },
    { id: "left", label: isId ? "Kiri" : "Left", icon: <ArrowLeft size={14} aria-hidden="true" /> },
    { id: "right", label: isId ? "Kanan" : "Right", icon: <ArrowRight size={14} aria-hidden="true" /> },
  ];

  return (
    <div className={`flex flex-col gap-4 p-5 rounded-[16px] border ${cardBg}`}>
      <NavbarCardHeader
        icon={<TactileScreenEdgeIcon size={17} />}
        tone="teal"
        title={isId ? "Posisi Dock di Layar" : "Dock Screen Position"}
        subtitle={
          isId
            ? "Pilih sisi layar tempat taskbar nangkring"
            : "Choose which edge of the screen the taskbar sits on"
        }
        isLightMode={isLightMode}
      />

      {/* Position Selector */}
      <div className="flex flex-col gap-1.5">
        <label className={`text-[11.5px] font-medium ${textTitle}`}>
          {isId ? "Tepi Layar" : "Screen Edge"}
        </label>
        <div className="grid grid-cols-4 gap-2">
          {positions.map((pos) => {
            const isSelected = config.position === pos.id;
            return (
              <button
                key={pos.id}
                type="button"
                aria-pressed={isSelected}
                onClick={() => onChange({ position: pos.id })}
                style={{
                  backgroundColor: isSelected ? config.accent : undefined,
                  borderColor: isSelected ? config.accent : undefined,
                }}
                className={`flex items-center justify-center gap-1.5 py-2 px-3 rounded-[10px] border text-[11.5px] font-medium transition-colors active:scale-[0.98] cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                  isSelected
                    ? "text-white light-preserve-white shadow-[inset_0_1px_0_rgba(255,255,255,0.22)]"
                    : isLightMode
                    ? "bg-[#F4F5F8] border-black/[0.08] hover:bg-[#E8EBF1] text-[#2B3140]"
                    : "bg-[#12141A] border-white/[0.08] hover:bg-[#1E212B] text-[#D4D8E2]"
                }`}
              >
                {pos.icon}
                <span>{pos.label}</span>
              </button>
            );
          })}
        </div>
      </div>

      {/* Monitor Selector */}
      <div
        className={`pt-2 border-t ${
          isLightMode ? "border-black/[0.07]" : "border-white/[0.06]"
        }`}
      >
        <MonitorSelector
          value={config.monitorId || "primary"}
          onChange={(monitorId) => onChange({ monitorId })}
          isLightMode={isLightMode}
          optLanguage={optLanguage}
        />
      </div>
    </div>
  );
};


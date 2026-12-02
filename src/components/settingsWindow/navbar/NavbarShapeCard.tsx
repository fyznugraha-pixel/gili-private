import React from "react";
import { NavbarConfig, NavbarFullWidthAlign, NavbarIconSpacing } from "../../../types/navbar";
import {
  AlignCenterHorizontal,
  AlignCenterVertical,
  AlignEndHorizontal,
  AlignEndVertical,
  AlignStartHorizontal,
  AlignStartVertical,
  Layers,
  Maximize2,
  PanelBottom,
  Lock,
} from "lucide-react";
import { hexToRgba } from "../../../services/navbarConfigService";
import { Language } from "../../../services/i18n";
import { TactileIconWell, TactileTaskbarIcon } from "../SettingsTactileIcons";
import { NavbarModuleSpacingSliders } from "./NavbarModuleSpacingSliders";

interface NavbarShapeCardProps {
  config: NavbarConfig;
  onChange: (patch: Partial<NavbarConfig>) => void;
  isProLocked?: boolean;
  onRequirePro?: () => void;
  isLightMode?: boolean;
  optLanguage?: Language;
}

export const NavbarShapeCard: React.FC<NavbarShapeCardProps> = ({
  config,
  onChange,
  isProLocked = false,
  onRequirePro,
  isLightMode = false,
  optLanguage = "id",
}) => {
  const isId = optLanguage === "id";
  const isAnchored = config.shape === "anchored";
  const isFloating = config.shape === "floating";
  const isFullWidth = config.shape === "fullWidth";
  const isEdgeFlush = isAnchored || isFullWidth;
  const isVerticalEdge = config.position === "left" || config.position === "right";
  const fullWidthAlign: NavbarFullWidthAlign =
    config.fullWidthAlign === "left" || config.fullWidthAlign === "right"
      ? config.fullWidthAlign
      : "center";
  const fwSvgStartX =
    fullWidthAlign === "left" ? 8 : fullWidthAlign === "right" ? 72 : 50;
  const effectiveEnabled = !isProLocked && config.enabled;

  const cardBg = isLightMode
    ? "bg-white border-black/[0.09] shadow-[0_1px_2px_rgba(15,23,42,0.04)]"
    : "bg-[#171921] border-white/[0.08] shadow-[inset_0_1px_0_rgba(255,255,255,0.04)]";
  const subCardBg = isLightMode
    ? "bg-[#F4F5F8] border-black/[0.07]"
    : "bg-[#12141A] border-white/[0.07]";
  const textTitle = isLightMode ? "text-[#14171F]" : "text-[#F3F4F8]";
  const textSub = isLightMode ? "text-[#50586A]" : "text-[#9CA3B4]";
  const dockThickness = Math.max(36, Math.min(64, config.taskbarHeight ?? 48));
  const maxAppIconPx = Math.max(28, dockThickness - 6);
  const actualIconSize = Math.max(24, Math.min(maxAppIconPx, Math.round(config.iconSize)));

  return (
    <div className={`flex flex-col gap-4 p-5 rounded-[16px] border ${cardBg}`}>
      {/* 1. Master Enable Toggle */}
      <div
        className={`flex items-center justify-between pb-3.5 border-b ${
          isLightMode ? "border-black/[0.08]" : "border-white/[0.07]"
        }`}
      >
        <div className="flex items-center gap-3">
          <TactileIconWell
            isLightMode={isLightMode}
            isActive={effectiveEnabled}
            tone="cobalt"
            size="md"
          >
            <TactileTaskbarIcon size={17} />
          </TactileIconWell>
          <div className="flex flex-col">
            <div className="flex items-center gap-2">
              <span className={`text-[13px] font-semibold ${textTitle}`}>
                {isId ? "Aktifkan Taskbar Gili" : "Enable Gili Taskbar"}
              </span>
              {isProLocked && (
                <span
                  className={`inline-flex items-center gap-1 px-1.5 py-0.5 rounded-[6px] text-[10px] font-bold tracking-wide border ${
                    isLightMode
                      ? "bg-[#eff6ff] text-[#1d4ed8] border-blue-600/25"
                      : "bg-[#0a84ff]/15 text-[#93c5fd] border-[#60a5fa]/30"
                  }`}
                >
                  <Lock size={9} strokeWidth={2.5} aria-hidden="true" />
                  <span>PRO</span>
                </span>
              )}
            </div>
            <span className={`text-[11px] ${textSub}`}>
              {isProLocked
                ? isId
                  ? "Aktifkan lisensi Gili Pro di Microsoft Store untuk menjalankan dock"
                  : "Activate Gili Pro license from Microsoft Store to run the live dock"
                : isId
                ? "Nyalain dock melayang biar navigasi app makin sat-set & estetik"
                : "Turn on floating dock for smooth app navigation & status"}
            </span>
          </div>
        </div>
        <button
          type="button"
          onClick={() => {
            if (isProLocked) {
              onRequirePro?.();
              return;
            }
            onChange({ enabled: !config.enabled });
          }}
          aria-pressed={effectiveEnabled}
          aria-label={
            isProLocked
              ? isId
                ? "Beli Gili Pro untuk mengaktifkan Taskbar"
                : "Buy Gili Pro to enable Taskbar"
              : isId
              ? "Aktifkan Taskbar"
              : "Toggle Taskbar"
          }
          style={{
            backgroundColor: effectiveEnabled ? config.accent : undefined,
          }}
          className={`relative w-11 h-6 rounded-full transition-colors cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#60a5fa] ${
            effectiveEnabled ? "" : isLightMode ? "bg-black/20" : "bg-white/20"
          }`}
        >
          <span
            className={`absolute top-0.5 left-0.5 w-5 h-5 rounded-full bg-white shadow-md transition-transform ${
              effectiveEnabled ? "translate-x-5" : "translate-x-0"
            }`}
          />
        </button>
      </div>

      {/* 2. Shape Selection (Anchored vs Floating vs Full Width) */}
      <div className="flex flex-col gap-2">
        <label className={`text-[12px] font-semibold ${textTitle}`}>
          {isId ? "Bentuk Bingkai (Shape)" : "Dock Shape"}
        </label>
        <div className="grid grid-cols-1 sm:grid-cols-3 gap-3">
          {/* Anchored Button */}
          <button
            type="button"
            aria-pressed={isAnchored}
            onClick={() => onChange({ shape: "anchored" })}
            style={
              isAnchored
                ? {
                    backgroundColor: hexToRgba(config.accent, 0.12),
                    borderColor: config.accent,
                    color: config.accent,
                  }
                : undefined
            }
            className={`flex flex-col p-3 rounded-[14px] border text-left transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#60a5fa] ${
              isAnchored
                ? "shadow-sm"
                : isLightMode
                ? "bg-black/[0.03] border-black/[0.06] hover:bg-black/[0.06] text-neutral-700"
                : "bg-white/[0.04] border-white/[0.06] hover:bg-white/[0.08] text-zinc-300"
            }`}
          >
            {/* SVG Visual Miniature Preview of Anchored */}
            <div className="w-full h-16 rounded-[9px] bg-[#0c0c11] border border-white/10 mb-2.5 overflow-hidden relative flex items-end justify-center select-none pointer-events-none">
              <svg width="100%" height="100%" viewBox="0 0 140 48" fill="none" className="w-full h-full">
                <line x1="0" y1="12" x2="140" y2="12" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="24" x2="140" y2="24" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="36" x2="140" y2="36" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="47.5" x2="140" y2="47.5" stroke={isAnchored ? "#3b82f6" : "rgba(255,255,255,0.2)"} strokeWidth="1" />
                <path d="M 33 48 Q 41 48 41 38 L 41 48 Z" fill="#1b1b22" />
                <path d="M 99 38 Q 99 48 107 48 L 99 48 Z" fill="#1b1b22" />
                <path
                  d="M 41 48 L 41 33 Q 41 27 47 27 L 93 27 Q 99 27 99 33 L 99 48 Z"
                  fill="#1b1b22"
                  stroke={isAnchored ? "#3b82f6" : "rgba(255,255,255,0.18)"}
                  strokeWidth="0.8"
                />
                <rect x="46" y="32" width="6.5" height="6.5" rx="2" fill="#fff" fillOpacity="0.9" />
                <rect x="56" y="32" width="6.5" height="6.5" rx="2" fill="#3b82f6" fillOpacity="0.8" />
                <rect x="66" y="32" width="6.5" height="6.5" rx="2" fill="#fff" fillOpacity="0.8" />
                <line x1="67.5" y1="41" x2="70.5" y2="41" stroke="#3882F6" strokeWidth="1.5" strokeLinecap="round" />
                <rect x="76" y="32" width="6.5" height="6.5" rx="2" fill="#fff" fillOpacity="0.5" />
                <rect x="86" y="33" width="7" height="4.5" rx="1.5" fill="#fff" fillOpacity="0.6" />
              </svg>
            </div>

            <div className="flex items-center gap-2 mb-1">
              <Layers size={15} />
              <span className="text-[12.5px] font-semibold">
                {isId ? "Nempel (Anchored)" : "Anchored"}
              </span>
            </div>
            <span
              className={`text-[10.5px] leading-relaxed ${
                isAnchored
                  ? isLightMode
                    ? "text-blue-700"
                    : "text-blue-400"
                  : textSub
              }`}
            >
              {isId
                ? "Nempel rapi di tepi layar dengan lekukan sayap halus"
                : "Hugs the screen edge with smooth concave wings"}
            </span>
          </button>

          {/* Floating Button */}
          <button
            type="button"
            aria-pressed={isFloating}
            onClick={() => onChange({ shape: "floating" })}
            style={
              isFloating
                ? {
                    backgroundColor: hexToRgba(config.accent, 0.12),
                    borderColor: config.accent,
                    color: config.accent,
                  }
                : undefined
            }
            className={`flex flex-col p-3 rounded-[14px] border text-left transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#60a5fa] ${
              isFloating
                ? "shadow-sm"
                : isLightMode
                ? "bg-black/[0.03] border-black/[0.06] hover:bg-black/[0.06] text-neutral-700"
                : "bg-white/[0.04] border-white/[0.06] hover:bg-white/[0.08] text-zinc-300"
            }`}
          >
            {/* SVG Visual Miniature Preview of Floating */}
            <div className="w-full h-16 rounded-[9px] bg-[#0c0c11] border border-white/10 mb-2.5 overflow-hidden relative flex items-end justify-center select-none pointer-events-none">
              <svg width="100%" height="100%" viewBox="0 0 140 48" fill="none" className="w-full h-full">
                <line x1="0" y1="12" x2="140" y2="12" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="24" x2="140" y2="24" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="36" x2="140" y2="36" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="47.5" x2="140" y2="47.5" stroke={isFloating ? "#3b82f6" : "rgba(255,255,255,0.2)"} strokeWidth="1" />
                <rect x="36" y="32" width="68" height="10" rx="5" fill="#000" fillOpacity="0.5" />
                <rect
                  x="36"
                  y="23"
                  width="68"
                  height="17"
                  rx="8.5"
                  fill="#1b1b22"
                  stroke={isFloating ? "#3b82f6" : "rgba(255,255,255,0.22)"}
                  strokeWidth="0.9"
                />
                <rect x="42" y="28" width="6.5" height="6.5" rx="2" fill="#fff" fillOpacity="0.9" />
                <rect x="52" y="28" width="6.5" height="6.5" rx="2" fill="#3b82f6" fillOpacity="0.8" />
                <rect x="62" y="28" width="6.5" height="6.5" rx="2" fill="#fff" fillOpacity="0.8" />
                <line x1="63.5" y1="37" x2="66.5" y2="37" stroke="#3882F6" strokeWidth="1.5" strokeLinecap="round" />
                <rect x="72" y="28" width="6.5" height="6.5" rx="2" fill="#fff" fillOpacity="0.5" />
                <rect x="82" y="29" width="7" height="4.5" rx="1.5" fill="#fff" fillOpacity="0.6" />
              </svg>
            </div>

            <div className="flex items-center gap-2 mb-1">
              <Maximize2 size={15} />
              <span className="text-[12.5px] font-semibold">
                {isId ? "Melayang (Floating)" : "Floating"}
              </span>
            </div>
            <span
              className={`text-[10.5px] leading-relaxed ${
                isFloating
                  ? isLightMode
                    ? "text-blue-700"
                    : "text-blue-400"
                  : textSub
              }`}
            >
              {isId
                ? "Kapsul melayang dengan sudut bulat & jarak tepi bebas"
                : "Floating capsule dock with rounded corners & edge gap"}
            </span>
          </button>

          {/* Full Width Button */}
          <button
            type="button"
            aria-pressed={isFullWidth}
            onClick={() => onChange({ shape: "fullWidth" })}
            style={
              isFullWidth
                ? {
                    backgroundColor: hexToRgba(config.accent, 0.12),
                    borderColor: config.accent,
                    color: config.accent,
                  }
                : undefined
            }
            className={`flex flex-col p-3 rounded-[14px] border text-left transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#60a5fa] ${
              isFullWidth
                ? "shadow-sm"
                : isLightMode
                ? "bg-black/[0.03] border-black/[0.06] hover:bg-black/[0.06] text-neutral-700"
                : "bg-white/[0.04] border-white/[0.06] hover:bg-white/[0.08] text-zinc-300"
            }`}
          >
            {/* SVG Visual Miniature Preview of Full-Width Windows-style Taskbar */}
            <div className="w-full h-16 rounded-[9px] bg-[#0c0c11] border border-white/10 mb-2.5 overflow-hidden relative flex items-end justify-center select-none pointer-events-none">
              <svg width="100%" height="100%" viewBox="0 0 140 48" fill="none" className="w-full h-full">
                <line x1="0" y1="12" x2="140" y2="12" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                <line x1="0" y1="24" x2="140" y2="24" stroke="rgba(255,255,255,0.03)" strokeDasharray="3 3" />
                {/* Full-Width Edge-to-Edge Bar Body */}
                <rect x="0" y="30" width="140" height="18" fill="#1b1b22" />
                <line
                  x1="0"
                  y1="30"
                  x2="140"
                  y2="30"
                  stroke={isFullWidth ? "#3b82f6" : "rgba(255,255,255,0.22)"}
                  strokeWidth="1"
                />
                {/* Left, Center, or Right App Cluster matching selected alignment */}
                <rect x={fwSvgStartX} y="35.5" width="6.5" height="6.5" rx="1.8" fill="#3b82f6" fillOpacity="0.95" />
                <rect x={fwSvgStartX + 10} y="35.5" width="6.5" height="6.5" rx="1.8" fill="#fff" fillOpacity="0.9" />
                <rect x={fwSvgStartX + 20} y="35.5" width="6.5" height="6.5" rx="1.8" fill="#fff" fillOpacity="0.8" />
                <line
                  x1={fwSvgStartX + 21.5}
                  y1="44.2"
                  x2={fwSvgStartX + 24.5}
                  y2="44.2"
                  stroke="#3882F6"
                  strokeWidth="1.4"
                  strokeLinecap="round"
                />
                <rect x={fwSvgStartX + 30} y="35.5" width="6.5" height="6.5" rx="1.8" fill="#fff" fillOpacity="0.55" />
                {/* Far-right System Tray + Clock */}
                <circle cx="116" cy="39" r="1.6" fill="#fff" fillOpacity="0.55" />
                <circle cx="121" cy="39" r="1.6" fill="#fff" fillOpacity="0.55" />
                <rect x="126" y="36.5" width="9" height="4.8" rx="1.2" fill="#fff" fillOpacity="0.7" />
              </svg>
            </div>

            <div className="flex items-center gap-2 mb-1">
              <PanelBottom size={15} />
              <span className="text-[12.5px] font-semibold">
                {isId ? "Penuh (Full Width)" : "Full Width"}
              </span>
            </div>
            <span
              className={`text-[10.5px] leading-relaxed ${
                isFullWidth
                  ? isLightMode
                    ? "text-blue-700"
                    : "text-blue-400"
                  : textSub
              }`}
            >
              {isId
                ? "Membentang penuh ujung-ke-ujung seperti taskbar Windows asli"
                : "Spans edge-to-edge across the screen like native Windows"}
            </span>
          </button>
        </div>

        {/* Full-Width Alignment Control (Left / Center / Right) */}
        {isFullWidth && (
          <div className={`flex flex-wrap items-center justify-between gap-3 p-3 mt-1 rounded-[12px] border ${subCardBg}`}>
            <div className="flex flex-col min-w-0">
              <span className={`text-[11.5px] font-medium ${textTitle}`}>
                {isId ? "Posisi Isi Taskbar" : "Taskbar Content Alignment"}
              </span>
              <span className={`text-[10.5px] ${textSub}`}>
                {fullWidthAlign === "center"
                  ? isVerticalEdge
                    ? isId
                      ? "Ikon di tengah seperti Windows 11, tray tetap di bawah. Bisa atur posisi per modul di Susunan Modul"
                      : "Apps centered like Windows 11 with tray at the bottom. Customize per module in Modules & Order"
                    : isId
                    ? "Start & aplikasi di tengah seperti Windows 11, tray tetap di kanan. Bisa atur zona tiap modul di Susunan Modul"
                    : "Start & apps centered like Windows 11 with tray on the right. Customize per module in Modules & Order"
                  : isVerticalEdge
                  ? isId
                    ? "System tray & jam tetap di ujung bawah"
                    : "System tray & clock stay anchored at the bottom edge"
                  : isId
                  ? "System tray & jam tetap di ujung kanan"
                  : "System tray & clock stay anchored at the far right edge"}
              </span>
            </div>
            <div
              className={`flex items-center p-0.5 rounded-[9px] border shrink-0 ${
                isLightMode
                  ? "bg-black/[0.04] border-black/[0.06]"
                  : "bg-white/[0.05] border-white/[0.06]"
              }`}
            >
              {(["left", "center", "right"] as NavbarFullWidthAlign[]).map((alignOpt) => {
                const active = fullWidthAlign === alignOpt;
                // Lucide names Align* by the axis bar orientation: Vertical = left/center/right, Horizontal = top/middle/bottom.
                const Icon =
                  alignOpt === "left"
                    ? isVerticalEdge
                      ? AlignStartHorizontal
                      : AlignStartVertical
                    : alignOpt === "right"
                    ? isVerticalEdge
                      ? AlignEndHorizontal
                      : AlignEndVertical
                    : isVerticalEdge
                    ? AlignCenterHorizontal
                    : AlignCenterVertical;
                const label =
                  alignOpt === "left"
                    ? isVerticalEdge
                      ? isId
                        ? "Atas"
                        : "Top"
                      : isId
                      ? "Kiri"
                      : "Left"
                    : alignOpt === "right"
                    ? isVerticalEdge
                      ? isId
                        ? "Bawah"
                        : "Bottom"
                      : isId
                      ? "Kanan"
                      : "Right"
                    : isId
                    ? "Tengah"
                    : "Center";
                return (
                  <button
                    key={alignOpt}
                    type="button"
                    aria-pressed={active}
                    onClick={() => {
                      if (active) return;
                      onChange({
                        fullWidthAlign: alignOpt,
                        modules: config.modules.map(({ fwZone: _drop, ...rest }) => rest),
                      });
                    }}
                    className={`px-3 py-1 rounded-[7px] text-[11px] font-medium inline-flex items-center gap-1.5 transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#60a5fa] ${
                      active
                        ? "bg-[#0a84ff] text-white shadow-sm"
                        : isLightMode
                        ? "text-neutral-600 hover:text-neutral-900"
                        : "text-zinc-400 hover:text-white"
                    }`}
                  >
                    <Icon size={12} aria-hidden="true" />
                    <span>{label}</span>
                  </button>
                );
              })}
            </div>
          </div>
        )}
      </div>

      {/* 3. Sliders: Radius, Distance, Icon Size & Spacing */}
      <div className="grid grid-cols-1 sm:grid-cols-2 gap-3 pt-1">
        {/* Corner Radius (Disabled in Full Width since bar sits flush edge-to-edge) */}
        <div
          className={`flex flex-col justify-between gap-2.5 p-3 rounded-[12px] border transition-opacity ${subCardBg} ${
            isFullWidth ? "opacity-45" : ""
          }`}
        >
          <div className="flex justify-between items-center text-[11.5px]">
            <span className={`font-medium ${textTitle}`}>
              {isId ? "Radius Sudut" : "Corner Radius"}
            </span>
            <span
              className={`font-semibold tabular-nums ${
                isLightMode ? "text-blue-600" : "text-blue-400"
              }`}
            >
              {isFullWidth ? "0px" : `${config.cornerRadius}px`}
            </span>
          </div>
          <input
            type="range"
            min={0}
            max={24}
            disabled={isFullWidth}
            value={isFullWidth ? 0 : config.cornerRadius}
            onChange={(e) => onChange({ cornerRadius: Number(e.target.value) })}
            aria-label={isId ? "Radius Sudut" : "Corner Radius"}
            className={`w-full h-1.5 rounded-full appearance-none accent-[#0a84ff] cursor-pointer disabled:cursor-not-allowed ${
              isLightMode ? "bg-black/10" : "bg-white/10"
            }`}
          />
        </div>

        {/* Distance from bottom (Disabled if anchored or fullWidth) */}
        <div
          className={`flex flex-col justify-between gap-2.5 p-3 rounded-[12px] border transition-opacity ${subCardBg} ${
            isEdgeFlush ? "opacity-45" : ""
          }`}
        >
          <div className="flex justify-between items-center text-[11.5px]">
            <span className={`font-medium ${textTitle}`}>
              {isId ? "Jarak dari Tepi Layar" : "Distance from Edge"}
            </span>
            <span
              className={`font-semibold tabular-nums ${
                isLightMode ? "text-blue-600" : "text-blue-400"
              }`}
            >
              {isEdgeFlush ? "0px" : `${config.distanceFromEdge}px`}
            </span>
          </div>
          <input
            type="range"
            min={0}
            max={32}
            disabled={isEdgeFlush}
            value={isEdgeFlush ? 0 : config.distanceFromEdge}
            onChange={(e) => onChange({ distanceFromEdge: Number(e.target.value) })}
            aria-label={isId ? "Jarak dari Tepi Layar" : "Distance from Edge"}
            className={`w-full h-1.5 rounded-full appearance-none accent-[#0a84ff] cursor-pointer disabled:cursor-not-allowed ${
              isLightMode ? "bg-black/10" : "bg-white/10"
            }`}
          />
        </div>

        {/* Taskbar Height */}
        <div className={`flex flex-col justify-between gap-2.5 p-3 rounded-[12px] border ${subCardBg}`}>
          <div className="flex justify-between items-center text-[11.5px]">
            <span className={`font-medium ${textTitle}`}>
              {isId ? "Tinggi Taskbar" : "Taskbar Height"}
            </span>
            <span
              className={`font-semibold tabular-nums ${
                isLightMode ? "text-blue-600" : "text-blue-400"
              }`}
            >
              {dockThickness}px
            </span>
          </div>
          <input
            type="range"
            min={36}
            max={64}
            value={dockThickness}
            onChange={(e) => {
              const nextHeight = Number(e.target.value);
              const nextMaxIcon = Math.max(28, nextHeight - 6);
              const patch: Partial<NavbarConfig> = { taskbarHeight: nextHeight };
              // Keep app icons synced at full taskbar height when already maxed, and never above bar limit
              if (config.iconSize >= maxAppIconPx || config.iconSize > nextMaxIcon) {
                patch.iconSize = nextMaxIcon;
              }
              onChange(patch);
            }}
            aria-label={isId ? "Tinggi Taskbar" : "Taskbar Height"}
            className={`w-full h-1.5 rounded-full appearance-none cursor-pointer accent-[#0a84ff] ${
              isLightMode ? "bg-black/10" : "bg-white/10"
            }`}
          />
        </div>

        {/* App Icon Size */}
        <div className={`flex flex-col justify-between gap-2.5 p-3 rounded-[12px] border ${subCardBg}`}>
          <div className="flex justify-between items-center text-[11.5px]">
            <span className={`font-medium ${textTitle}`}>
              {isId ? "Ukuran Ikon Aplikasi" : "App Icon Size"}
            </span>
            <span
              className={`font-semibold tabular-nums ${
                isLightMode ? "text-blue-600" : "text-blue-400"
              }`}
            >
              {actualIconSize}px
            </span>
          </div>
          <input
            type="range"
            min={24}
            max={maxAppIconPx}
            value={actualIconSize}
            onChange={(e) => onChange({ iconSize: Number(e.target.value) })}
            aria-label={isId ? "Ukuran Ikon Aplikasi" : "App Icon Size"}
            className={`w-full h-1.5 rounded-full appearance-none cursor-pointer accent-[#0a84ff] ${
              isLightMode ? "bg-black/10" : "bg-white/10"
            }`}
          />
        </div>

        {/* Icon Spacing Segmented Control */}
        <div className={`sm:col-span-2 flex flex-col justify-between gap-2 p-3 rounded-[12px] border ${subCardBg}`}>
          <span className={`text-[11.5px] font-medium ${textTitle}`}>
            {isId ? "Jarak Antar Ikon" : "Icon Spacing"}
          </span>
          <div
            className={`flex items-center p-0.5 rounded-[9px] border ${
              isLightMode
                ? "bg-black/[0.04] border-black/[0.06]"
                : "bg-white/[0.05] border-white/[0.06]"
            }`}
          >
            {(["tight", "normal", "roomy"] as NavbarIconSpacing[]).map((spacing) => {
              const label =
                spacing === "tight"
                  ? (isId ? "Rapat" : "Tight")
                  : spacing === "normal"
                  ? "Normal"
                  : (isId ? "Lega" : "Roomy");
              const isSelected = config.iconSpacing === spacing;
              return (
                <button
                  key={spacing}
                  type="button"
                  onClick={() => onChange({ iconSpacing: spacing })}
                  className={`flex-1 py-1 rounded-[7px] text-[11px] font-medium transition-all cursor-pointer ${
                    isSelected
                      ? "bg-[#0a84ff] text-white shadow-sm"
                      : isLightMode
                      ? "text-neutral-600 hover:text-neutral-900"
                      : "text-zinc-400 hover:text-white"
                  }`}
                >
                  {label}
                </button>
              );
            })}
          </div>
        </div>

        <NavbarModuleSpacingSliders
          config={config}
          onChange={onChange}
          subCardBg={subCardBg}
          textTitle={textTitle}
          isLightMode={isLightMode}
          isId={isId}
        />
      </div>
    </div>
  );
};

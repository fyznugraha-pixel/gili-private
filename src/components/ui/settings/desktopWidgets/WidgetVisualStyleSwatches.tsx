import React from "react";
import type { WidgetVisualStyle } from "../../../../services/desktopWidgetsService";

export const ThemeMiniSwatch: React.FC<{ themeId: WidgetVisualStyle }> = ({ themeId }) => {
  switch (themeId) {
    case "cartoon":
      return (
        <div
          className="relative w-full h-[46px] rounded-[11px] bg-[#FFE66D] border-[2px] border-[#141418] px-2.5 py-1.5 flex flex-col justify-between"
          style={{ boxShadow: "3px 3px 0 #141418" }}
        >
          <div className="flex items-center gap-1">
            <span className="h-[3px] w-6 rounded-full bg-white/75" />
            <span className="h-[3px] w-[3px] rounded-full bg-white/75" />
          </div>
          <div className="flex items-center justify-between">
            <span className="text-[12px] font-extrabold leading-none text-[#141418]">22:15</span>
            <span className="h-2 w-7 rounded-full bg-[#2563EB] border border-[#141418]" />
          </div>
        </div>
      );

    case "comic":
      return (
        <div
          className="relative w-full h-[46px] rounded-[4px] bg-[#FFF7E0] border-[2px] border-[#101014] px-2.5 py-1.5 flex flex-col justify-between overflow-hidden"
          style={{
            boxShadow: "3px 3px 0 #101014",
            backgroundImage: "radial-gradient(rgba(225,29,72,0.26) 1px, transparent 1px)",
            backgroundSize: "5px 5px",
            backgroundPosition: "bottom right",
          }}
        >
          <div className="absolute inset-[2px] rounded-[2px] border border-[#101014]/25 pointer-events-none" />
          <span className="text-[8px] font-bold uppercase tracking-wider text-[#403B32]">COMIC</span>
          <div className="flex items-center justify-between relative z-10">
            <span className="text-[12px] font-extrabold leading-none text-[#111116]">22:15</span>
            <span className="h-1.5 w-7 bg-[#E11D48] border border-[#101014]" />
          </div>
        </div>
      );

    case "tech":
      return (
        <div className="relative w-full h-[46px]">
          <span className="absolute -left-[1px] -top-[1px] w-2 h-2 border-t-[2px] border-l-[2px] border-[#22D3EE]" />
          <span className="absolute -right-[1px] -top-[1px] w-2 h-2 border-t-[2px] border-r-[2px] border-[#22D3EE]" />
          <span className="absolute -left-[1px] -bottom-[1px] w-2 h-2 border-b-[2px] border-l-[2px] border-[#22D3EE]" />
          <span className="absolute -right-[1px] -bottom-[1px] w-2 h-2 border-b-[2px] border-r-[2px] border-[#22D3EE]" />
          <div
            className="w-full h-full bg-[#0B1220] px-2.5 py-1.5 flex flex-col justify-between"
            style={{
              clipPath:
                "polygon(7px 0, calc(100% - 7px) 0, 100% 7px, 100% calc(100% - 7px), calc(100% - 7px) 100%, 7px 100%, 0 calc(100% - 7px), 0 7px)",
              backgroundImage:
                "linear-gradient(to right, rgba(34,211,238,0.12) 1px, transparent 1px), linear-gradient(to bottom, rgba(34,211,238,0.12) 1px, transparent 1px)",
              backgroundSize: "10px 10px",
              boxShadow: "inset 0 0 0 1px rgba(34,211,238,0.45)",
            }}
          >
            <span className="h-[2px] w-6 bg-[#22D3EE]/80" />
            <div className="flex items-center justify-between font-mono">
              <span className="text-[11.5px] font-bold leading-none text-[#E6F4FF]">22:15</span>
              <span className="h-1.5 w-6 bg-[#22D3EE]" />
            </div>
          </div>
        </div>
      );

    case "retro":
      return (
        <div
          className="w-full h-[46px] bg-[#D4D0C8] px-2 py-1.5 flex flex-col justify-between"
          style={{
            borderTop: "2px solid #FFFFFF",
            borderLeft: "2px solid #FFFFFF",
            borderRight: "2px solid #282828",
            borderBottom: "2px solid #282828",
            boxShadow: "inset 1px 1px 0 #E8E6E0, inset -1px -1px 0 #808080",
          }}
        >
          <span className="h-[3px] w-full bg-[#0A246A]" />
          <div className="flex items-center justify-between font-mono">
            <span className="text-[11.5px] font-bold leading-none text-[#111111]">22:15</span>
            <span className="h-1.5 w-6 bg-[#0A246A]" />
          </div>
        </div>
      );

    case "paper":
      return (
        <div
          className="relative w-full h-[46px] rounded-[7px] bg-[#FAF6EE] border border-[#3A332A]/30 px-2.5 py-1.5 flex flex-col justify-between overflow-hidden"
          style={{
            boxShadow: "2px 2.5px 0 rgba(34,28,20,0.16)",
            backgroundImage: "radial-gradient(rgba(74,66,56,0.22) 0.9px, transparent 0.9px)",
            backgroundSize: "7px 7px",
          }}
        >
          <span className="absolute left-[7px] top-1 bottom-1 w-[1px] bg-[#C2593F]/30" />
          <span className="pl-1 text-[8px] font-serif text-[#6E655A]">Nov 20</span>
          <div className="pl-1 flex items-center justify-between font-serif">
            <span className="text-[12px] font-bold leading-none text-[#221F1A]">22:15</span>
            <span className="h-1.5 w-6 rounded-sm bg-[#C2593F]" />
          </div>
        </div>
      );

    case "pixel":
      return (
        <div
          className="relative w-full h-[46px]"
          style={{ filter: "drop-shadow(2.5px 2.5px 0 #06070C)" }}
        >
          <div
            className="w-full h-full bg-[#1D1B2E] px-2.5 py-1.5 flex flex-col justify-between"
            style={{
              fontFamily: "'Silkscreen', 'Pixelify Sans', Consolas, monospace",
              clipPath:
                "polygon(6px 0, calc(100% - 6px) 0, calc(100% - 6px) 3px, calc(100% - 3px) 3px, calc(100% - 3px) 6px, 100% 6px, 100% calc(100% - 6px), calc(100% - 3px) calc(100% - 6px), calc(100% - 3px) calc(100% - 3px), calc(100% - 6px) calc(100% - 3px), calc(100% - 6px) 100%, 6px 100%, 6px calc(100% - 3px), 3px calc(100% - 3px), 3px calc(100% - 6px), 0 calc(100% - 6px), 0 6px, 3px 6px, 3px 3px, 6px 3px)",
              boxShadow:
                "inset 0 0 0 2px #7870A6, inset 3px 3px 0 2px rgba(255,255,255,0.22), inset -3px -3px 0 2px rgba(9,10,16,0.75)",
            }}
          >
            <div className="flex items-center justify-between">
              <span className="text-[7px] font-bold tracking-wider text-[#A79FCE]">8-BIT</span>
              <span className="w-1.5 h-1.5 bg-[#4ADE80]" />
            </div>
            <div className="flex items-center justify-between">
              <span
                className="text-[10.5px] font-bold leading-none text-[#FFF4D6]"
                style={{ textShadow: "1.5px 1.5px 0 #090A10" }}
              >
                22:15
              </span>
              <span
                className="h-2 w-7 border border-[#090A10]"
                style={{
                  backgroundImage:
                    "repeating-linear-gradient(to right, #4ADE80 0 4px, #090A10 4px 5.5px)",
                }}
              />
            </div>
          </div>
        </div>
      );

    case "sketch":
      return (
        <div
          className="relative w-full h-[46px] rounded-[5px] bg-[#FCFBF7] border-[1.8px] border-[#1E222C] px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            fontFamily: "'Segoe Print', cursive",
            boxShadow: "3px 3px 0 rgba(30,34,44,0.35)",
            backgroundImage:
              "repeating-linear-gradient(to bottom, transparent 0 11px, rgba(37,99,235,0.12) 11px 12px)",
          }}
        >
          <span className="text-[7.5px] font-bold text-[#525866]">Sketch</span>
          <div className="flex items-center justify-between">
            <span className="text-[11px] font-bold leading-none text-[#1E2028]">22:15</span>
            <span className="h-1.5 w-6 rounded-sm bg-[#2563EB] border border-[#1E222C]" />
          </div>
        </div>
      );

    case "crt":
      return (
        <div
          className="relative w-full h-[46px] rounded-[11px] bg-[#07120C] border-[2.5px] border-[#1D2622] px-2.5 py-1.5 flex flex-col justify-between overflow-hidden"
          style={{
            backgroundImage:
              "repeating-linear-gradient(to bottom, rgba(0,0,0,0.30) 0 1px, transparent 1px 3px)",
            boxShadow: "inset 0 0 0 1px rgba(57,255,136,0.55)",
          }}
        >
          <span className="text-[7.5px] font-mono text-[#2AB866]">CRT_01</span>
          <div className="flex items-center justify-between font-mono">
            <span className="text-[11.5px] font-bold leading-none text-[#4AFF91]">22:15</span>
            <span className="h-1.5 w-6 bg-[#39FF88]" />
          </div>
        </div>
      );

    case "blueprint":
      return (
        <div
          className="relative w-full h-[46px] bg-[#0D3B66] border border-[#E8F4FF]/80 px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            backgroundImage:
              "linear-gradient(to right, rgba(232,244,255,0.16) 1px, transparent 1px), linear-gradient(to bottom, rgba(232,244,255,0.16) 1px, transparent 1px)",
            backgroundSize: "9px 9px",
          }}
        >
          <span className="text-[7.5px] font-mono text-[#9ECAF7]">PLAN A-1</span>
          <div className="flex items-center justify-between font-mono">
            <span className="text-[11.5px] font-bold leading-none text-[#F2F8FF]">22:15</span>
            <span className="h-1.5 w-6 bg-[#FACC15]" />
          </div>
        </div>
      );

    case "chalkboard":
      return (
        <div
          className="relative w-full h-[46px] rounded-[6px] bg-[#1D352B] border-[3px] border-[#6E4325] px-2 py-1 flex flex-col justify-between"
          style={{
            fontFamily: "'Segoe Print', cursive",
            boxShadow: "inset 0 0 0 1px #2B180C",
          }}
        >
          <span className="text-[7px] text-[#B8CABF]">CHALK</span>
          <div className="flex items-center justify-between">
            <span className="text-[10.5px] font-bold leading-none text-[#F4F6EE]">22:15</span>
            <span className="h-1.5 w-6 rounded-sm bg-[#FDE047]" />
          </div>
        </div>
      );

    case "newspaper":
      return (
        <div
          className="relative w-full h-[46px] bg-[#F2EDE3] border border-[#141414] px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            boxShadow: "2.5px 2.5px 0 rgba(20,20,20,0.45), inset 0 3px 0 #141414",
          }}
        >
          <span className="text-[7.5px] font-serif font-bold tracking-wider text-[#B91C1C]">
            DAILY
          </span>
          <div className="flex items-center justify-between font-serif">
            <span className="text-[12px] font-bold leading-none text-[#141414]">22:15</span>
            <span className="h-1.5 w-6 bg-[#141414]" />
          </div>
        </div>
      );

    case "clay":
      return (
        <div
          className="w-full h-[46px] rounded-[14px] bg-[#E6EBF2] px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            boxShadow:
              "inset 2px 2px 3px rgba(255,255,255,0.85), inset -2px -2px 4px rgba(148,163,184,0.45), 2px 3px 6px rgba(15,23,42,0.18)",
          }}
        >
          <span className="text-[7.5px] font-semibold text-[#5B6B82]">CLAY</span>
          <div className="flex items-center justify-between">
            <span className="text-[12px] font-bold leading-none text-[#1E293B]">22:15</span>
            <span className="h-2 w-6 rounded-full bg-[#3B82F6]" />
          </div>
        </div>
      );

    case "synthwave":
      return (
        <div
          className="relative w-full h-[46px] rounded-[7px] bg-[#130A26] border border-[#FF2E97] px-2.5 py-1.5 flex flex-col justify-between overflow-hidden"
          style={{
            boxShadow: "0 0 8px rgba(255,46,151,0.45), inset 0 0 0 1px rgba(0,240,255,0.35)",
            backgroundImage:
              "linear-gradient(to bottom, transparent 60%, rgba(255,46,151,0.22) 60%, rgba(0,240,255,0.20) 100%)",
          }}
        >
          <span className="text-[7.5px] font-mono text-[#C4A5F5]">OUTRUN</span>
          <div className="flex items-center justify-between font-mono">
            <span className="text-[11.5px] font-bold leading-none text-[#FFF4FF]">22:15</span>
            <span className="h-1.5 w-6 bg-[#FF2E97]" />
          </div>
        </div>
      );

    case "origami":
      return (
        <div
          className="relative w-full h-[46px]"
          style={{ filter: "drop-shadow(2px 2.5px 1px rgba(15,23,42,0.22))" }}
        >
          <div
            className="w-full h-full bg-[#F8F9FC] px-2.5 py-1.5 flex flex-col justify-between"
            style={{
              clipPath: "polygon(0 0, calc(100% - 11px) 0, 100% 11px, 100% 100%, 0 100%)",
              backgroundImage:
                "linear-gradient(150deg, transparent 52%, rgba(15,23,42,0.07) 52%)",
              boxShadow: "inset 0 0 0 1px rgba(148,163,184,0.45)",
            }}
          >
            <span className="text-[7.5px] font-semibold text-[#5B667A]">FOLD</span>
            <div className="flex items-center justify-between">
              <span className="text-[12px] font-bold leading-none text-[#1B2230]">22:15</span>
              <span className="h-1.5 w-6 bg-[#EF4444]" />
            </div>
          </div>
        </div>
      );

    case "stained_glass":
      return (
        <div
          className="w-full h-[46px] bg-[#172544] px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            clipPath:
              "polygon(6px 0, calc(100% - 6px) 0, 100% 6px, 100% calc(100% - 6px), calc(100% - 6px) 100%, 6px 100%, 0 calc(100% - 6px), 0 6px)",
            backgroundImage:
              "linear-gradient(135deg, rgba(255,255,255,0.14) 0 28%, transparent 28% 72%, rgba(245,158,11,0.28) 72%)",
            boxShadow: "inset 0 0 0 2.5px #090C14, inset 0 0 0 3.5px rgba(245,158,11,0.6)",
          }}
        >
          <span className="text-[7.5px] font-serif text-[#B8CCE8]">VITRAIL</span>
          <div className="flex items-center justify-between font-serif">
            <span className="text-[12px] font-bold leading-none text-[#F8FAFF]">22:15</span>
            <span className="h-1.5 w-6 bg-[#F59E0B]" />
          </div>
        </div>
      );

    case "woodcraft":
      return (
        <div
          className="w-full h-[46px] rounded-[7px] bg-[#2F1F15] border-[2px] border-[#170E09] px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            backgroundImage:
              "repeating-linear-gradient(to bottom, rgba(0,0,0,0.14) 0 2px, transparent 2px 7px)",
            boxShadow: "inset 0 0 0 1px rgba(229,169,60,0.35)",
          }}
        >
          <span className="text-[7.5px] font-serif text-[#CEB89C]">WOOD</span>
          <div className="flex items-center justify-between font-serif">
            <span className="text-[12px] font-bold leading-none text-[#FAF0E1]">22:15</span>
            <span className="h-1.5 w-6 rounded-sm bg-[#E5A93C]" />
          </div>
        </div>
      );

    case "cassette":
      return (
        <div
          className="w-full h-[46px] rounded-[7px] bg-[#23232A] border-[2px] border-[#0B0B10] px-2.5 py-1.5 flex flex-col justify-between"
          style={{
            boxShadow: "inset 0 3px 0 #F97316, inset 0 5px 0 #FBBF24",
          }}
        >
          <span className="pt-0.5 text-[7px] font-mono text-[#ACA79B]">C-90</span>
          <div className="flex items-center justify-between font-mono">
            <span className="text-[11.5px] font-bold leading-none text-[#F7F4EB]">22:15</span>
            <span className="h-1.5 w-6 bg-[#F97316]" />
          </div>
        </div>
      );

    case "modern":
    default:
      return (
        <div
          className="w-full h-[46px] rounded-[12px] px-2.5 py-1.5 flex flex-col justify-between border border-white/25"
          style={{
            background: "linear-gradient(180deg, rgba(36,41,54,0.86) 0%, rgba(20,23,31,0.92) 100%)",
            boxShadow: "inset 0 1px 0 rgba(255,255,255,0.24)",
          }}
        >
          <span className="text-[8px] font-semibold text-white/60">MODERN</span>
          <div className="flex items-center justify-between">
            <span className="text-[12px] font-bold leading-none text-white">22:15</span>
            <span className="h-1.5 w-6 rounded-full bg-white/85" />
          </div>
        </div>
      );
  }
};

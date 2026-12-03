import React from "react";
import {
  BookOpen,
  Camera,
  Check,
  Droplet,
  FileText,
  Flame,
  FolderDown,
  Plus,
} from "lucide-react";
import type { IosFancyModuleKey } from "./iosFancyTheme";
import type { IosFancyPreviewCopy } from "./iosFancyPreviewData";
import type { IosFancyBottomProgress } from "./IosFancyCard";
import {
  IosCalendarDotMatrix,
  IosLiquidWave,
  IosMultiBarChart,
  IosProgressRing,
  IosSegmentedStorageRing,
  IosViewfinderCorners,
} from "./iosFancyVisuals";

export interface PreviewVisualParts {
  backdrop?: React.ReactNode;
  bottomProgress?: IosFancyBottomProgress;
  content: React.ReactNode;
}

const PREVIEW_SCREEN_BARS = [
  { pct: 38, color: "#38bdf8" },
  { pct: 64, color: "#818cf8" },
  { pct: 88, color: "#fb923c" },
  { pct: 72, color: "#34d399" },
  { pct: 55, color: "#38bdf8" },
  { pct: 82, color: "#f472b6" },
  { pct: 70, color: "#fbbf24" },
];

export function renderProductivityPreview(
  key: IosFancyModuleKey,
  copy: { title: string; sub: string; compactVal: string },
  compact: boolean,
  lang: "en" | "id"
): PreviewVisualParts | null {
  switch (key) {
    case "acara_berikutnya":
      return {
        backdrop: compact ? (
          <span className="absolute inset-0 flex items-center justify-center opacity-35">
            <IosCalendarDotMatrix activeIndex={5} />
          </span>
        ) : null,
        content: compact ? (
          <span className="relative z-[1] text-[10.5px] font-bold text-white tabular-nums">
            {copy.compactVal}
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5 min-w-0">
            <span className="w-[3.5px] h-[22px] rounded-full bg-[#38bdf8] shrink-0" />
            <span className="flex flex-col leading-[1.15] min-w-0 text-left">
              <span className="text-[11.5px] font-bold text-white truncate">
                {copy.title}
              </span>
              <span className="text-[9.5px] font-medium text-sky-100/85 tabular-nums">
                {copy.sub}
              </span>
            </span>
            <IosCalendarDotMatrix activeIndex={5} />
          </span>
        ),
      };

    case "to_do_fokus":
      return {
        backdrop: (
          <span
            className="absolute inset-0 opacity-20"
            style={{
              backgroundImage:
                "repeating-linear-gradient(-45deg, transparent 0px, transparent 6px, rgba(255,255,255,0.22) 6px, rgba(255,255,255,0.22) 10px)",
            }}
          />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <Check size={14} className="text-white" strokeWidth={2.5} />
            <span className="gili-preserve-white mt-0.5 px-1 rounded-[4px] bg-[#ff5a5f] text-[8px] font-bold text-white tabular-nums">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <span className="w-[18px] h-[18px] rounded-full border-[1.8px] border-rose-200/80 flex items-center justify-center text-rose-100 shrink-0">
              <Check size={10} strokeWidth={2.8} />
            </span>
            <span className="text-[12px] font-bold text-white truncate">
              {copy.title}
            </span>
            <span className="gili-preserve-white min-w-[18px] h-[18px] px-1 rounded-[6px] bg-[#ff5a5f] text-[10px] font-bold text-white flex items-center justify-center tabular-nums">
              {copy.compactVal}
            </span>
          </span>
        ),
      };

    case "pomodoro":
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosProgressRing pct={65} size={27} strokeWidth={2.5} color="#ff7b72">
              <span className="text-[8.5px] font-bold text-white tabular-nums">
                {copy.compactVal}
              </span>
            </IosProgressRing>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            <span className="flex flex-col justify-center min-w-[72px] gap-[3px]">
              <span className="text-[14px] font-bold text-white tabular-nums leading-none">
                {copy.title}
              </span>
              <span className="flex items-center gap-1.5">
                <span className="flex-1 h-[5px] rounded-full bg-black/30 overflow-hidden">
                  <span className="block h-full w-[65%] rounded-full bg-[#ff7b72]" />
                </span>
                <span className="text-[7.5px] font-bold text-white/85 tabular-nums leading-none">
                  65%
                </span>
              </span>
            </span>
            <span className="w-[22px] h-[22px] rounded-full bg-white/20 flex items-center justify-center text-[9px] font-bold text-white">
              ||
            </span>
          </span>
        ),
      };

    case "catat_cepat":
      return {
        backdrop: (
          <>
            <span
              className="absolute top-0 left-0 right-0 h-[6.5px]"
              style={{
                background: "linear-gradient(90deg, #facc15 0%, #eab308 100%)",
              }}
            />
            <span className="absolute top-[7px] bottom-0 left-[22px] w-[1px] bg-amber-300/15" />
            <span
              className="absolute inset-x-0 top-[11px] bottom-[3px] opacity-20"
              style={{
                backgroundImage:
                  "repeating-linear-gradient(to bottom, transparent 0px, transparent 6px, rgba(250,204,21,0.45) 6px, rgba(250,204,21,0.45) 7px)",
              }}
            />
          </>
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center pt-1 leading-none">
            <FileText size={13} className="text-amber-300" />
            <span className="text-[8px] font-bold text-amber-200 tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5 pt-1 pl-2">
            <span className="text-[11.5px] font-medium text-amber-100/90 truncate">
              {copy.title}
            </span>
            <span className="w-[18px] h-[18px] rounded-full bg-amber-400/25 border border-amber-300/35 text-amber-200 flex items-center justify-center shrink-0">
              <Plus size={11} />
            </span>
          </span>
        ),
      };

    case "clipboard":
      return {
        content: compact ? (
          <span className="relative z-[1] w-[22px] h-[22px] flex items-center justify-center">
            <span className="absolute top-0 left-0 w-[16px] h-[16px] rounded-[4px] bg-indigo-200/20 border border-white/20" />
            <span className="absolute bottom-0 right-0 w-[17px] h-[17px] rounded-[4px] bg-indigo-300/35 border border-white/30 flex items-center justify-center text-[8.5px] font-bold text-white">
              {copy.sub}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-3">
            <span className="text-[12px] font-bold text-white">
              {copy.title}
            </span>
            <span className="relative w-[22px] h-[20px] shrink-0">
              <span className="absolute top-0 left-0 w-[16px] h-[16px] rounded-[4px] bg-indigo-200/20 border border-white/20" />
              <span className="absolute bottom-0 right-0 w-[17px] h-[17px] rounded-[4px] bg-indigo-300/35 border border-white/30 flex items-center justify-center text-[9px] font-bold text-white">
                {copy.sub}
              </span>
            </span>
          </span>
        ),
      };

    case "water_tracker":
      return {
        backdrop: <IosLiquidWave fillPct={60} />,
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <Droplet size={13} className="text-sky-100" />
            <span className="text-[8.5px] font-bold text-white tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-3">
            <span className="text-[13px] font-bold text-white tabular-nums">
              {copy.title}
            </span>
            <Droplet size={15} className="text-sky-100" />
          </span>
        ),
      };

    case "kalender_mini": {
      const monthLabel = lang === "en" ? "DEC" : "DES";
      return {
        content: compact ? (
          <span className="relative z-[1] flex flex-col w-full h-full">
            <span
              className="h-[33%] w-full shrink-0 flex items-center justify-center"
              style={{
                background: "linear-gradient(180deg, #ef4444 0%, #dc2626 100%)",
              }}
            >
              <span className="text-[7.5px] font-extrabold tracking-wider uppercase text-white leading-none">
                {monthLabel}
              </span>
            </span>
            <span className="flex-1 w-full bg-[#f8fafc] flex items-center justify-center">
              <span className="text-[15.5px] font-black text-[#18181b] tabular-nums leading-none">
                {copy.compactVal}
              </span>
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5 h-full min-w-0">
            <span className="h-full w-[38px] flex flex-col shrink-0 overflow-hidden">
              <span
                className="h-[34%] w-full shrink-0 flex items-center justify-center"
                style={{
                  background: "linear-gradient(180deg, #ef4444 0%, #dc2626 100%)",
                }}
              >
                <span className="text-[7.5px] font-extrabold tracking-wider uppercase text-white leading-none">
                  {monthLabel}
                </span>
              </span>
              <span className="flex-1 w-full bg-[#f8fafc] flex items-center justify-center">
                <span className="text-[15px] font-black text-[#18181b] tabular-nums leading-none">
                  {copy.compactVal}
                </span>
              </span>
            </span>
            <span className="flex flex-col leading-[1.15] text-left">
              <span className="text-[11.5px] font-bold text-white">
                {copy.title}
              </span>
              <span className="text-[9.5px] text-zinc-300">{copy.sub}</span>
            </span>
          </span>
        ),
      };
    }

    case "streak_kebiasaan":
      return {
        backdrop: (
          <span
            className="absolute -right-2 -top-2 w-12 h-12 rounded-full opacity-30 blur-md"
            style={{ background: "#fb923c" }}
          />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <Flame size={14} className="text-amber-300" fill="currentColor" />
            <span className="text-[8.5px] font-bold text-white tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-1 min-w-[86px]">
            <span className="flex items-center justify-between gap-2 leading-none">
              <span className="text-[13px] font-bold text-white tabular-nums">
                {copy.title}
              </span>
              <Flame size={14} className="text-amber-300" fill="currentColor" />
            </span>
            <span className="flex items-center gap-[4px]">
              {[true, true, true, true, true, false, false].map((done, i) => (
                <span
                  key={i}
                  className={`w-[5px] h-[5px] rounded-full ${
                    done ? "bg-[#fb923c]" : "bg-orange-200/25"
                  }`}
                />
              ))}
            </span>
          </span>
        ),
      };

    case "tangkap_layar":
      return {
        backdrop: <IosViewfinderCorners />,
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <Camera size={15} className="text-slate-100" />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2 px-1">
            <Camera size={14} className="text-slate-100" />
            <span className="text-[11.5px] font-bold text-white">
              {copy.title}
            </span>
          </span>
        ),
      };

    case "peluncur_cepat":
      return {
        content: compact ? (
          <span className="relative z-[1] grid grid-cols-2 gap-[2.5px]">
            <span className="w-[8px] h-[8px] rounded-[2.5px] bg-[#60a5fa]" />
            <span className="w-[8px] h-[8px] rounded-[2.5px] bg-[#f472b6]" />
            <span className="w-[8px] h-[8px] rounded-[2.5px] bg-[#fbbf24]" />
            <span className="w-[8px] h-[8px] rounded-[2.5px] bg-[#34d399]" />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <span className="grid grid-cols-2 gap-[2px] p-1 rounded-[7px] bg-white/[0.12] border border-white/15">
              <span className="w-[6px] h-[6px] rounded-[2px] bg-[#60a5fa]" />
              <span className="w-[6px] h-[6px] rounded-[2px] bg-[#f472b6]" />
              <span className="w-[6px] h-[6px] rounded-[2px] bg-[#fbbf24]" />
              <span className="w-[6px] h-[6px] rounded-[2px] bg-[#34d399]" />
            </span>
            <span className="text-[12px] font-bold text-white">
              {copy.title}
            </span>
            <span className="text-[9px] font-semibold px-1.5 py-0.5 rounded-[5px] bg-white/[0.1] border border-white/15 text-zinc-200">
              {copy.sub}
            </span>
          </span>
        ),
      };

    case "hitung_mundur":
      return {
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <span className="text-[11px] font-black text-[#c7d2fe] tabular-nums">
              {copy.title}
            </span>
            <span className="mt-1 w-[22px] h-[2.5px] rounded-full bg-white/20 overflow-hidden">
              <span className="block h-full w-[62%] bg-[#a5b4fc]" />
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-1 min-w-[92px]">
            <span className="flex items-baseline gap-2 leading-none">
              <span className="text-[13.5px] font-black text-[#a5b4fc] tabular-nums">
                {copy.title}
              </span>
              <span className="text-[10.5px] font-semibold text-white truncate">
                {copy.sub}
              </span>
            </span>
            <span className="relative w-full h-[3.5px] rounded-full bg-white/15">
              <span className="block h-full w-[62%] rounded-full bg-[#818cf8]" />
              <span className="absolute top-1/2 left-[62%] -translate-y-1/2 -translate-x-1/2 w-[6px] h-[6px] rounded-full bg-white" />
            </span>
          </span>
        ),
      };

    case "kalkulator_konverter":
      return {
        content: compact ? (
          <span className="relative z-[1] grid grid-cols-2 gap-[2px] text-[9px] font-bold leading-none">
            <span className="w-[12px] h-[12px] rounded-[3px] bg-white/[0.16] text-white flex items-center justify-center">
              +
            </span>
            <span className="w-[12px] h-[12px] rounded-[3px] bg-white/[0.16] text-white flex items-center justify-center">
              −
            </span>
            <span className="w-[12px] h-[12px] rounded-[3px] bg-white/[0.16] text-white flex items-center justify-center">
              ×
            </span>
            <span className="gili-preserve-white w-[12px] h-[12px] rounded-[3px] bg-[#ff9500] text-white flex items-center justify-center">
              =
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-3">
            <span className="text-[15.5px] font-medium text-white tabular-nums tracking-tight">
              {copy.title}
            </span>
            <span className="grid grid-cols-2 gap-[2px] text-[9px] font-bold leading-none">
              <span className="w-[12.5px] h-[12.5px] rounded-[3px] bg-white/[0.18] text-white flex items-center justify-center">
                +
              </span>
              <span className="w-[12.5px] h-[12.5px] rounded-[3px] bg-white/[0.18] text-white flex items-center justify-center">
                −
              </span>
              <span className="w-[12.5px] h-[12.5px] rounded-[3px] bg-white/[0.18] text-white flex items-center justify-center">
                ×
              </span>
              <span className="gili-preserve-white w-[12.5px] h-[12.5px] rounded-[3px] bg-[#ff9500] text-white flex items-center justify-center">
                =
              </span>
            </span>
          </span>
        ),
      };

    case "waktu_layar":
      return {
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <IosMultiBarChart
              bars={PREVIEW_SCREEN_BARS.slice(0, 5)}
              height={13}
              barWidth={3}
              gap={1.5}
            />
            <span className="text-[8px] font-bold text-white tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-3">
            <span className="flex flex-col justify-center gap-0.5 leading-none">
              <span className="text-[11.5px] font-bold text-white tabular-nums">
                {copy.title}
              </span>
              <IosMultiBarChart
                bars={PREVIEW_SCREEN_BARS}
                height={11}
                barWidth={3.8}
                gap={2}
              />
            </span>
            <IosSegmentedStorageRing usedPct={72} size={22} />
          </span>
        ),
      };

    case "jadwal_kelas":
      return {
        backdrop: (
          <span className="absolute left-3.5 top-0 bottom-0 w-[1.5px] bg-sky-300/25" />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <BookOpen size={13} className="text-sky-200" />
            <span className="text-[7.5px] font-bold text-white tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            <span className="w-[7px] h-[7px] rounded-full bg-[#38bdf8] shadow-[0_0_8px_#38bdf8] shrink-0" />
            <span className="flex flex-col leading-[1.15] text-left">
              <span className="text-[11.5px] font-bold text-white">
                {copy.title}
              </span>
              <span className="text-[9.5px] text-sky-100/80 tabular-nums">
                {copy.sub}
              </span>
            </span>
          </span>
        ),
      };

    case "text_snippet":
      return {
        backdrop: !compact ? (
          <span className="absolute right-2 top-1 font-mono text-[6.5px] leading-[1.2] text-emerald-300/25 text-right">
            const key = &quot;;&quot;;
            <br />
            return expand();
          </span>
        ) : null,
        content: compact ? (
          <span className="relative z-[1] font-mono text-[12px] font-bold text-[#34d399]">
            &lt;/&gt;
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <span className="font-mono text-[13px] font-bold text-[#34d399]">
              &lt;/&gt;
            </span>
            <span className="text-[12px] font-bold text-white">
              {copy.title}
            </span>
          </span>
        ),
      };

    case "drop_zone_mini":
      return {
        backdrop: (
          <span className="absolute inset-[3px] rounded-[9px] border border-dashed border-sky-200/55" />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <FolderDown size={13} className="text-sky-100" />
            <span className="text-[8px] font-bold text-white tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <FolderDown size={14} className="text-sky-100" />
            <span className="text-[11.5px] font-bold text-white">
              {copy.title}
            </span>
            <span className="text-[9px] font-semibold px-1.5 py-0.5 rounded-[5px] bg-white/[0.18] text-white">
              {copy.sub}
            </span>
          </span>
        ),
      };

    default:
      return null;
  }
}

export type _UnusedPreviewCopyRef = IosFancyPreviewCopy;

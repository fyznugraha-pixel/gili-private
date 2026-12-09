import {
  CloudRain,
  Eye,
  Headphones,
  Moon,
  Pause,
  Play,
  ShieldCheck,
  SkipBack,
  SkipForward,
  Smile,
  Zap,
} from "lucide-react";
import type { IosFancyModuleKey } from "./iosFancyTheme";
import type { PreviewVisualParts } from "./iosFancyPreviewPartsA";
import {
  IosAnalogMiniClock,
  IosAqiSpectrumBar,
  IosAreaSparkline,
  IosHorizonCurve,
  IosPrivacyShieldSvg,
  IosProgressRing,
  IosSegmentedStorageBar,
  IosSegmentedStorageRing,
  IosSoundwaveArcs,
  IosSymmetricWaveform,
  IosThermalArcGauge,
  IosVerticalSliders,
  IosWeatherScene,
} from "./iosFancyVisuals";

const CPU_SPARK = [22, 28, 25, 36, 31, 44, 38, 34, 41, 35, 33, 34];
const NET_DOWN = [18, 24, 42, 30, 56, 48, 39, 51, 44, 49, 46, 48];
const NET_UP = [8, 11, 14, 10, 18, 15, 13, 17, 14, 16, 15, 16];
const VIZ_HEIGHTS = [8, 14, 18, 11, 20, 15, 22, 16, 19, 13, 10];
const VIZ_PALETTE = [
  "#ec4899",
  "#f43f5e",
  "#e879f9",
  "#c084fc",
  "#a855f7",
  "#818cf8",
  "#60a5fa",
  "#38bdf8",
  "#22d3ee",
];

export interface PreviewAppearanceOptions {
  isFollowTaskbar?: boolean;
  isFollowLight?: boolean;
}

export function renderSystemMediaLifestylePreview(
  key: IosFancyModuleKey,
  copy: { title: string; sub: string; compactVal: string },
  compact: boolean,
  themeOpts: PreviewAppearanceOptions = {}
): PreviewVisualParts {
  const { isFollowTaskbar = false, isFollowLight = false } = themeOpts;
  switch (key) {
    case "pantau_sistem":
      return {
        backdrop: <IosAreaSparkline values={CPU_SPARK} color="#34d399" maxVal={100} />,
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center h-full pb-1.5 leading-none">
            <span className="text-[10.5px] font-bold text-white tabular-nums">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-start justify-between gap-4 w-full h-full pt-1.5 min-w-[104px]">
            <span className="text-[10.5px] font-bold text-emerald-100 tabular-nums leading-none">
              {copy.title}
            </span>
            <span className="text-[10.5px] font-bold text-emerald-100/90 tabular-nums leading-none">
              {copy.sub}
            </span>
          </span>
        ),
      };

    case "jaringan":
      return {
        backdrop: (
          <IosAreaSparkline
            values={NET_DOWN}
            color="#38bdf8"
            secondaryValues={NET_UP}
            secondaryColor="#a78bfa"
            maxVal={65}
          />
        ),
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center h-full pb-1.5 leading-none">
            <span className="text-[9.5px] font-bold text-sky-100 tabular-nums">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-start justify-between gap-3 w-full h-full pt-1.5 min-w-[108px]">
            <span className="text-[10.5px] font-bold text-sky-200 tabular-nums leading-none">
              {copy.title}
            </span>
            <span className="text-[10px] font-semibold text-white/85 tabular-nums leading-none">
              {copy.sub}
            </span>
          </span>
        ),
      };

    case "baterai_daya":
      return {
        backdrop: compact ? (
          <span
            className="absolute inset-x-0 bottom-0 h-[87%]"
            style={{ background: "linear-gradient(180deg, #22c55ebb 0%, #10b981dd 100%)" }}
          />
        ) : (
          <span
            className="absolute inset-y-0 left-0 w-[87%]"
            style={{ background: "linear-gradient(90deg, #22c55ecc 0%, #10b98177 100%)" }}
          />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <span className="text-[10.5px] font-extrabold text-white tabular-nums">
              {copy.compactVal}
            </span>
            <Zap size={9.5} className="text-white mt-0.5" fill="currentColor" />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center justify-between gap-4 min-w-[96px]">
            <span className="flex flex-col leading-[1.08] text-left">
              <span className="text-[13.5px] font-extrabold text-white tabular-nums">
                {copy.title}
              </span>
              <span className="text-[9.5px] text-white/90 tabular-nums">{copy.sub}</span>
            </span>
            <Zap size={15} className="text-emerald-300 shrink-0" fill="currentColor" />
          </span>
        ),
      };

    case "output_audio": {
      const isCardLight = isFollowTaskbar ? isFollowLight : true;
      return {
        bottomProgress: {
          pct: 74,
          color: isCardLight ? "#0f172a" : "#ffffff",
          trackColor: isCardLight ? "rgba(15,23,42,0.14)" : "rgba(255,255,255,0.2)",
        },
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center gap-0.5">
            <IosSoundwaveArcs
              color={isCardLight ? "rgba(15,23,42,0.42)" : "rgba(255,255,255,0.52)"}
              mirrored
            />
            <Headphones size={15} className={isCardLight ? "text-[#0f172a]" : "text-white"} />
            <IosSoundwaveArcs
              color={isCardLight ? "rgba(15,23,42,0.42)" : "rgba(255,255,255,0.52)"}
            />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            <span
              className={`w-[23px] h-[23px] rounded-full flex items-center justify-center shrink-0 ${
                isCardLight ? "bg-white/60" : "bg-white/15"
              }`}
            >
              <Headphones size={13} className={isCardLight ? "text-[#0f172a]" : "text-white"} />
            </span>
            <span
              className={`text-[11.5px] font-bold truncate ${
                isCardLight ? "text-[#0f172a]" : "text-white"
              }`}
            >
              {copy.title}
            </span>
            <IosSoundwaveArcs
              color={isCardLight ? "rgba(15,23,42,0.34)" : "rgba(255,255,255,0.42)"}
            />
          </span>
        ),
      };
    }

    case "desktop_virtual":
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center w-full h-full">
            <span className="relative w-[20px] h-[16px]">
              <span className="absolute top-0 left-0 w-[13px] h-[10px] rounded-[3px] bg-white/30 border border-white/50" />
              <span className="absolute bottom-0 right-0 w-[14px] h-[11px] rounded-[3px] bg-sky-300/45 border border-white/80" />
            </span>
            <span className="absolute top-[2px] right-[2px] w-[13px] h-[13px] rounded-full bg-[#38bdf8] text-[#082f49] text-[8px] font-extrabold flex items-center justify-center">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col items-center justify-center gap-[3px]">
            <span className="flex items-center gap-1">
              <span
                className="w-[16px] h-[13px] rounded-[3.5px] border border-white/25 opacity-65"
                style={{ background: "linear-gradient(135deg, #334155 0%, #1e293b 100%)" }}
              />
              <span
                className="w-[22px] h-[13px] rounded-[3.5px] border border-sky-200"
                style={{ background: "linear-gradient(135deg, #38bdf8 0%, #6366f1 100%)" }}
              />
              <span
                className="w-[16px] h-[13px] rounded-[3.5px] border border-white/25 opacity-65"
                style={{ background: "linear-gradient(135deg, #334155 0%, #1e293b 100%)" }}
              />
            </span>
            <span className="text-[9.5px] font-semibold text-white/95 leading-none">
              {copy.title}
            </span>
          </span>
        ),
      };

    case "mode_fokus":
      return {
        content: compact ? (
          <span className="relative z-[1] w-[25px] h-[25px] rounded-full bg-[#6d4aff]/35 flex items-center justify-center">
            <Moon size={14} fill="currentColor" className="text-white" />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            <span className="gili-preserve-white w-[21px] h-[21px] rounded-full bg-[#6d4aff] flex items-center justify-center shrink-0">
              <Moon size={11} fill="currentColor" className="text-white" />
            </span>
            <span className="text-[12px] font-bold text-white">{copy.title}</span>
            <span className="w-[26px] h-[15px] rounded-full bg-[#7c5cff] relative shrink-0">
              <span className="gili-preserve-white absolute top-[2px] right-[2px] w-[11px] h-[11px] rounded-full bg-white" />
            </span>
          </span>
        ),
      };

    case "gpu_suhu":
      return {
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <span className="text-[11px] font-extrabold text-amber-200 tabular-nums mb-0.5">
              {copy.compactVal}
            </span>
            <IosThermalArcGauge pct={65} />
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-1 min-w-[98px]">
            <span className="flex items-baseline justify-between gap-2 leading-none">
              <span className="text-[13.5px] font-extrabold text-amber-300 tabular-nums">
                {copy.title}
              </span>
              <span className="text-[10px] font-semibold text-white/90 tabular-nums">
                {copy.sub}
              </span>
            </span>
            <span className="w-full h-[5px] rounded-full bg-white/15 overflow-hidden">
              <span
                className="block h-full w-[65%] rounded-full"
                style={{
                  background: "linear-gradient(90deg, #fde047 0%, #fb923c 55%, #ef4444 100%)",
                }}
              />
            </span>
          </span>
        ),
      };

    case "penyimpanan":
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosSegmentedStorageRing usedPct={68} size={29} />
            <span className="absolute inset-0 flex items-center justify-center text-[7.5px] font-bold text-white tabular-nums">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-1.5 min-w-[100px]">
            <span className="flex items-center justify-between gap-2 leading-none">
              <span className="text-[9.5px] font-semibold text-zinc-400">{copy.sub}</span>
              <span className="text-[10.5px] font-bold text-white tabular-nums">
                {copy.title}
              </span>
            </span>
            <IosSegmentedStorageBar usedPct={68} />
          </span>
        ),
      };

    case "privasi_kamera_mic":
      return {
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center gap-1">
            <IosPrivacyShieldSvg size={17} />
            <span className="flex items-center gap-1.5">
              <span className="w-[5px] h-[5px] rounded-full bg-[#4ade80]" />
              <span className="w-[5px] h-[5px] rounded-full bg-[#fbbf24]" />
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-1.5">
            <span className="inline-flex items-center gap-1 px-2 py-0.5 rounded-full text-[9.5px] font-semibold bg-emerald-500/20 border border-emerald-400/40 text-emerald-200">
              <span className="w-[5px] h-[5px] rounded-full bg-[#4ade80]" />
              {copy.title}
            </span>
            <span className="inline-flex items-center gap-1 px-2 py-0.5 rounded-full text-[9.5px] font-semibold bg-amber-500/20 border border-amber-400/40 text-amber-200">
              <span className="w-[5px] h-[5px] rounded-full bg-[#fbbf24]" />
              {copy.sub}
            </span>
            <IosPrivacyShieldSvg size={15} />
          </span>
        ),
      };

    case "mixer_suara": {
      const levels = [
        { pct: 48, color: "#38bdf8" },
        { pct: 84, color: "#4ade80" },
        { pct: 12, color: "#64748b", muted: true },
        { pct: 66, color: "#c084fc" },
        { pct: 78, color: "#fbbf24" },
      ];
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosVerticalSliders levels={levels} compact />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            <IosVerticalSliders levels={levels} />
            <span className="flex flex-col leading-[1.08] text-left">
              <span className="text-[11px] font-bold text-white leading-none">
                {copy.title}
              </span>
              <span className="text-[9.5px] font-medium text-zinc-300/90 tabular-nums leading-none mt-[3px]">
                {copy.sub}
              </span>
            </span>
          </span>
        ),
      };
    }

    case "baterai_perangkat":
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosProgressRing pct={92} size={28} strokeWidth={2.4} color="#34d399">
              <span className="flex flex-col items-center leading-none">
                <Headphones size={8.5} className="text-emerald-200" />
                <span className="text-[7px] font-bold text-white tabular-nums">
                  {copy.compactVal}
                </span>
              </span>
            </IosProgressRing>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            {[
              { pct: 78, color: "#34d399" },
              { pct: 92, color: "#38bdf8" },
              { pct: 64, color: "#4ade80" },
            ].map((item, idx) => (
              <span key={idx} className="flex flex-col items-center leading-none gap-[1px]">
                <IosProgressRing pct={item.pct} size={20} strokeWidth={2.1} color={item.color}>
                  <Headphones size={9} className="text-white" />
                </IosProgressRing>
                <span className="text-[7.5px] font-bold text-white tabular-nums">
                  {item.pct}%
                </span>
              </span>
            ))}
          </span>
        ),
      };

    case "hotspot_vpn":
      return {
        backdrop: (
          <span className="absolute -right-4 top-1/2 -translate-y-1/2 w-12 h-12 rounded-full border border-teal-300/20" />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <ShieldCheck size={14} className="text-emerald-300" />
            <span className="mt-0.5 px-1 rounded-full text-[7px] font-bold bg-emerald-400 text-[#052e16]">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <span className="text-[9.5px] font-bold px-2 py-0.5 rounded-full bg-emerald-400/25 border border-emerald-300/45 text-emerald-200">
              {copy.title}
            </span>
            <span className="text-[10.5px] font-semibold text-white/90">{copy.sub}</span>
          </span>
        ),
      };

    case "sedang_diputar":
      return {
        bottomProgress: compact
          ? {
              pct: 62,
              color: isFollowLight ? "#0f172a" : "#ffffff",
              trackColor: isFollowLight ? "rgba(15,23,42,0.16)" : "rgba(255,255,255,0.2)",
            }
          : undefined,
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center w-full h-full">
            <span className="w-[24px] h-[24px] rounded-[6px] bg-gradient-to-br from-rose-500 to-purple-600" />
            <span className="gili-preserve-white absolute bottom-[4px] right-[4px] w-[14px] h-[14px] rounded-full bg-white text-black border border-black/15 flex items-center justify-center">
              <Play size={8} className="ml-[0.5px] fill-current" />
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5 h-full w-full min-w-0">
            <span className="h-full aspect-square bg-gradient-to-br from-rose-400 to-purple-600 shrink-0 border-r border-white/10" />
            <span className="flex flex-col justify-center gap-[4px] flex-1 min-w-0 py-[4px]">
              <span className="flex items-center gap-2 min-w-0">
                <span className="flex flex-col justify-center gap-[1px] min-w-0 text-left flex-1">
                  <span className="text-[11px] font-bold text-white leading-[1.15] truncate max-w-[92px]">
                    {copy.title}
                  </span>
                  <span className="text-[9.5px] font-medium text-white/75 leading-[1.1] truncate">
                    {copy.sub}
                  </span>
                </span>
                <span
                  className="w-[22px] h-[22px] rounded-full flex items-center justify-center text-white shrink-0"
                  style={{
                    background:
                      "linear-gradient(180deg, rgba(255,255,255,0.28) 0%, rgba(255,255,255,0.12) 100%)",
                    border: "1px solid rgba(255,255,255,0.26)",
                    boxShadow:
                      "inset 0 1px 1px rgba(255,255,255,0.38), 0 2px 6px rgba(0,0,0,0.32)",
                  }}
                >
                  <Play size={10} className="ml-0.5 fill-current" />
                </span>
              </span>
              <span className="block w-full h-[2.5px] rounded-full bg-white/[0.22] overflow-hidden">
                <span
                  className="block h-full rounded-full bg-white"
                  style={{
                    width: "62%",
                    boxShadow: "0 0 6px rgba(255,255,255,0.55)",
                  }}
                />
              </span>
            </span>
          </span>
        ),
      };

    case "cuaca":
      return {
        backdrop: compact ? (
          <span className="absolute top-[2px] right-[2px]">
            <IosWeatherScene kind="partly" compact />
          </span>
        ) : null,
        content: compact ? (
          <span className="relative z-[1] flex items-end justify-start w-full h-full px-1.5 pb-1 leading-none">
            <span className="text-[11px] font-extrabold text-white tabular-nums">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center justify-between gap-2.5 min-w-[100px]">
            <span className="flex flex-col leading-[1.05] text-left">
              <span className="text-[14.5px] font-bold text-white tabular-nums">
                {copy.compactVal}
              </span>
              <span className="text-[9px] font-medium text-sky-100/95">{copy.sub}</span>
            </span>
            <IosWeatherScene kind="partly" />
          </span>
        ),
      };

    case "jam_dunia":
      return {
        backdrop: compact ? (
          <span
            className="absolute -right-2 -bottom-2 w-7 h-7 rounded-full opacity-55 blur-[4px]"
            style={{ background: "#fb923c" }}
          />
        ) : isFollowTaskbar ? (
          <span className="absolute inset-0 flex items-center pointer-events-none">
            <span
              className="h-[1px] w-full opacity-35"
              style={{ background: "linear-gradient(90deg, #94a3b8 0%, #fbbf24 65%, #fb923c 100%)" }}
            />
          </span>
        ) : (
          <span className="absolute inset-0 flex flex-col">
            <span
              className="h-1/2 w-full"
              style={{ background: "linear-gradient(180deg, #0b132b 0%, #1c315e 100%)" }}
            />
            <span
              className="h-[1px] w-full opacity-65"
              style={{ background: "linear-gradient(90deg, #94a3b8 0%, #fbbf24 65%, #fb923c 100%)" }}
            />
            <span
              className="flex-1 w-full"
              style={{ background: "linear-gradient(180deg, #1f2937 0%, #111827 100%)" }}
            />
          </span>
        ),
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosAnalogMiniClock hours={11} minutes={42} size={30} />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2.5">
            <IosAnalogMiniClock hours={11} minutes={42} size={27} />
            <span className="flex flex-col leading-[1.08] text-left">
              <span className="text-[13px] font-bold text-white tabular-nums">
                {copy.title}
              </span>
              <span className="text-[9px] text-amber-100/85 truncate">{copy.sub}</span>
            </span>
          </span>
        ),
      };

    case "visualizer":
      return {
        content: (
          <span className="relative z-[1] flex items-end justify-center gap-[3px] h-full pt-2 pb-[3px]">
            {VIZ_HEIGHTS.slice(0, compact ? 6 : 11).map((h, i) => {
              const count = compact ? 6 : 11;
              const t = i / (count - 1);
              const colTop = VIZ_PALETTE[Math.min(VIZ_PALETTE.length - 1, Math.floor(t * (VIZ_PALETTE.length - 1)))];
              const colBot = VIZ_PALETTE[Math.min(VIZ_PALETTE.length - 1, Math.ceil(t * (VIZ_PALETTE.length - 1)))];
              return (
                <span
                  key={i}
                  className="w-[3.2px] rounded-t-full rounded-b-[1px]"
                  style={{
                    height: `${Math.max(6, Math.round(h * 1.15))}px`,
                    background: `linear-gradient(180deg, ${colTop} 0%, ${colBot} 100%)`,
                  }}
                />
              );
            })}
          </span>
        ),
      };

    case "kontrol_media":
      return {
        bottomProgress: {
          pct: 60,
          color: isFollowLight ? "rgba(15,23,42,0.75)" : "rgba(255,255,255,0.75)",
          trackColor: isFollowLight ? "rgba(15,23,42,0.14)" : undefined,
        },
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center gap-[2px]">
            <SkipBack size={7.5} className="text-white/55 fill-current" />
            <span className="w-[20px] h-[20px] rounded-full bg-white/25 border border-white/35 text-white flex items-center justify-center">
              <Pause size={9.5} className="fill-current" />
            </span>
            <SkipForward size={7.5} className="text-white/55 fill-current" />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <span className="w-[18px] h-[18px] rounded-full bg-white/10 flex items-center justify-center text-white/85">
              <SkipBack size={10} className="fill-current" />
            </span>
            <span className="w-[24px] h-[24px] rounded-full bg-white/90 text-neutral-900 flex items-center justify-center">
              <Pause size={10} className="fill-current" />
            </span>
            <span className="w-[18px] h-[18px] rounded-full bg-white/10 flex items-center justify-center text-white/85">
              <SkipForward size={10} className="fill-current" />
            </span>
          </span>
        ),
      };

    case "kutipan_harian":
      return {
        backdrop: !compact ? (
          <span className="absolute left-1.5 -top-1 font-serif text-[32px] leading-none text-white/15">
            &ldquo;
          </span>
        ) : null,
        content: compact ? (
          <span className="relative z-[1] font-serif text-[25px] leading-none text-amber-100/80 pt-2">
            &ldquo;
          </span>
        ) : (
          <span className="relative z-[1] font-serif italic text-[11px] text-amber-50 truncate max-w-[130px] pl-1">
            {copy.title}
          </span>
        ),
      };

    case "suara_ambient":
      return {
        backdrop: (
          <span
            className="absolute inset-0 opacity-20"
            style={{
              backgroundImage:
                "repeating-linear-gradient(125deg, transparent 0px, transparent 7px, rgba(186,230,253,0.45) 7px, rgba(186,230,253,0.45) 8px)",
            }}
          />
        ),
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center gap-0.5 leading-none">
            <CloudRain size={13} className="text-sky-200" />
            <IosSymmetricWaveform active compact />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <span className="w-[22px] h-[22px] rounded-full bg-white/15 flex items-center justify-center text-sky-100 shrink-0">
              <CloudRain size={12} />
            </span>
            <span className="flex flex-col items-end justify-center gap-0.5 leading-none">
              <span className="text-[10px] font-semibold text-white">{copy.title}</span>
              <IosSymmetricWaveform active />
            </span>
          </span>
        ),
      };

    case "progres_hari":
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosProgressRing pct={64} size={27} strokeWidth={2.4} color="#fbbf24">
              <span className="text-[8px] font-bold text-white tabular-nums">
                {copy.compactVal}
              </span>
            </IosProgressRing>
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-1 min-w-[96px]">
            <span className="flex items-baseline justify-between gap-2 leading-none">
              <span className="text-[11px] font-bold text-white tabular-nums">
                {copy.title}
              </span>
              <span className="text-[9px] text-amber-100/85 tabular-nums">{copy.sub}</span>
            </span>
            <span className="relative w-full h-[3.5px] rounded-full bg-white/20">
              <span
                className="block h-full w-[64%] rounded-full"
                style={{ background: "linear-gradient(90deg, #93c5fd 0%, #fbbf24 100%)" }}
              />
              <span className="absolute top-1/2 left-[64%] -translate-y-1/2 -translate-x-1/2 w-[6.5px] h-[6.5px] rounded-full bg-[#fde047]" />
            </span>
          </span>
        ),
      };

    case "waktu_sholat":
      return {
        backdrop: <IosHorizonCurve color="#5eead4" />,
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
            <Moon size={12} className="text-emerald-200" fill="currentColor" />
            <span className="text-[8px] font-bold text-white tabular-nums mt-0.5">
              {copy.compactVal}
            </span>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <Moon size={12} className="text-emerald-200" fill="currentColor" />
            <span className="text-[11px] font-bold text-white tabular-nums">
              {copy.title}
            </span>
            <span className="text-[9px] font-semibold px-1.5 py-0.5 rounded-full bg-white/15 text-emerald-100 tabular-nums">
              {copy.sub}
            </span>
          </span>
        ),
      };

    case "kualitas_udara":
      return {
        content: compact ? (
          <span className="relative z-[1] flex flex-col items-center justify-center gap-1 w-full px-1.5 leading-none">
            <span className="text-[10px] font-extrabold text-white tabular-nums">
              {copy.compactVal}
            </span>
            <IosAqiSpectrumBar aqi={38} />
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-1.5 min-w-[98px]">
            <span className="text-[11px] font-bold text-white tabular-nums leading-none">
              {copy.title}
            </span>
            <IosAqiSpectrumBar aqi={38} />
          </span>
        ),
      };

    case "check_in_mood": {
      const isCardLight = isFollowTaskbar ? isFollowLight : true;
      return {
        backdrop: isFollowTaskbar ? null : (
          <>
            <span
              className="absolute -right-4 top-1/2 -translate-y-1/2 w-14 h-14 rounded-full opacity-55"
              style={{
                background:
                  "radial-gradient(circle, rgba(255,255,255,0.7) 0%, rgba(236,72,153,0.16) 65%, transparent 100%)",
              }}
            />
            <span className="absolute right-1 top-1/2 -translate-y-1/2 w-12 h-12 rounded-full border border-white/25" />
            <span className="absolute right-3.5 top-1/2 -translate-y-1/2 w-8 h-8 rounded-full border border-white/20" />
          </>
        ),
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <Smile size={17} className={isCardLight ? "text-[#2e1f3a]" : "text-white"} strokeWidth={2.2} />
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <Smile size={15} className={isCardLight ? "text-[#2e1f3a]" : "text-white"} strokeWidth={2.1} />
            <span className={`text-[11.5px] font-bold ${isCardLight ? "text-[#2e1f3a]" : "text-white"}`}>
              {copy.title}
            </span>
          </span>
        ),
      };
    }

    case "kuota_ai": {
      const ringCol = isFollowLight ? "#0284c7" : "#38bdf8";
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosProgressRing pct={84} size={27} strokeWidth={2.5} color={ringCol}>
              <span className="text-[8px] font-bold text-white tabular-nums leading-none">
                {copy.compactVal}
              </span>
            </IosProgressRing>
          </span>
        ) : (
          <span className="relative z-[1] flex flex-col justify-center gap-[2.5px] w-[92px]">
            {[
              { id: "claude", src: "/assets/ai/claude.png", bar: "#d97757", pct: 78, inv: false },
              { id: "antigravity", src: "/assets/ai/antigravity.png", bar: "#38bdf8", pct: 92, inv: false },
              { id: "codex", src: "/assets/ai/openai.png", bar: "#34d399", pct: 82, inv: !isFollowLight },
            ].map((item) => (
              <span key={item.id} className="flex items-center gap-1.5 leading-none">
                <img
                  src={item.src}
                  alt=""
                  aria-hidden="true"
                  width={10}
                  height={10}
                  className={`w-[10px] h-[10px] shrink-0 object-contain ${item.inv ? "invert" : ""}`}
                />
                <span className="flex-1 h-[3.2px] rounded-full bg-white/15 overflow-hidden">
                  <span
                    className="block h-full rounded-full"
                    style={{ width: `${item.pct}%`, backgroundColor: item.bar }}
                  />
                </span>
                <span className="text-[7.5px] font-bold text-white tabular-nums w-[21px] text-right shrink-0">
                  {item.pct}%
                </span>
              </span>
            ))}
          </span>
        ),
      };
    }

    case "istirahat_mata":
    default: {
      const eyeRingColor = isFollowLight ? "#0f172a" : "#ffffff";
      return {
        content: compact ? (
          <span className="relative z-[1] flex items-center justify-center">
            <IosProgressRing pct={72} size={27} strokeWidth={2.4} color={eyeRingColor}>
              <Eye size={11} className="text-white" />
            </IosProgressRing>
          </span>
        ) : (
          <span className="relative z-[1] flex items-center gap-2">
            <Eye size={14} className="text-white shrink-0" />
            <span className="text-[11.5px] font-bold text-white tabular-nums">
              {copy.title}
            </span>
            <IosProgressRing pct={72} size={21} strokeWidth={2.2} color={eyeRingColor} />
          </span>
        ),
      };
    }
  }
}

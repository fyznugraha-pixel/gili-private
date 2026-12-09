import React, { useState, useEffect, useRef, useCallback } from "react";
import { RefreshCw, Check, Link2 } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosProgressRing } from "./iosFancyVisuals";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";

export interface AiProviderQuota {
  id: string;
  name: string;
  shortCode: string;
  status: "live" | "local_tokens" | "hook_ready" | "not_detected";
  source: string;
  primaryLabel: string;
  primaryRemainingPct: number | null;
  primaryResetText: string;
  secondaryLabel: string;
  secondaryRemainingPct: number | null;
  secondaryResetText: string;
  contextUsedPct: number | null;
  tokens5h: number;
  tokensToday: number;
  modelName: string;
  hookInstalled: boolean;
  hookSupported: boolean;
  enabledInBar: boolean;
  detailText: string;
  updatedAtMs: number;
}

export interface AiQuotaSnapshot {
  providers: AiProviderQuota[];
  visibleProviders: string[];
  summaryPrimary: string;
  summarySecondary: string;
  summaryCompact: string;
  overallRemainingRatio: number;
  lowestProvider: string;
  alert: boolean;
  updatedAtMs: number;
}

const BRAND_COLORS: Record<string, { bar: string; src: string }> = {
  claude: { bar: "#d97757", src: "/assets/ai/claude.png" },
  antigravity: { bar: "#38bdf8", src: "/assets/ai/antigravity.png" },
  codex: { bar: "#34d399", src: "/assets/ai/openai.png" },
};

function formatTokens(tokens: number): string {
  if (tokens >= 1_000_000) return `${(tokens / 1_000_000).toFixed(1)}M`;
  if (tokens >= 1_000) return `${Math.round(tokens / 1_000)}K`;
  return `${tokens}`;
}

export const AiBrandLogoBadge: React.FC<{
  id: string;
  size?: number;
  darkSurface?: boolean;
  dimmed?: boolean;
}> = ({ id, size = 16, darkSurface = true, dimmed = false }) => {
  const src = BRAND_COLORS[id]?.src || "/assets/ai/antigravity.png";
  const invertOpenAi = id === "codex" && darkSurface;
  return (
    <img
      src={src}
      alt=""
      aria-hidden="true"
      draggable={false}
      width={size}
      height={size}
      className={`shrink-0 object-contain select-none ${invertOpenAi ? "invert" : ""} ${
        dimmed ? "opacity-40" : ""
      }`}
      style={{ width: size, height: size }}
    />
  );
};

export const AiQuotaNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;

  const [isOpen, setIsOpen] = useState(false);
  const [snapshot, setSnapshot] = useState<AiQuotaSnapshot | null>(null);
  const [busyProvider, setBusyProvider] = useState<string | null>(null);
  const [refreshing, setRefreshing] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);

  const loadQuota = useCallback(async (forceRefresh = false) => {
    try {
      if (forceRefresh) setRefreshing(true);
      const data = await invoke<AiQuotaSnapshot>("get_ai_quota_snapshot", {
        forceRefresh,
      });
      setSnapshot(data);
    } catch {
      // Running outside Tauri preview environment
    } finally {
      if (forceRefresh) setRefreshing(false);
    }
  }, []);

  useEffect(() => {
    loadQuota(false);
    const id = setInterval(() => loadQuota(false), 15000);
    return () => clearInterval(id);
  }, [loadQuota]);

  const handleToggle = () => {
    if (!isOpen) loadQuota(true);
    setIsOpen((v) => !v);
  };

  const handleToggleProvider = async (provider: AiProviderQuota) => {
    const enabledCount = (snapshot?.providers || []).filter((p) => p.enabledInBar).length;
    if (provider.enabledInBar && enabledCount <= 1) return;
    try {
      const updated = await invoke<AiQuotaSnapshot>("set_ai_quota_provider_visible", {
        provider: provider.id,
        enabled: !provider.enabledInBar,
      });
      setSnapshot(updated);
    } catch (err) {
      console.error("Failed to toggle AI provider visibility:", err);
    }
  };

  const handleToggleHook = async (provider: AiProviderQuota) => {
    if (!provider.hookSupported || busyProvider) return;
    setBusyProvider(provider.id);
    try {
      const cmd = provider.hookInstalled ? "uninstall_ai_quota_hook" : "install_ai_quota_hook";
      const updated = await invoke<AiQuotaSnapshot>(cmd, { provider: provider.id });
      setSnapshot(updated);
    } catch (err) {
      console.error("Failed to toggle AI quota statusLine hook:", err);
    } finally {
      setBusyProvider(null);
    }
  };

  const allProviders = snapshot?.providers || [];
  const activeProviders = allProviders.filter((p) => p.enabledInBar);
  const visibleSlots =
    activeProviders.length > 0
      ? activeProviders
      : [
          { id: "claude", primaryRemainingPct: 78, secondaryRemainingPct: null, tokensToday: 0 },
          { id: "antigravity", primaryRemainingPct: 92, secondaryRemainingPct: null, tokensToday: 0 },
          { id: "codex", primaryRemainingPct: 82, secondaryRemainingPct: null, tokensToday: 0 },
        ];

  const overallPct = snapshot
    ? Math.round(Math.max(0, Math.min(100, snapshot.overallRemainingRatio * 100)))
    : 84;
  const ringColor = snapshot?.alert || overallPct < 20
    ? "#f43f5e"
    : overallPct < 45
    ? "#f59e0b"
    : "#38bdf8";

  const secondaryLabel = snapshot?.summarySecondary || "CL · AG · CX";
  const compactLabel = snapshot?.summaryCompact || "AI";
  const tooltipText = `${tx(lang, "AI Quota", "Kuota AI")}: ${secondaryLabel}`;

  return (
    <>
      <Tooltip
        content={tooltipText}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="kuota_ai"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={tooltipText}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            visibleSlots.length === 1 ? (
              <span className="relative z-[1] flex items-center justify-center">
                <IosProgressRing
                  pct={Math.max(
                    6,
                    visibleSlots[0].primaryRemainingPct ??
                      visibleSlots[0].secondaryRemainingPct ??
                      0
                  )}
                  size={27}
                  strokeWidth={2.5}
                  color={BRAND_COLORS[visibleSlots[0].id]?.bar || "#38bdf8"}
                >
                  <AiBrandLogoBadge id={visibleSlots[0].id} size={14} />
                </IosProgressRing>
              </span>
            ) : (
              <span className="relative z-[1] flex items-center justify-center">
                <IosProgressRing pct={Math.max(6, overallPct)} size={27} strokeWidth={2.5} color={ringColor}>
                  <span className="text-[8px] font-bold text-white tabular-nums leading-none">
                    {compactLabel}
                  </span>
                </IosProgressRing>
              </span>
            )
          ) : (
            <span className="relative z-[1] flex flex-col justify-center gap-[2.5px] w-[92px]">
              {visibleSlots.map((slot) => {
                const n = visibleSlots.length;
                const pct = slot.primaryRemainingPct ?? slot.secondaryRemainingPct;
                const ratio =
                  typeof pct === "number"
                    ? Math.max(2, Math.min(100, pct))
                    : slot.tokensToday > 0
                    ? 55
                    : 0;
                const label =
                  typeof pct === "number"
                    ? `${Math.round(pct)}%`
                    : slot.tokensToday > 0
                    ? formatTokens(slot.tokensToday)
                    : "--";
                const barCol =
                  typeof pct === "number" && pct < 20
                    ? "#f43f5e"
                    : BRAND_COLORS[slot.id]?.bar || "#38bdf8";
                const logoSz = n === 1 ? 16 : n === 2 ? 12 : 10;
                const barH = n === 1 ? 5 : n === 2 ? 4 : 3;
                const textCls =
                  n === 1 ? "text-[10px]" : n === 2 ? "text-[8.5px]" : "text-[7.5px]";

                return (
                  <span key={slot.id} className="flex items-center gap-1.5 leading-none">
                    <AiBrandLogoBadge id={slot.id} size={logoSz} darkSurface />
                    <span
                      className="flex-1 rounded-full bg-white/15 overflow-hidden"
                      style={{ height: barH }}
                    >
                      {ratio > 0 && (
                        <span
                          className="block h-full rounded-full"
                          style={{ width: `${ratio}%`, backgroundColor: barCol }}
                        />
                      )}
                    </span>
                    <span
                      className={`${textCls} font-bold text-white tabular-nums w-[22px] text-right shrink-0`}
                    >
                      {label}
                    </span>
                  </span>
                );
              })}
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        config={config}
        width={336}
        currentView={view}
        title={tx(lang, "AI Quota", "Kuota AI")}
        moduleId="kuota_ai"
      >
        <div className="flex flex-col gap-2.5">
          <div className="flex items-center justify-between gap-2">
            <span className="text-[10.5px] font-semibold opacity-75">
              {tx(lang, "Show on Taskbar", "Tampilkan di Taskbar")}
            </span>
            <button
              type="button"
              onClick={() => loadQuota(true)}
              disabled={refreshing}
              className={`inline-flex items-center gap-1 px-2 py-0.5 rounded-md text-[10px] font-medium transition-colors cursor-pointer ${
                isLight
                  ? "bg-black/5 hover:bg-black/10 text-zinc-700"
                  : "bg-white/10 hover:bg-white/15 text-zinc-200"
              }`}
            >
              <RefreshCw size={10} className={refreshing ? "animate-spin" : ""} />
              {tx(lang, "Refresh", "Segarkan")}
            </button>
          </div>

          <div className="grid grid-cols-3 gap-1.5">
            {allProviders.map((p) => (
              <button
                key={p.id}
                type="button"
                onClick={() => handleToggleProvider(p)}
                className={`flex items-center gap-1.5 px-2 py-1.5 rounded-lg text-[10.5px] font-semibold border transition-colors cursor-pointer ${
                  p.enabledInBar
                    ? "bg-sky-500/18 border-sky-400/45 text-white"
                    : isLight
                    ? "bg-black/[0.03] border-black/10 text-zinc-500 hover:bg-black/[0.06]"
                    : "bg-white/[0.04] border-white/10 text-zinc-400 hover:bg-white/[0.08]"
                }`}
              >
                <AiBrandLogoBadge
                  id={p.id}
                  size={13}
                  darkSurface={!isLight}
                  dimmed={!p.enabledInBar}
                />
                <span className="truncate">{p.name}</span>
              </button>
            ))}
          </div>

          {allProviders.map((p) => {
            const accent = BRAND_COLORS[p.id]?.bar || "#38bdf8";
            const pct5h = p.primaryRemainingPct;
            const pctWk = p.secondaryRemainingPct;
            const bar5hCol = typeof pct5h === "number" && pct5h < 20 ? "#f43f5e" : accent;
            const barWkCol = typeof pctWk === "number" && pctWk < 20 ? "#f43f5e" : accent;
            const w5h = typeof pct5h === "number" ? Math.max(2, Math.min(100, pct5h)) : 0;
            const wWk = typeof pctWk === "number" ? Math.max(2, Math.min(100, pctWk)) : 0;

            return (
              <div
                key={p.id}
                className={`rounded-xl p-2.5 border transition-opacity ${
                  p.enabledInBar ? "opacity-100" : "opacity-65"
                } ${
                  isLight
                    ? "bg-black/[0.03] border-black/10"
                    : "bg-white/[0.04] border-white/10"
                }`}
              >
                <div className="flex items-center gap-1.5 min-w-0 mb-2">
                  <AiBrandLogoBadge id={p.id} size={15} darkSurface={!isLight} />
                  <span className="text-[11.5px] font-semibold truncate">{p.name}</span>
                  {p.modelName && (
                    <span
                      className={`text-[9.5px] px-1.5 py-0.5 rounded-md truncate max-w-[130px] ${
                        isLight ? "bg-black/5 text-zinc-600" : "bg-white/10 text-zinc-300"
                      }`}
                    >
                      {p.modelName}
                    </span>
                  )}
                </div>

                {/* Bar 1: 5-Hour Limit */}
                <div className="mb-1.5">
                  <div className="flex items-center justify-between gap-2 text-[9.5px] mb-1">
                    <span className="opacity-75 truncate">
                      {p.primaryLabel || tx(lang, "5h Window", "5 Jam")}
                      {p.primaryResetText ? ` · ${p.primaryResetText}` : ""}
                    </span>
                    <span
                      className="font-bold tabular-nums shrink-0"
                      style={{ color: typeof pct5h === "number" ? bar5hCol : undefined }}
                    >
                      {typeof pct5h === "number" ? `${Math.round(pct5h)}%` : "--"}
                    </span>
                  </div>
                  <div
                    className={`w-full h-[5px] rounded-full overflow-hidden ${
                      isLight ? "bg-black/10" : "bg-white/10"
                    }`}
                  >
                    <div
                      className="h-full rounded-full transition-all duration-300"
                      style={{ width: `${w5h}%`, backgroundColor: bar5hCol }}
                    />
                  </div>
                </div>

                {/* Bar 2: Weekly Limit */}
                <div className="mb-2">
                  <div className="flex items-center justify-between gap-2 text-[9.5px] mb-1">
                    <span className="opacity-75 truncate">
                      {p.secondaryLabel || tx(lang, "Weekly", "Mingguan")}
                      {p.secondaryResetText ? ` · ${p.secondaryResetText}` : ""}
                    </span>
                    <span
                      className="font-bold tabular-nums shrink-0"
                      style={{ color: typeof pctWk === "number" ? barWkCol : undefined }}
                    >
                      {typeof pctWk === "number" ? `${Math.round(pctWk)}%` : "--"}
                    </span>
                  </div>
                  <div
                    className={`w-full h-[5px] rounded-full overflow-hidden ${
                      isLight ? "bg-black/10" : "bg-white/10"
                    }`}
                  >
                    <div
                      className="h-full rounded-full transition-all duration-300 opacity-80"
                      style={{ width: `${wWk}%`, backgroundColor: barWkCol }}
                    />
                  </div>
                </div>

                <div className="flex items-center justify-between gap-2">
                  <span className="text-[9.5px] opacity-65 truncate">
                    {p.tokensToday > 0
                      ? `${tx(lang, "Today", "Hari ini")}: ${formatTokens(p.tokensToday)} tok${
                          typeof p.contextUsedPct === "number"
                            ? ` · Ctx ${Math.round(p.contextUsedPct)}%`
                            : ""
                        }`
                      : p.detailText && pct5h === null && pctWk === null
                      ? p.detailText
                      : p.source === "statusline"
                      ? tx(lang, "Source: StatusLine", "Sumber: StatusLine")
                      : p.source === "session_log"
                      ? tx(lang, "Source: Session log", "Sumber: Log sesi")
                      : tx(lang, "Waiting for live data", "Menunggu data live")}
                  </span>

                  {p.hookSupported ? (
                    <button
                      type="button"
                      onClick={() => handleToggleHook(p)}
                      disabled={busyProvider === p.id}
                      className={`inline-flex items-center gap-1 px-2 py-0.5 rounded-md text-[9.5px] font-semibold transition-colors cursor-pointer shrink-0 ${
                        p.hookInstalled
                          ? "bg-sky-500/20 text-sky-400 border border-sky-500/35 hover:bg-sky-500/30"
                          : isLight
                          ? "bg-black/5 hover:bg-black/10 text-zinc-700 border border-black/10"
                          : "bg-white/10 hover:bg-white/15 text-zinc-200 border border-white/10"
                      }`}
                    >
                      {p.hookInstalled ? <Check size={10} /> : <Link2 size={10} />}
                      {p.hookInstalled
                        ? tx(lang, "Hook Active", "Hook Aktif")
                        : tx(lang, "Enable Hook", "Pasang Hook")}
                    </button>
                  ) : (
                    <span
                      className={`px-2 py-0.5 rounded-md text-[9.5px] font-semibold shrink-0 ${
                        isLight ? "bg-black/5 text-zinc-600" : "bg-white/10 text-zinc-400"
                      }`}
                    >
                      {tx(lang, "Auto Log", "Log Otomatis")}
                    </span>
                  )}
                </div>
              </div>
            );
          })}
        </div>
      </NavbarPopoverShell>
    </>
  );
};

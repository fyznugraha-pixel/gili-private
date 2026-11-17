import React from "react";
import { EyeOff, Pin, RotateCcw, SlidersHorizontal } from "lucide-react";
import {
  AiCodingAgentId,
  AiCodingAgentQuotaStatus,
  DEFAULT_AGENT_QUOTA_CONFIG,
  QuotaWindowType,
  formatCompactTokens,
  formatResetCountdown,
} from "../../services/aiQuotaModuleService";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { tx } from "../../services/taskbarI18n";
import type { Language } from "../../services/i18n";

export function getQuotaTone(pct: number, isLight = false) {
  if (isLight) {
    if (pct < 20) {
      return {
        text: "text-rose-700",
        bar: "bg-rose-700",
        track: "bg-black/[0.14]",
        badge: "bg-rose-700 text-white",
        stroke: "#be123c",
      };
    }
    if (pct < 50) {
      return {
        text: "text-amber-800",
        bar: "bg-amber-700",
        track: "bg-black/[0.14]",
        badge: "bg-amber-500 text-amber-950",
        stroke: "#b45309",
      };
    }
    return {
      text: "text-emerald-800",
      bar: "bg-emerald-700",
      track: "bg-black/[0.14]",
      badge: "bg-emerald-700 text-white",
      stroke: "#047857",
    };
  }

  if (pct < 20) {
    return {
      text: "text-rose-400",
      bar: "bg-rose-500",
      track: "bg-white/[0.14]",
      badge: "bg-rose-500 text-white",
      stroke: "#f43f5e",
    };
  }
  if (pct < 50) {
    return {
      text: "text-amber-400",
      bar: "bg-amber-400",
      track: "bg-white/[0.14]",
      badge: "bg-amber-400 text-[#451a03]",
      stroke: "#fbbf24",
    };
  }
  return {
    text: "text-emerald-400",
    bar: "bg-emerald-400",
    track: "bg-white/[0.14]",
    badge: "bg-emerald-500 text-[#052e16]",
    stroke: "#34d399",
  };
}

const AGENT_LOGO_ASSETS: Partial<Record<AiCodingAgentId, { src: string; alt: string; invertBg?: boolean }>> = {
  antigravity: { src: "/assets/ai/antigravity.png", alt: "Antigravity" },
  claude_code: { src: "/assets/ai/claude.png", alt: "Claude Code" },
  codex: { src: "/assets/ai/openai.png", alt: "Codex", invertBg: true },
  copilot: { src: "/icons/macos/github.webp", alt: "GitHub Copilot" },
};

export const AiCodingAgentLogo: React.FC<{ id: AiCodingAgentId; size?: number }> = ({
  id,
  size = 16,
}) => {
  if (id === "cursor") {
    return (
      <svg width={size} height={size} viewBox="0 0 24 24" fill="none" aria-hidden="true" className="shrink-0">
        <path d="M12 2L21 7V17L12 22L3 17V7L12 2Z" fill="#18181b" stroke="#a1a1aa" strokeWidth="1.6" />
        <path d="M12 2V12L21 7M12 12L3 7M12 12V22" stroke="#ffffff" strokeWidth="1.5" strokeLinejoin="round" />
      </svg>
    );
  }
  const asset = AGENT_LOGO_ASSETS[id] || AGENT_LOGO_ASSETS.antigravity!;
  return (
    <img
      src={asset.src}
      alt={asset.alt}
      width={size}
      height={size}
      draggable={false}
      style={{ width: size, height: size }}
      className={`rounded-[4px] object-contain shrink-0 select-none ${asset.invertBg ? "bg-white p-[1px]" : ""}`}
    />
  );
};

interface AiQuotaAgentRowProps {
  agent: AiCodingAgentQuotaStatus;
  activeWindow: QuotaWindowType;
  lang: Language;
  isLight: boolean;
  isPinned: boolean;
  pinSlot?: 1 | 2 | null;
  showPinSlot?: boolean;
  isEditing: boolean;
  isResetting?: boolean;
  confirmResetPending?: boolean;
  editError?: string | null;
  draftLimit: string;
  draftUsed: string;
  draftSyncPercent: string;
  draftResetCountdown: string;
  onDraftLimitChange: (v: string) => void;
  onDraftUsedChange: (v: string) => void;
  onDraftSyncPercentChange: (v: string) => void;
  onDraftResetCountdownChange: (v: string) => void;
  onPin: (id: AiCodingAgentId) => void;
  onResetSession: (id: AiCodingAgentId) => void;
  onHide: (id: AiCodingAgentId) => void;
  onToggleEdit: (agent: AiCodingAgentQuotaStatus) => void;
  onSaveEdit: (id: AiCodingAgentId) => void;
  onResetOverride: (id: AiCodingAgentId) => void;
}

export const AiQuotaAgentRow: React.FC<AiQuotaAgentRowProps> = ({
  agent,
  activeWindow,
  lang,
  isLight,
  isPinned,
  pinSlot = null,
  showPinSlot = false,
  isEditing,
  isResetting = false,
  confirmResetPending = false,
  editError = null,
  draftLimit,
  draftUsed,
  draftSyncPercent,
  draftResetCountdown,
  onDraftLimitChange,
  onDraftUsedChange,
  onDraftSyncPercentChange,
  onDraftResetCountdownChange,
  onPin,
  onResetSession,
  onHide,
  onToggleEdit,
  onSaveEdit,
  onResetOverride,
}) => {
  const rowTone = getQuotaTone(agent.remainingPercent, isLight);
  const rowReset = formatResetCountdown(agent.activeResetInSecs, lang);
  const defaultLimit =
    activeWindow === "weekly"
      ? DEFAULT_AGENT_QUOTA_CONFIG[agent.id].weeklyLimit
      : DEFAULT_AGENT_QUOTA_CONFIG[agent.id].limit;

  const iconBtnHover = isLight
    ? "hover:bg-black/[0.08] text-zinc-700 hover:text-zinc-950"
    : "hover:bg-white/[0.1] text-zinc-400 hover:text-white";
  const inputSurfaceClass = isLight
    ? "bg-white border-black/15 text-zinc-900 focus:border-blue-600"
    : "bg-black/40 border-white/15 text-white focus:border-blue-400";
  const fieldLabelClass = `text-[9.5px] font-medium shrink-0 ${
    isLight ? "text-zinc-700" : "text-zinc-400"
  }`;

  const handleEditKeyDown = (e: React.KeyboardEvent<HTMLInputElement>) => {
    if (e.key === "Enter") {
      e.preventDefault();
      onSaveEdit(agent.id);
    } else if (e.key === "Escape") {
      e.preventDefault();
      e.stopPropagation();
      e.nativeEvent.stopPropagation();
      onToggleEdit(agent);
    }
  };

  return (
    <div
      className={`w-full rounded-[9px] border p-2 flex flex-col gap-1.5 ${
        isLight
          ? "bg-black/[0.035] border-black/[0.08]"
          : "bg-white/[0.04] border-white/[0.06]"
      }`}
    >
      <div className="flex items-center justify-between gap-1.5">
        <div className="flex items-center gap-1.5 min-w-0">
          <AiCodingAgentLogo id={agent.id} size={15} />
          <div className="flex flex-col min-w-0">
            <div className="flex items-center gap-1.5 min-w-0">
              <span
                className={`text-[11.5px] font-semibold truncate ${
                  isLight ? "text-zinc-900" : "text-white"
                }`}
              >
                {agent.name}
              </span>
              <span
                className={`text-[9.5px] px-1.5 py-0.5 rounded shrink-0 ${
                  isLight ? "bg-black/[0.06] text-zinc-600" : "bg-white/[0.06] text-zinc-400"
                }`}
              >
                {agent.windowType === "5h" ? "5h" : tx(lang, "Weekly", "Mingguan")}
              </span>
              {agent.isCalibrated && (
                <span
                  className={`text-[9px] font-medium px-1.5 py-0.5 rounded shrink-0 ${
                    isLight ? "bg-blue-500/12 text-blue-700" : "bg-blue-500/18 text-blue-300"
                  }`}
                  title={tx(
                    lang,
                    "Synced baseline with live token drain",
                    "Tersinkronisasi dengan pengurangan token langsung"
                  )}
                >
                  {tx(lang, "Synced", "Sinkron")}
                </span>
              )}
            </div>
            {(agent.account_label || agent.account_plan) && (
              <span
                className={`text-[9.5px] leading-tight truncate ${
                  isLight ? "text-zinc-600" : "text-zinc-400"
                }`}
                title={[agent.account_label, agent.account_plan].filter(Boolean).join(" · ")}
              >
                {[agent.account_label, agent.account_plan].filter(Boolean).join(" · ")}
              </span>
            )}
          </div>
        </div>
        <div className="flex items-center gap-0.5 shrink-0">
          <span className={`text-[11px] font-bold tabular-nums mr-0.5 ${rowTone.text}`}>
            {agent.remainingPercent}%
          </span>
          <button
            type="button"
            onClick={() => onPin(agent.id)}
            aria-label={tx(lang, `Pin ${agent.name} to taskbar`, `Sematkan ${agent.name} ke taskbar`)}
            aria-pressed={isPinned}
            title={
              showPinSlot && pinSlot
                ? tx(lang, `Pinned to slot ${pinSlot} (click to unpin)`, `Disematkan di baris ${pinSlot} (klik untuk lepas)`)
                : showPinSlot
                ? tx(lang, "Pin to taskbar (up to 2)", "Sematkan ke taskbar (maks. 2)")
                : tx(lang, "Pin to taskbar", "Sematkan ke taskbar")
            }
            className={`inline-flex items-center gap-0.5 p-1.5 rounded cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
              isPinned
                ? isLight
                  ? "text-blue-700 bg-blue-500/12"
                  : "text-blue-400 bg-blue-500/15"
                : iconBtnHover
            }`}
          >
            <Pin size={10} aria-hidden="true" />
            {showPinSlot && pinSlot && (
              <span className="text-[8.5px] font-bold leading-none tabular-nums">{pinSlot}</span>
            )}
          </button>
          <button
            type="button"
            onClick={() => onResetSession(agent.id)}
            disabled={isResetting}
            aria-label={
              confirmResetPending
                ? tx(lang, `Confirm reset local counter for ${agent.name}`, `Konfirmasi reset hitungan lokal ${agent.name}`)
                : tx(lang, `Switch account or reset session usage for ${agent.name}`, `Ganti akun atau reset usage sesi ${agent.name}`)
            }
            title={
              confirmResetPending
                ? tx(lang, "Click again to reset local counter to 0", "Klik lagi untuk reset hitungan lokal ke 0")
                : tx(lang, "Reset session usage (account switch)", "Reset usage sesi (ganti akun)")
            }
            className={`inline-flex items-center gap-1 rounded cursor-pointer disabled:opacity-50 disabled:cursor-not-allowed transition-colors ${TRIGGER_FOCUS_RING} ${
              confirmResetPending
                ? isLight
                  ? "px-1.5 py-1 text-[9.5px] font-semibold bg-rose-500/15 text-rose-700"
                  : "px-1.5 py-1 text-[9.5px] font-semibold bg-rose-500/20 text-rose-300"
                : `p-1.5 ${iconBtnHover}`
            }`}
          >
            <RotateCcw size={10} className={isResetting ? "animate-spin" : ""} aria-hidden="true" />
            {confirmResetPending && <span>{tx(lang, "Reset?", "Reset?")}</span>}
          </button>
          <button
            type="button"
            onClick={() => onToggleEdit(agent)}
            aria-label={tx(lang, `Adjust ${agent.name} quota`, `Atur kuota ${agent.name}`)}
            aria-expanded={isEditing}
            title={tx(lang, "Adjust limit / used", "Atur limit / terpakai")}
            className={`p-1.5 rounded cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
              isEditing
                ? isLight
                  ? "text-zinc-900 bg-black/[0.08]"
                  : "text-white bg-white/[0.12]"
                : iconBtnHover
            }`}
          >
            <SlidersHorizontal size={10} aria-hidden="true" />
          </button>
          <button
            type="button"
            onClick={() => onHide(agent.id)}
            aria-label={tx(lang, `Hide ${agent.name}`, `Sembunyikan ${agent.name}`)}
            title={tx(lang, "Hide from list", "Sembunyikan dari daftar")}
            className={`p-1.5 rounded cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${iconBtnHover}`}
          >
            <EyeOff size={10} aria-hidden="true" />
          </button>
        </div>
      </div>

      <div className={`w-full h-1.5 rounded-full overflow-hidden ${rowTone.track}`}>
        <div className={`h-full rounded-full transition-all ${rowTone.bar}`} style={{ width: `${agent.remainingPercent}%` }} />
      </div>

      <div
        className={`flex items-center justify-between text-[10px] tabular-nums ${
          isLight ? "text-zinc-700" : "text-zinc-400"
        }`}
      >
        <span>
          {agent.isCalibrated
            ? tx(lang, `Left ${agent.remaining}/${agent.limit}`, `Sisa ${agent.remaining}/${agent.limit}`)
            : agent.isManualOverride
            ? tx(lang, `Manual · Left ${agent.remaining}/${agent.limit}`, `Manual · Sisa ${agent.remaining}/${agent.limit}`)
            : (agent.id === "cursor" || agent.id === "copilot") &&
              agent.used === 0 &&
              agent.activeTokens === 0 &&
              agent.installed
            ? tx(lang, "Active (no local logs)", "Aktif (tanpa log lokal)")
            : tx(lang, `Est. ${agent.remaining}/${agent.limit}`, `Est. ${agent.remaining}/${agent.limit}`)}
        </span>
        <span>
          {agent.activeTokens > 0
            ? `${formatCompactTokens(agent.activeTokens)} tok`
            : rowReset || (agent.installed ? tx(lang, "Ready", "Siap") : tx(lang, "Manual", "Manual"))}
          {agent.activeTokens > 0 && rowReset ? ` · ${rowReset}` : ""}
        </span>
      </div>

      {isEditing && (
        <div
          className={`flex flex-col gap-1.5 pt-1.5 border-t ${
            isLight ? "border-black/[0.08]" : "border-white/[0.06]"
          }`}
        >
          <div className="flex items-center gap-1.5">
            <label className={fieldLabelClass} htmlFor={`sync-pct-${agent.id}`}>
              {tx(lang, "Left %", "Sisa %")}
            </label>
            <input
              id={`sync-pct-${agent.id}`}
              type="number"
              min={0}
              max={100}
              value={draftSyncPercent}
              onChange={(e) => {
                onDraftSyncPercentChange(e.target.value);
                if (e.target.value.trim() !== "") onDraftUsedChange("");
              }}
              onKeyDown={handleEditKeyDown}
              placeholder={`${agent.remainingPercent}`}
              aria-label={tx(lang, "Current remaining percentage", "Persentase sisa saat ini")}
              title={tx(
                lang,
                "Match View Usage % (keeps draining live on new prompts/tokens)",
                "Samakan dengan Sisa % di IDE (tetap berkurang langsung saat dipakai)"
              )}
              className={`w-12 h-6 px-1.5 rounded border text-[10.5px] tabular-nums focus-visible:outline-none focus-visible:ring-1 focus-visible:ring-blue-500 ${inputSurfaceClass}`}
            />
            <label className={fieldLabelClass} htmlFor={`sync-reset-${agent.id}`}>
              {tx(lang, "Reset", "Reset")}
            </label>
            <input
              id={`sync-reset-${agent.id}`}
              type="text"
              value={draftResetCountdown}
              onChange={(e) => onDraftResetCountdownChange(e.target.value)}
              onKeyDown={handleEditKeyDown}
              placeholder={activeWindow === "weekly" ? "3d 10h" : "3h 58m"}
              aria-label={tx(lang, "Reset countdown", "Sisa waktu reset")}
              title={tx(
                lang,
                "Optional reset timer (e.g. 3d 10h, 3h 58m, or 45m)",
                "Opsional waktu reset (contoh: 3d 10h, 3h 58m, atau 45m)"
              )}
              className={`flex-1 min-w-[68px] h-6 px-1.5 rounded border text-[10.5px] tabular-nums focus-visible:outline-none focus-visible:ring-1 focus-visible:ring-blue-500 ${inputSurfaceClass}`}
            />
          </div>

          <div className="flex items-center gap-1">
            <label className={fieldLabelClass} htmlFor={`max-limit-${agent.id}`}>
              {tx(lang, "Max", "Maks")}
            </label>
            <input
              id={`max-limit-${agent.id}`}
              type="number"
              min={1}
              value={draftLimit}
              onChange={(e) => onDraftLimitChange(e.target.value)}
              onKeyDown={handleEditKeyDown}
              placeholder={String(defaultLimit)}
              aria-label={tx(lang, "Quota limit", "Batas kuota")}
              className={`w-[52px] h-6 px-1.5 rounded border text-[10.5px] tabular-nums focus-visible:outline-none focus-visible:ring-1 focus-visible:ring-blue-500 ${inputSurfaceClass}`}
              title={tx(lang, "Quota limit", "Batas kuota")}
            />
            <label className={fieldLabelClass} htmlFor={`manual-used-${agent.id}`}>
              {tx(lang, "Used", "Pakai")}
            </label>
            <input
              id={`manual-used-${agent.id}`}
              type="number"
              min={0}
              value={draftUsed}
              onChange={(e) => {
                onDraftUsedChange(e.target.value);
                if (e.target.value.trim() !== "") {
                  onDraftSyncPercentChange("");
                  onDraftResetCountdownChange("");
                }
              }}
              onKeyDown={handleEditKeyDown}
              placeholder={tx(lang, "Auto", "Otomatis")}
              aria-label={tx(lang, "Manual used count", "Terpakai manual")}
              className={`w-[54px] h-6 px-1.5 rounded border text-[10.5px] tabular-nums focus-visible:outline-none focus-visible:ring-1 focus-visible:ring-blue-500 ${inputSurfaceClass}`}
              title={tx(lang, "Manual used count (blank = auto)", "Terpakai manual (kosong = otomatis)")}
            />
            <div className="flex items-center gap-1 ml-auto shrink-0">
              <button
                type="button"
                onClick={() => onSaveEdit(agent.id)}
                className={`px-2 h-6 rounded bg-blue-600 hover:bg-blue-500 text-[10px] font-medium text-white cursor-pointer ${TRIGGER_FOCUS_RING}`}
              >
                {tx(lang, "Save", "Simpan")}
              </button>
              <button
                type="button"
                onClick={() => onResetOverride(agent.id)}
                className={`px-1.5 h-6 rounded text-[10px] cursor-pointer ${TRIGGER_FOCUS_RING} ${
                  isLight
                    ? "bg-black/[0.07] hover:bg-black/[0.12] text-zinc-700"
                    : "bg-white/[0.08] hover:bg-white/[0.15] text-zinc-300"
                }`}
              >
                {tx(lang, "Reset", "Reset")}
              </button>
            </div>
          </div>
          {editError && (
            <p
              role="alert"
              className={`text-[9.5px] leading-tight ${isLight ? "text-rose-700" : "text-rose-300"}`}
            >
              {editError}
            </p>
          )}
        </div>
      )}
    </div>
  );
};

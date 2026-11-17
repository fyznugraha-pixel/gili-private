import type { AiCodingAgentId } from "./aiQuotaModuleService";

export interface QuotaCalibrationAnchor {
  remainingPercent: number;
  baselineTurns: number;
  baselineTokens: number;
  calibratedAtMs: number;
  resetAtMs?: number;
  accountId?: string;
  baselineSessionStartSecs?: number;
}

export const AGENT_WINDOW_TOKEN_BUDGET: Record<
  AiCodingAgentId,
  { window5h: number; weekly: number }
> = {
  antigravity: { window5h: 20_000_000, weekly: 130_000_000 },
  claude_code: { window5h: 12_000_000, weekly: 80_000_000 },
  cursor: { window5h: 10_000_000, weekly: 70_000_000 },
  codex: { window5h: 15_000_000, weekly: 90_000_000 },
  copilot: { window5h: 10_000_000, weekly: 65_000_000 },
};

const MAX_RESET_WINDOW_SECS = 30 * 86400;

/**
 * Parses human countdown text such as "3d 10h", "3h 58m", "3 hari 2 jam",
 * "30 detik", "45m", or plain minutes "90" into seconds.
 */
export function parseResetCountdownInput(raw: string): number | null {
  const cleaned = raw.trim().toLowerCase();
  if (!cleaned) return null;

  if (/^\d+$/.test(cleaned)) {
    const mins = Number(cleaned);
    if (!Number.isFinite(mins) || mins <= 0) return null;
    return Math.min(MAX_RESET_WINDOW_SECS, Math.round(mins * 60));
  }

  // Indonesian strings use "j"/"jam" for hours and "h"/"hari" for days
  const hasIndonesianHour = /\b\d+(?:[.,]\d+)?\s*(?:jam|j)\b/.test(cleaned);
  let totalSecs = 0;
  let matched = false;
  const unitRe =
    /(\d+(?:[.,]\d+)?)\s*(hari|days?|jam|hours?|hrs?|menit|mins?|minutes?|detik|secs?|seconds?|[dhjms])\b/g;
  let match: RegExpExecArray | null;

  while ((match = unitRe.exec(cleaned)) !== null) {
    const amount = Number(match[1].replace(",", "."));
    const unit = match[2];
    if (!Number.isFinite(amount) || amount < 0) continue;
    matched = true;
    if (unit === "hari" || unit === "day" || unit === "days" || unit === "d" || (unit === "h" && hasIndonesianHour)) {
      totalSecs += amount * 86400;
    } else if (unit === "jam" || unit === "hour" || unit === "hours" || unit === "hr" || unit === "hrs" || unit === "h" || unit === "j") {
      totalSecs += amount * 3600;
    } else if (unit === "menit" || unit === "min" || unit === "mins" || unit === "minute" || unit === "minutes" || unit === "m") {
      totalSecs += amount * 60;
    } else if (unit === "detik" || unit === "sec" || unit === "secs" || unit === "second" || unit === "seconds" || unit === "s") {
      totalSecs += amount;
    }
  }

  const leftover = cleaned.replace(unitRe, "").replace(/[,+\s]+/g, "");
  if (!matched || leftover.length > 0 || totalSecs <= 0) return null;
  return Math.min(MAX_RESET_WINDOW_SECS, Math.round(totalSecs));
}

export function validateResetCountdownDraft(raw: string): boolean {
  return raw.trim() === "" || parseResetCountdownInput(raw) !== null;
}

export function normalizeCalibrationAnchor(
  raw: unknown
): QuotaCalibrationAnchor | undefined {
  if (!raw || typeof raw !== "object") return undefined;
  const obj = raw as Record<string, unknown>;
  const pct = Number(obj.remainingPercent);
  const calibratedAtMs = Number(obj.calibratedAtMs);
  if (!Number.isFinite(pct) || !Number.isFinite(calibratedAtMs) || calibratedAtMs <= 0) {
    return undefined;
  }
  const baselineTurns = Math.max(0, Math.round(Number(obj.baselineTurns) || 0));
  const baselineTokens = Math.max(0, Math.round(Number(obj.baselineTokens) || 0));
  const rawResetAt = Number(obj.resetAtMs);
  const resetAtMs =
    Number.isFinite(rawResetAt) && rawResetAt > calibratedAtMs
      ? Math.round(rawResetAt)
      : undefined;
  const accountId =
    typeof obj.accountId === "string" && obj.accountId.trim().length > 0
      ? obj.accountId.trim()
      : undefined;
  const rawSessStart = Number(obj.baselineSessionStartSecs);
  const baselineSessionStartSecs =
    Number.isFinite(rawSessStart) && rawSessStart > 0
      ? Math.round(rawSessStart)
      : undefined;

  return {
    remainingPercent: Math.max(0, Math.min(100, Math.round(pct))),
    baselineTurns,
    baselineTokens,
    calibratedAtMs: Math.round(calibratedAtMs),
    ...(resetAtMs !== undefined ? { resetAtMs } : {}),
    ...(accountId !== undefined ? { accountId } : {}),
    ...(baselineSessionStartSecs !== undefined ? { baselineSessionStartSecs } : {}),
  };
}

export interface CalibratedQuotaResult {
  expired: boolean;
  remainingPercent: number;
  remaining: number;
  used: number;
  activeResetInSecs?: number;
}

export function computeCombinedDrainPercent(params: {
  turns: number;
  tokens: number;
  limit: number;
  defaultLimit: number;
  tokenBudget: number;
}): { turnDrainPct: number; tokenDrainPct: number; drainPct: number } {
  const { turns, tokens, limit, defaultLimit, tokenBudget } = params;
  const limitRatio = defaultLimit > 0 ? limit / defaultLimit : 1;
  const scaledTokenBudget = Math.max(1, tokenBudget * limitRatio);
  const turnDrainPct = limit > 0 ? (Math.max(0, turns) / limit) * 100 : 0;
  const tokenDrainPct = (Math.max(0, tokens) / scaledTokenBudget) * 100;
  return {
    turnDrainPct,
    tokenDrainPct,
    drainPct: Math.max(0, Math.max(turnDrainPct, tokenDrainPct)),
  };
}

export function computeCalibratedWindowQuota(params: {
  anchor: QuotaCalibrationAnchor;
  currentTurns: number;
  currentTokens: number;
  limit: number;
  defaultLimit: number;
  tokenBudget: number;
  nowMs: number;
  currentSessionStartSecs?: number | null;
}): CalibratedQuotaResult {
  const {
    anchor,
    currentTurns,
    currentTokens,
    limit,
    defaultLimit,
    tokenBudget,
    nowMs,
    currentSessionStartSecs,
  } = params;

  if (anchor.resetAtMs !== undefined && nowMs >= anchor.resetAtMs) {
    return {
      expired: true,
      remainingPercent: 100,
      remaining: limit,
      used: 0,
      activeResetInSecs: 0,
    };
  }

  // Rolling windows can shrink as old turns expire; only treat a drop as fresh usage after an explicit session reset.
  const hasNewerSessionReset =
    typeof currentSessionStartSecs === "number" &&
    currentSessionStartSecs > 0 &&
    (anchor.baselineSessionStartSecs
      ? currentSessionStartSecs > anchor.baselineSessionStartSecs
      : currentSessionStartSecs * 1000 > anchor.calibratedAtMs);

  const deltaTurns = hasNewerSessionReset
    ? currentTurns
    : Math.max(0, currentTurns - anchor.baselineTurns);
  const deltaTokens = hasNewerSessionReset
    ? currentTokens
    : Math.max(0, currentTokens - anchor.baselineTokens);

  const { drainPct } = computeCombinedDrainPercent({
    turns: deltaTurns,
    tokens: deltaTokens,
    limit,
    defaultLimit,
    tokenBudget,
  });

  const remainingPercent = Math.max(
    0,
    Math.min(100, Math.round(anchor.remainingPercent - drainPct))
  );
  const remaining = Math.max(
    0,
    Math.min(limit, Math.round((remainingPercent / 100) * limit))
  );
  const used = Math.max(0, limit - remaining);
  const activeResetInSecs =
    anchor.resetAtMs !== undefined
      ? Math.max(0, Math.ceil((anchor.resetAtMs - nowMs) / 1000))
      : undefined;

  return {
    expired: false,
    remainingPercent,
    remaining,
    used,
    activeResetInSecs,
  };
}

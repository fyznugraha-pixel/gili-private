import { invoke } from "@tauri-apps/api/core";
import {
  AGENT_WINDOW_TOKEN_BUDGET,
  QuotaCalibrationAnchor,
  computeCalibratedWindowQuota,
  computeCombinedDrainPercent,
  normalizeCalibrationAnchor,
  parseResetCountdownInput,
  validateResetCountdownDraft,
} from "./aiQuotaCalibration";

export type { QuotaCalibrationAnchor };
export { parseResetCountdownInput, validateResetCountdownDraft };

export type AiCodingAgentId =
  | "antigravity"
  | "claude_code"
  | "cursor"
  | "codex"
  | "copilot";

export type QuotaWindowType = "5h" | "weekly";

export interface LocalAiAgentTelemetry {
  id: AiCodingAgentId;
  name: string;
  installed: boolean;
  window_5h_turns: number;
  window_5h_tokens: number;
  window_7d_turns?: number;
  window_7d_tokens?: number;
  today_turns: number;
  today_tokens: number;
  window_reset_in_secs: number | null;
  window_7d_reset_in_secs?: number | null;
  last_active_ms: number | null;
  account_id?: string | null;
  account_label?: string | null;
  account_plan?: string | null;
  session_started_at_secs?: number | null;
}

export interface AgentQuotaOverride {
  customLimit?: number;
  manualUsedOverride?: number;
  customWeeklyLimit?: number;
  manualWeeklyUsedOverride?: number;
  calibration5h?: QuotaCalibrationAnchor;
  calibrationWeekly?: QuotaCalibrationAnchor;
}

export interface AiQuotaModulePreferences {
  pinnedAgentId: "auto" | AiCodingAgentId;
  pinnedAgentIds?: AiCodingAgentId[];
  pillCount?: 1 | 2;
  activeWindow?: QuotaWindowType;
  hiddenAgents?: AiCodingAgentId[];
  shownAgents?: AiCodingAgentId[];
  lastAccountIds?: Partial<Record<AiCodingAgentId, string>>;
  overrides: Partial<Record<AiCodingAgentId, AgentQuotaOverride>>;
}

export interface AiCodingAgentQuotaStatus extends LocalAiAgentTelemetry {
  shortName: string;
  windowType: QuotaWindowType;
  limit: number;
  used: number;
  remaining: number;
  remainingPercent: number;
  activeTokens: number;
  activeResetInSecs: number | null;
  isManualOverride: boolean;
  isCalibrated?: boolean;
  calibratedAtMs?: number | null;
  visible: boolean;
}

const PREFS_STORAGE_KEY = "gili_ai_quota_module_prefs_v1";

export const DEFAULT_AGENT_QUOTA_CONFIG: Record<
  AiCodingAgentId,
  { name: string; shortName: string; limit: number; weeklyLimit: number }
> = {
  antigravity: { name: "Antigravity", shortName: "Antigravity", limit: 150, weeklyLimit: 1000 },
  claude_code: { name: "Claude Code", shortName: "Claude", limit: 45, weeklyLimit: 350 },
  cursor: { name: "Cursor", shortName: "Cursor", limit: 50, weeklyLimit: 500 },
  codex: { name: "Codex", shortName: "Codex", limit: 60, weeklyLimit: 400 },
  copilot: { name: "GitHub Copilot", shortName: "Copilot", limit: 40, weeklyLimit: 300 },
};

const ALL_AGENT_IDS: AiCodingAgentId[] = [
  "antigravity",
  "claude_code",
  "cursor",
  "codex",
  "copilot",
];

function normalizeAgentList(raw: unknown): AiCodingAgentId[] {
  if (!Array.isArray(raw)) return [];
  const seen = new Set<AiCodingAgentId>();
  for (const item of raw) {
    if (typeof item === "string" && ALL_AGENT_IDS.includes(item as AiCodingAgentId)) {
      seen.add(item as AiCodingAgentId);
    }
  }
  return Array.from(seen);
}

function resolvePinnedAgentIds(
  rawList: unknown,
  legacyPinned: "auto" | AiCodingAgentId
): AiCodingAgentId[] {
  const fromList = normalizeAgentList(rawList);
  const base =
    fromList.length > 0
      ? fromList
      : legacyPinned !== "auto" && ALL_AGENT_IDS.includes(legacyPinned)
        ? [legacyPinned]
        : [];
  return base.slice(0, 2);
}

function normalizeOverridesMap(
  raw: unknown
): Partial<Record<AiCodingAgentId, AgentQuotaOverride>> {
  if (!raw || typeof raw !== "object") return {};
  const out: Partial<Record<AiCodingAgentId, AgentQuotaOverride>> = {};
  for (const id of ALL_AGENT_IDS) {
    const item = (raw as Record<string, unknown>)[id];
    if (!item || typeof item !== "object") continue;
    const obj = item as Record<string, unknown>;
    const normalized: AgentQuotaOverride = {};
    if (typeof obj.customLimit === "number" && Number.isFinite(obj.customLimit) && obj.customLimit > 0) {
      normalized.customLimit = Math.round(obj.customLimit);
    }
    if (typeof obj.manualUsedOverride === "number" && Number.isFinite(obj.manualUsedOverride) && obj.manualUsedOverride >= 0) {
      normalized.manualUsedOverride = Math.round(obj.manualUsedOverride);
    }
    if (typeof obj.customWeeklyLimit === "number" && Number.isFinite(obj.customWeeklyLimit) && obj.customWeeklyLimit > 0) {
      normalized.customWeeklyLimit = Math.round(obj.customWeeklyLimit);
    }
    if (typeof obj.manualWeeklyUsedOverride === "number" && Number.isFinite(obj.manualWeeklyUsedOverride) && obj.manualWeeklyUsedOverride >= 0) {
      normalized.manualWeeklyUsedOverride = Math.round(obj.manualWeeklyUsedOverride);
    }
    const cal5h = normalizeCalibrationAnchor(obj.calibration5h);
    if (cal5h) normalized.calibration5h = cal5h;
    const calWeekly = normalizeCalibrationAnchor(obj.calibrationWeekly);
    if (calWeekly) normalized.calibrationWeekly = calWeekly;

    if (Object.keys(normalized).length > 0) {
      out[id] = normalized;
    }
  }
  return out;
}

export function loadAiQuotaPreferences(): AiQuotaModulePreferences {
  try {
    const raw = localStorage.getItem(PREFS_STORAGE_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      const legacyPinned =
        parsed?.pinnedAgentId === "auto" || ALL_AGENT_IDS.includes(parsed?.pinnedAgentId)
          ? parsed.pinnedAgentId
          : "auto";
      const hiddenAgents = normalizeAgentList(parsed?.hiddenAgents);
      const hiddenSet = new Set(hiddenAgents);
      const pinnedAgentIds = resolvePinnedAgentIds(parsed?.pinnedAgentIds, legacyPinned).filter(
        (id) => !hiddenSet.has(id)
      );
      const pillCount: 1 | 2 = parsed?.pillCount === 2 ? 2 : 1;
      const activeWindow: QuotaWindowType =
        parsed?.activeWindow === "weekly" ? "weekly" : "5h";
      const shownAgents = normalizeAgentList(parsed?.shownAgents).filter((id) => !hiddenSet.has(id));
      const lastAccountIds = normalizeLastAccountIds(parsed?.lastAccountIds);
      return {
        pinnedAgentId: pinnedAgentIds[0] ?? "auto",
        pinnedAgentIds,
        pillCount,
        activeWindow,
        hiddenAgents,
        shownAgents,
        lastAccountIds,
        overrides: normalizeOverridesMap(parsed?.overrides),
      };
    }
  } catch { }
  return {
    pinnedAgentId: "auto",
    pinnedAgentIds: [],
    pillCount: 1,
    activeWindow: "5h",
    hiddenAgents: [],
    shownAgents: [],
    lastAccountIds: {},
    overrides: {},
  };
}

function normalizeLastAccountIds(
  raw: unknown
): Partial<Record<AiCodingAgentId, string>> {
  if (!raw || typeof raw !== "object") return {};
  const out: Partial<Record<AiCodingAgentId, string>> = {};
  for (const id of ALL_AGENT_IDS) {
    const val = (raw as Record<string, unknown>)[id];
    if (typeof val === "string" && val.trim().length > 0) {
      out[id] = val.trim();
    }
  }
  return out;
}

export function saveAiQuotaPreferences(
  prefs: AiQuotaModulePreferences
): AiQuotaModulePreferences {
  const hiddenAgents = normalizeAgentList(prefs.hiddenAgents);
  const hiddenSet = new Set(hiddenAgents);
  const shownAgents = normalizeAgentList(prefs.shownAgents).filter((id) => !hiddenSet.has(id));
  const pillCount: 1 | 2 = prefs.pillCount === 2 ? 2 : 1;
  const maxPins = pillCount === 2 ? 2 : 1;
  const pinnedAgentIds = resolvePinnedAgentIds(prefs.pinnedAgentIds, prefs.pinnedAgentId)
    .filter((id) => !hiddenSet.has(id))
    .slice(0, maxPins);
  const normalized: AiQuotaModulePreferences = {
    pinnedAgentId: pinnedAgentIds[0] ?? "auto",
    pinnedAgentIds,
    pillCount,
    activeWindow: prefs.activeWindow === "weekly" ? "weekly" : "5h",
    hiddenAgents,
    shownAgents,
    lastAccountIds: normalizeLastAccountIds(prefs.lastAccountIds),
    overrides: normalizeOverridesMap(prefs.overrides),
  };
  try {
    localStorage.setItem(PREFS_STORAGE_KEY, JSON.stringify(normalized));
  } catch { }
  return normalized;
}

export function pinAgentInPrefs(
  agentId: AiCodingAgentId,
  prefs: AiQuotaModulePreferences
): AiQuotaModulePreferences {
  const pillCount: 1 | 2 = prefs.pillCount === 2 ? 2 : 1;
  const current = resolvePinnedAgentIds(prefs.pinnedAgentIds, prefs.pinnedAgentId);
  let nextPins: AiCodingAgentId[];

  if (pillCount === 1) {
    nextPins = current[0] === agentId ? [] : [agentId];
  } else if (current.includes(agentId)) {
    nextPins = current.filter((id) => id !== agentId);
  } else if (current.length < 2) {
    nextPins = [...current, agentId];
  } else {
    nextPins = [current[1], agentId];
  }

  return {
    ...prefs,
    pinnedAgentId: nextPins[0] ?? "auto",
    pinnedAgentIds: nextPins,
  };
}

export function isAgentVisible(
  agent: { id: AiCodingAgentId; installed: boolean },
  prefs: AiQuotaModulePreferences
): boolean {
  if (prefs.hiddenAgents?.includes(agent.id)) return false;
  if (prefs.shownAgents?.includes(agent.id)) return true;
  return agent.installed;
}

export function toggleAgentVisibility(
  agent: { id: AiCodingAgentId; installed: boolean },
  prefs: AiQuotaModulePreferences
): AiQuotaModulePreferences {
  const currentlyVisible = isAgentVisible(agent, prefs);
  const nextHidden = (prefs.hiddenAgents || []).filter((id) => id !== agent.id);
  const nextShown = (prefs.shownAgents || []).filter((id) => id !== agent.id);
  let nextPins = resolvePinnedAgentIds(prefs.pinnedAgentIds, prefs.pinnedAgentId);

  if (currentlyVisible) {
    nextHidden.push(agent.id);
    nextPins = nextPins.filter((id) => id !== agent.id);
  } else if (!agent.installed) {
    nextShown.push(agent.id);
  }

  return {
    ...prefs,
    pinnedAgentId: nextPins[0] ?? "auto",
    pinnedAgentIds: nextPins,
    hiddenAgents: nextHidden,
    shownAgents: nextShown,
  };
}

export function computeAgentQuotaStatuses(
  telemetry: LocalAiAgentTelemetry[],
  prefs: AiQuotaModulePreferences = loadAiQuotaPreferences(),
  nowMs = Date.now()
): {
  agents: AiCodingAgentQuotaStatus[];
  primary: AiCodingAgentQuotaStatus;
  displayAgents: AiCodingAgentQuotaStatus[];
  pillCount: 1 | 2;
  activeWindow: QuotaWindowType;
} {
  const activeWindow: QuotaWindowType = prefs.activeWindow === "weekly" ? "weekly" : "5h";
  const byId = new Map<AiCodingAgentId, LocalAiAgentTelemetry>(
    telemetry.map((t) => [t.id, t])
  );

  const agents: AiCodingAgentQuotaStatus[] = ALL_AGENT_IDS.map((id) => {
    const defaults = DEFAULT_AGENT_QUOTA_CONFIG[id];
    const row = byId.get(id) ?? {
      id,
      name: defaults.name,
      installed: false,
      window_5h_turns: 0,
      window_5h_tokens: 0,
      window_7d_turns: 0,
      window_7d_tokens: 0,
      today_turns: 0,
      today_tokens: 0,
      window_reset_in_secs: null,
      window_7d_reset_in_secs: null,
      last_active_ms: null,
    };

    const ov = prefs.overrides?.[id];
    const defaultWindowLimit =
      activeWindow === "weekly" ? defaults.weeklyLimit : defaults.limit;
    const limit =
      activeWindow === "weekly"
        ? typeof ov?.customWeeklyLimit === "number" && ov.customWeeklyLimit > 0
          ? Math.round(ov.customWeeklyLimit)
          : defaults.weeklyLimit
        : typeof ov?.customLimit === "number" && ov.customLimit > 0
          ? Math.round(ov.customLimit)
          : defaults.limit;

    const detectedUsed =
      activeWindow === "weekly" ? (row.window_7d_turns ?? row.today_turns) : row.window_5h_turns;
    const activeTokens =
      activeWindow === "weekly" ? (row.window_7d_tokens ?? row.today_tokens) : row.window_5h_tokens;
    const telemetryResetSecs =
      activeWindow === "weekly"
        ? (row.window_7d_reset_in_secs ?? null)
        : (row.window_reset_in_secs ?? null);

    const anchor = activeWindow === "weekly" ? ov?.calibrationWeekly : ov?.calibration5h;
    const anchorMatchesAccount =
      !anchor?.accountId || !row.account_id || anchor.accountId === row.account_id;

    const rawManualUsed =
      activeWindow === "weekly" ? ov?.manualWeeklyUsedOverride : ov?.manualUsedOverride;
    const isManualOverride =
      typeof rawManualUsed === "number" && rawManualUsed >= 0;

    const tokenBudget =
      activeWindow === "weekly"
        ? AGENT_WINDOW_TOKEN_BUDGET[id].weekly
        : AGENT_WINDOW_TOKEN_BUDGET[id].window5h;
    const { tokenDrainPct } = computeCombinedDrainPercent({
      turns: detectedUsed,
      tokens: activeTokens,
      limit,
      defaultLimit: defaultWindowLimit,
      tokenBudget,
    });
    const tokenEquivalentUsed = Math.round((tokenDrainPct / 100) * limit);

    let used = Math.max(detectedUsed, tokenEquivalentUsed);
    let remaining = Math.max(0, limit - used);
    let remainingPercent =
      limit > 0 ? Math.max(0, Math.min(100, Math.round((remaining / limit) * 100))) : 0;
    let activeResetInSecs: number | null = telemetryResetSecs;
    let isCalibrated = false;
    let calibratedAtMs: number | null = null;

    if (anchor && anchorMatchesAccount) {
      const cal = computeCalibratedWindowQuota({
        anchor,
        currentTurns: detectedUsed,
        currentTokens: activeTokens,
        limit,
        defaultLimit: defaultWindowLimit,
        tokenBudget,
        nowMs,
        currentSessionStartSecs: row.session_started_at_secs,
      });
      used = cal.used;
      remaining = cal.remaining;
      remainingPercent = cal.remainingPercent;
      if (cal.expired) {
        activeResetInSecs = null;
        isCalibrated = false;
        calibratedAtMs = null;
      } else {
        activeResetInSecs =
          cal.activeResetInSecs !== undefined ? cal.activeResetInSecs : telemetryResetSecs;
        isCalibrated = true;
        calibratedAtMs = anchor.calibratedAtMs;
      }
    } else if (isManualOverride) {
      used = Math.round(rawManualUsed!);
      remaining = Math.max(0, limit - used);
      remainingPercent =
        limit > 0 ? Math.max(0, Math.min(100, Math.round((remaining / limit) * 100))) : 0;
    }

    return {
      ...row,
      name: row.name || defaults.name,
      shortName: defaults.shortName,
      windowType: activeWindow,
      limit,
      used,
      remaining,
      remainingPercent,
      activeTokens,
      activeResetInSecs,
      isManualOverride: !isCalibrated && isManualOverride,
      isCalibrated,
      calibratedAtMs,
      visible: isAgentVisible({ id, installed: row.installed }, prefs),
    };
  });

  const pillCount: 1 | 2 = prefs.pillCount === 2 ? 2 : 1;
  const visibleSorted = agents
    .filter((a) => a.visible)
    .sort((a, b) => (b.last_active_ms ?? 0) - (a.last_active_ms ?? 0));
  const installedSorted = agents
    .filter((a) => a.installed)
    .sort((a, b) => (b.last_active_ms ?? 0) - (a.last_active_ms ?? 0));

  const pinnedIds = resolvePinnedAgentIds(prefs.pinnedAgentIds, prefs.pinnedAgentId);
  const visibleDisplay: AiCodingAgentQuotaStatus[] = [];
  for (const id of pinnedIds) {
    const found = agents.find((a) => a.id === id && a.visible);
    if (found && !visibleDisplay.some((x) => x.id === found.id)) {
      visibleDisplay.push(found);
    }
  }
  for (const cand of visibleSorted) {
    if (visibleDisplay.length >= pillCount) break;
    if (!visibleDisplay.some((x) => x.id === cand.id)) {
      visibleDisplay.push(cand);
    }
  }

  const displayAgents =
    visibleDisplay.length > 0
      ? visibleDisplay.slice(0, pillCount)
      : [installedSorted[0] ?? agents[0]];
  const primary = displayAgents[0];

  return { agents, primary, displayAgents, pillCount, activeWindow };
}

export function clearManualUsedOverridesForAgent(
  agentId: AiCodingAgentId,
  prefs: AiQuotaModulePreferences
): AiQuotaModulePreferences {
  const currentOv = prefs.overrides?.[agentId];
  if (!currentOv) return prefs;
  const nextOv: AgentQuotaOverride = { ...currentOv };
  delete nextOv.manualUsedOverride;
  delete nextOv.manualWeeklyUsedOverride;
  delete nextOv.calibration5h;
  delete nextOv.calibrationWeekly;
  const nextOverrides = { ...prefs.overrides };
  if (Object.keys(nextOv).length === 0) {
    delete nextOverrides[agentId];
  } else {
    nextOverrides[agentId] = nextOv;
  }
  return { ...prefs, overrides: nextOverrides };
}

export function applyAgentQuotaEdit(params: {
  agent: Pick<
    AiCodingAgentQuotaStatus,
    | "id"
    | "account_id"
    | "remainingPercent"
    | "window_5h_turns"
    | "window_5h_tokens"
    | "window_7d_turns"
    | "window_7d_tokens"
    | "today_turns"
    | "today_tokens"
    | "session_started_at_secs"
  >;
  activeWindow: QuotaWindowType;
  prefs: AiQuotaModulePreferences;
  draftSyncPercent: string;
  draftResetCountdown: string;
  draftLimit: string;
  draftUsed: string;
  initialDraftSyncPercent?: string;
  initialDraftResetCountdown?: string;
  nowMs?: number;
}): AiQuotaModulePreferences {
  const {
    agent,
    activeWindow,
    prefs,
    draftSyncPercent,
    draftResetCountdown,
    draftLimit,
    draftUsed,
    initialDraftSyncPercent,
    initialDraftResetCountdown,
    nowMs = Date.now(),
  } = params;

  const limitNum = Number(draftLimit.trim());
  const nextLimit = Number.isFinite(limitNum) && limitNum > 0 ? Math.round(limitNum) : undefined;

  const trimmedPct = draftSyncPercent.trim().replace(/%$/, "");
  const parsedPct = trimmedPct === "" ? undefined : Number(trimmedPct);
  const hasSyncPct = parsedPct !== undefined && Number.isFinite(parsedPct);

  const trimmedReset = draftResetCountdown.trim();
  const resetSecs = parseResetCountdownInput(draftResetCountdown);
  const resetAtMs = resetSecs !== null ? nowMs + resetSecs * 1000 : undefined;
  const resetInvalid = trimmedReset !== "" && resetSecs === null;

  const trimmedUsed = draftUsed.trim();
  const parsedUsed =
    trimmedUsed === "" ? undefined : Math.max(0, Number(trimmedUsed));

  const baselineTurns =
    activeWindow === "weekly"
      ? (agent.window_7d_turns ?? agent.today_turns ?? 0)
      : (agent.window_5h_turns ?? 0);
  const baselineTokens =
    activeWindow === "weekly"
      ? (agent.window_7d_tokens ?? agent.today_tokens ?? 0)
      : (agent.window_5h_tokens ?? 0);

  const prevOv = prefs.overrides?.[agent.id] || {};
  const nextOv: AgentQuotaOverride = { ...prevOv };
  const isWeekly = activeWindow === "weekly";
  const existingCal = isWeekly ? prevOv.calibrationWeekly : prevOv.calibration5h;
  const existingManualUsed = isWeekly ? prevOv.manualWeeklyUsedOverride : prevOv.manualUsedOverride;

  if (isWeekly) nextOv.customWeeklyLimit = nextLimit;
  else nextOv.customLimit = nextLimit;

  const syncUnchanged =
    existingCal !== undefined &&
    trimmedUsed === "" &&
    initialDraftSyncPercent !== undefined &&
    initialDraftResetCountdown !== undefined &&
    trimmedPct === initialDraftSyncPercent.trim().replace(/%$/, "") &&
    trimmedReset === initialDraftResetCountdown.trim();

  let nextCal: QuotaCalibrationAnchor | undefined;
  let nextManualUsed: number | undefined;
    if (syncUnchanged) {
      nextCal = existingCal;
    } else if (resetInvalid && !hasSyncPct && trimmedUsed === "") {
      nextCal = existingCal;
      nextManualUsed = existingManualUsed;
    } else if (hasSyncPct || resetAtMs !== undefined) {
      const targetPct = hasSyncPct
        ? Math.max(0, Math.min(100, Math.round(parsedPct!)))
        : agent.remainingPercent;
      const sessStart =
        typeof agent.session_started_at_secs === "number" && agent.session_started_at_secs > 0
          ? Math.round(agent.session_started_at_secs)
          : undefined;
      nextCal = {
        remainingPercent: targetPct,
        baselineTurns,
        baselineTokens,
        calibratedAtMs: nowMs,
        ...(resetAtMs !== undefined ? { resetAtMs } : {}),
        ...(agent.account_id ? { accountId: agent.account_id } : {}),
        ...(sessStart !== undefined ? { baselineSessionStartSecs: sessStart } : {}),
      };
    } else if (parsedUsed !== undefined && Number.isFinite(parsedUsed)) {
      nextManualUsed = Math.round(parsedUsed);
    }

    if (isWeekly) {
      if (nextCal) nextOv.calibrationWeekly = nextCal;
      else delete nextOv.calibrationWeekly;
      if (nextManualUsed !== undefined) nextOv.manualWeeklyUsedOverride = nextManualUsed;
      else delete nextOv.manualWeeklyUsedOverride;
    } else {
      if (nextCal) nextOv.calibration5h = nextCal;
      else delete nextOv.calibration5h;
      if (nextManualUsed !== undefined) nextOv.manualUsedOverride = nextManualUsed;
      else delete nextOv.manualUsedOverride;
    }

    return {
      ...prefs,
      overrides: { ...prefs.overrides, [agent.id]: nextOv },
    };
  }

  export function reconcileAccountOverrides(
    telemetry: LocalAiAgentTelemetry[],
    prefs: AiQuotaModulePreferences,
    nowMs = Date.now()
  ): { prefs: AiQuotaModulePreferences; changed: boolean } {
    const prevAccounts = { ...(prefs.lastAccountIds || {}) };
    let working = prefs;
    let changed = false;

    const acctByAgent = new Map<AiCodingAgentId, string>();
    for (const row of telemetry) {
      const acctId = typeof row.account_id === "string" ? row.account_id.trim() : "";
      if (!acctId) continue;
      acctByAgent.set(row.id, acctId);
      const prevId = prevAccounts[row.id];
      if (prevId && prevId !== acctId) {
        working = clearManualUsedOverridesForAgent(row.id, working);
        changed = true;
      }
      if (prevId !== acctId) {
        prevAccounts[row.id] = acctId;
        changed = true;
      }
    }

    for (const id of ALL_AGENT_IDS) {
      const ov = working.overrides?.[id];
      if (!ov) continue;
      const activeAcct = acctByAgent.get(id);
      const exp5h =
        (ov.calibration5h?.resetAtMs !== undefined && nowMs >= ov.calibration5h.resetAtMs) ||
        Boolean(ov.calibration5h?.accountId && activeAcct && ov.calibration5h.accountId !== activeAcct);
      const expWeekly =
        (ov.calibrationWeekly?.resetAtMs !== undefined && nowMs >= ov.calibrationWeekly.resetAtMs) ||
        Boolean(
          ov.calibrationWeekly?.accountId && activeAcct && ov.calibrationWeekly.accountId !== activeAcct
        );
      if (exp5h || expWeekly) {
        const nextOv: AgentQuotaOverride = { ...ov };
        if (exp5h) delete nextOv.calibration5h;
        if (expWeekly) delete nextOv.calibrationWeekly;
        const nextOverrides = { ...working.overrides };
        if (Object.keys(nextOv).length === 0) delete nextOverrides[id];
        else nextOverrides[id] = nextOv;
        working = { ...working, overrides: nextOverrides };
        changed = true;
      }
    }

    if (!changed) {
      return { prefs, changed: false };
    }
    const saved = saveAiQuotaPreferences({
      ...working,
      lastAccountIds: prevAccounts,
    });
    return { prefs: saved, changed: true };
  }

  export async function fetchAiCodingQuotaSnapshot(
    forceRefresh = false,
  prefs: AiQuotaModulePreferences = loadAiQuotaPreferences(),
    fallbackTelemetry: LocalAiAgentTelemetry[] = []
  ): Promise<{
    agents: AiCodingAgentQuotaStatus[];
    primary: AiCodingAgentQuotaStatus;
    displayAgents: AiCodingAgentQuotaStatus[];
    pillCount: 1 | 2;
    activeWindow: QuotaWindowType;
    prefs: AiQuotaModulePreferences;
  }> {
    try {
      const raw = await invoke<LocalAiAgentTelemetry[]>(
        "get_local_ai_agents_telemetry",
        { forceRefresh }
      );
      const list = Array.isArray(raw) ? raw : [];
      const reconciled = reconcileAccountOverrides(list, prefs);
      return {
        ...computeAgentQuotaStatuses(list, reconciled.prefs),
        prefs: reconciled.prefs,
      };
    } catch {
      return {
        ...computeAgentQuotaStatuses(fallbackTelemetry, prefs),
        prefs,
      };
    }
  }

  export async function resetAgentQuotaSession(
    agentId: AiCodingAgentId,
  prefs: AiQuotaModulePreferences = loadAiQuotaPreferences(),
    fallbackTelemetry: LocalAiAgentTelemetry[] = []
  ): Promise<{
    agents: AiCodingAgentQuotaStatus[];
    primary: AiCodingAgentQuotaStatus;
    displayAgents: AiCodingAgentQuotaStatus[];
    pillCount: 1 | 2;
    activeWindow: QuotaWindowType;
    prefs: AiQuotaModulePreferences;
  }> {
    const clearedPrefs = saveAiQuotaPreferences(
      clearManualUsedOverridesForAgent(agentId, prefs)
    );
    try {
      const raw = await invoke<LocalAiAgentTelemetry[]>(
        "reset_ai_agent_usage_session",
        { agentId }
      );
      const list = Array.isArray(raw) ? raw : [];
      const reconciled = reconcileAccountOverrides(list, clearedPrefs);
      return {
        ...computeAgentQuotaStatuses(list, reconciled.prefs),
        prefs: reconciled.prefs,
      };
    } catch {
      return {
        ...computeAgentQuotaStatuses(fallbackTelemetry, clearedPrefs),
        prefs: clearedPrefs,
      };
    }
  }

  export function formatCompactTokens(tokens: number): string {
    if (!Number.isFinite(tokens) || tokens <= 0) return "0";
    if (tokens >= 1_000_000) return `${(tokens / 1_000_000).toFixed(1)}M`;
    if (tokens >= 1_000) return `${(tokens / 1_000).toFixed(1)}K`;
    return String(Math.round(tokens));
  }

  export function formatResetCountdown(
    secs?: number | null,
    lang: "en" | "id" = "id"
  ): string {
    if (typeof secs !== "number" || !Number.isFinite(secs) || secs <= 0) return "";
    const totalMins = Math.ceil(secs / 60);
    const days = Math.floor(totalMins / (60 * 24));
    const remMinsAfterDays = totalMins % (60 * 24);
    const h = Math.floor(remMinsAfterDays / 60);
    const m = remMinsAfterDays % 60;
    const daySuffix = lang === "en" ? "d" : "h";
    const hourSuffix = lang === "en" ? "h" : "j";
    if (days > 0) {
      return h > 0 ? `${days}${daySuffix} ${h}${hourSuffix}` : `${days}${daySuffix}`;
    }
    return h > 0 ? `${h}${hourSuffix} ${m}m` : `${m}m`;
  }

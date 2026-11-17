import React, { useState, useEffect, useRef, useCallback } from "react";
import { RefreshCw, ExternalLink, Eye, EyeOff, ListFilter } from "lucide-react";
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, CircularRingSvg, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { AiCodingAgentLogo, AiQuotaAgentRow, getQuotaTone } from "./AiQuotaAgentRow";
import {
  AiCodingAgentId,
  AiCodingAgentQuotaStatus,
  AiQuotaModulePreferences,
  LocalAiAgentTelemetry,
  QuotaWindowType,
  applyAgentQuotaEdit,
  clearManualUsedOverridesForAgent,
  computeAgentQuotaStatuses,
  fetchAiCodingQuotaSnapshot,
  formatCompactTokens,
  formatResetCountdown,
  loadAiQuotaPreferences,
  pinAgentInPrefs,
  reconcileAccountOverrides,
  resetAgentQuotaSession,
  saveAiQuotaPreferences,
  toggleAgentVisibility,
  validateResetCountdownDraft,
} from "../../services/aiQuotaModuleService";
import { loadUsageStats } from "../../services/aiChatService";
import { makeTriggerA11yProps, TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";

// Fixed content width keeps 1-AI and stacked 2-AI pills identical in frame width (avoids dock/popover jitter on switch or digit changes)
const PILL_CONTENT_WIDTH_CLASS = "w-[108px] shrink-0";

export const AiQuotaNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
  onOpenPanel,
  isHidden = false,
  isPreview = false,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const anchorRef = useRef<HTMLDivElement>(null);

  const [isOpen, setIsOpen] = useState(false);
  const [showAgentFilter, setShowAgentFilter] = useState(false);
  const [prefs, setPrefs] = useState<AiQuotaModulePreferences>(() => loadAiQuotaPreferences());
  const prefsRef = useRef(prefs);
  prefsRef.current = prefs;
  const prefsVersionRef = useRef(0);
  const fetchSeqRef = useRef(0);
  const lastTelemetryRef = useRef<LocalAiAgentTelemetry[]>([]);
  const initialEditSyncRef = useRef<{ syncPercent: string; resetCountdown: string }>({
    syncPercent: "",
    resetCountdown: "",
  });
  const confirmTimerRef = useRef<number | null>(null);
  const [snapshot, setSnapshot] = useState(() => computeAgentQuotaStatuses([], loadAiQuotaPreferences()));
  const [refreshing, setRefreshing] = useState(false);
  const [resettingId, setResettingId] = useState<AiCodingAgentId | null>(null);
  const [confirmResetId, setConfirmResetId] = useState<AiCodingAgentId | null>(null);
  const [editingId, setEditingId] = useState<AiCodingAgentId | null>(null);
  const [editError, setEditError] = useState<string | null>(null);
  const [draftLimit, setDraftLimit] = useState("");
  const [draftUsed, setDraftUsed] = useState("");
  const [draftSyncPercent, setDraftSyncPercent] = useState("");
  const [draftResetCountdown, setDraftResetCountdown] = useState("");
  const [giliTodayTokens, setGiliTodayTokens] = useState(() => loadUsageStats().todayTokens);

  const activeWindow: QuotaWindowType = prefs.activeWindow === "weekly" ? "weekly" : "5h";
  const pillCount: 1 | 2 = prefs.pillCount === 2 ? 2 : 1;

  const applyLiveTelemetry = useCallback((telemetry: LocalAiAgentTelemetry[]) => {
    lastTelemetryRef.current = telemetry;
    const reconciled = reconcileAccountOverrides(telemetry, prefsRef.current);
    if (reconciled.changed) {
      prefsVersionRef.current += 1;
      prefsRef.current = reconciled.prefs;
      setPrefs(reconciled.prefs);
    }
    setSnapshot(computeAgentQuotaStatuses(telemetry, reconciled.prefs));
    setGiliTodayTokens(loadUsageStats().todayTokens);
  }, []);

  const loadSnapshot = useCallback(async (force = false) => {
    const seq = ++fetchSeqRef.current;
    const basePrefsVersion = prefsVersionRef.current;
    if (force) setRefreshing(true);
    try {
      const res = await fetchAiCodingQuotaSnapshot(
        force,
        prefsRef.current,
        lastTelemetryRef.current
      );
      if (seq !== fetchSeqRef.current) return;
      lastTelemetryRef.current = res.agents;

      if (prefsVersionRef.current !== basePrefsVersion) {
        const latest = reconcileAccountOverrides(res.agents, prefsRef.current);
        if (latest.changed) {
          prefsVersionRef.current += 1;
          prefsRef.current = latest.prefs;
          setPrefs(latest.prefs);
        }
        setSnapshot(computeAgentQuotaStatuses(res.agents, latest.prefs));
      } else {
        if (res.prefs !== prefsRef.current) {
          prefsVersionRef.current += 1;
          prefsRef.current = res.prefs;
          setPrefs(res.prefs);
        }
        setSnapshot(computeAgentQuotaStatuses(res.agents, res.prefs));
      }
      setGiliTodayTokens(loadUsageStats().todayTokens);
    } finally {
      if (force) setRefreshing(false);
    }
  }, []);

  useEffect(() => {
    return () => {
      if (confirmTimerRef.current !== null) {
        window.clearTimeout(confirmTimerRef.current);
      }
    };
  }, []);

  useEffect(() => {
    let active = true;
    if (isHidden) return;
    loadSnapshot(!isPreview);
    if (isPreview) return;

    const intervalId = window.setInterval(() => loadSnapshot(false), 10000);
    const unlistenPromise = listen<LocalAiAgentTelemetry[]>(
      "gili://ai-quota-updated",
      (event) => {
        if (!active || !Array.isArray(event.payload)) return;
        applyLiveTelemetry(event.payload);
      }
    );

    const handleStorage = (e: StorageEvent) => {
      if (!active) return;
      if (!e.key || e.key.includes("usage") || e.key.includes("ai_quota")) {
        const nextPrefs = loadAiQuotaPreferences();
        prefsVersionRef.current += 1;
        prefsRef.current = nextPrefs;
        setPrefs(nextPrefs);
        setEditingId(null);
        setEditError(null);
        setConfirmResetId(null);
        setSnapshot(computeAgentQuotaStatuses(lastTelemetryRef.current, nextPrefs));
        setGiliTodayTokens(loadUsageStats().todayTokens);
      }
    };
    window.addEventListener("storage", handleStorage);

    return () => {
      active = false;
      window.clearInterval(intervalId);
      window.removeEventListener("storage", handleStorage);
      unlistenPromise.then((unlisten) => unlisten()).catch(() => {});
    };
  }, [loadSnapshot, applyLiveTelemetry, isPreview, isHidden]);

  const handleClosePopover = useCallback(() => {
    setIsOpen(false);
    setEditingId(null);
    setEditError(null);
    setConfirmResetId(null);
  }, []);

  const handleToggle = () => {
    if (isOpen) {
      handleClosePopover();
      return;
    }
    loadSnapshot(true);
    setIsOpen(true);
  };

  const updatePrefs = (next: AiQuotaModulePreferences) => {
    prefsVersionRef.current += 1;
    const normalized = saveAiQuotaPreferences(next);
    prefsRef.current = normalized;
    setPrefs(normalized);
    setSnapshot((prev) => computeAgentQuotaStatuses(prev.agents, normalized));
  };

  const handleWindowSwitch = (win: QuotaWindowType) => {
    setEditingId(null);
    setEditError(null);
    updatePrefs({ ...prefsRef.current, activeWindow: win });
  };

  const handlePillCountSwitch = (nextCount: 1 | 2) => {
    updatePrefs({ ...prefsRef.current, pillCount: nextCount });
  };

  const handlePinAgent = (agentId: AiCodingAgentId) => {
    updatePrefs(pinAgentInPrefs(agentId, prefsRef.current));
  };

  const handleToggleAgentVisible = (agent: Pick<AiCodingAgentQuotaStatus, "id" | "installed">) => {
    if (editingId === agent.id) {
      setEditingId(null);
      setEditError(null);
    }
    updatePrefs(toggleAgentVisibility(agent, prefsRef.current));
  };

  const handleResetVisibility = () => {
    updatePrefs({ ...prefsRef.current, hiddenAgents: [], shownAgents: [] });
  };

  const handleToggleEdit = (agent: AiCodingAgentQuotaStatus) => {
    setEditError(null);
    if (editingId === agent.id) {
      setEditingId(null);
      return;
    }
    const currentPrefs = prefsRef.current;
    const ov = currentPrefs.overrides?.[agent.id];
    const cal = activeWindow === "weekly" ? ov?.calibrationWeekly : ov?.calibration5h;
    const calRemSecs =
      cal?.resetAtMs && cal.resetAtMs > Date.now()
        ? Math.ceil((cal.resetAtMs - Date.now()) / 1000)
        : null;
    const nextSyncPercent = agent.isCalibrated ? String(agent.remainingPercent) : "";
    const nextResetCountdown = calRemSecs ? formatResetCountdown(calRemSecs, "en") : "";
    initialEditSyncRef.current = {
      syncPercent: nextSyncPercent,
      resetCountdown: nextResetCountdown,
    };
    setEditingId(agent.id);
    setDraftLimit(String(agent.limit));
    setDraftUsed(agent.isManualOverride ? String(agent.used) : "");
    setDraftSyncPercent(nextSyncPercent);
    setDraftResetCountdown(nextResetCountdown);
  };

  const handleSaveEdit = (agentId: AiCodingAgentId) => {
    if (!validateResetCountdownDraft(draftResetCountdown)) {
      setEditError(
        tx(
          lang,
          "Invalid reset format (use e.g. 3d 10h, 3h 58m, or 45m)",
          "Format reset tidak valid (contoh: 3d 10h, 3h 58m, atau 45m)"
        )
      );
      return;
    }
    const targetAgent = snapshot.agents.find((a) => a.id === agentId);
    if (!targetAgent) return;
    const nextPrefs = applyAgentQuotaEdit({
      agent: targetAgent,
      activeWindow,
      prefs: prefsRef.current,
      draftSyncPercent,
      draftResetCountdown,
      draftLimit,
      draftUsed,
      initialDraftSyncPercent: initialEditSyncRef.current.syncPercent,
      initialDraftResetCountdown: initialEditSyncRef.current.resetCountdown,
    });
    updatePrefs(nextPrefs);
    setEditError(null);
    setEditingId(null);
  };

  const handleResetOverride = (agentId: AiCodingAgentId) => {
    const currentPrefs = prefsRef.current;
    const nextOverrides = { ...currentPrefs.overrides };
    const currentOv = { ...(nextOverrides[agentId] || {}) };
    if (activeWindow === "weekly") {
      delete currentOv.customWeeklyLimit;
      delete currentOv.manualWeeklyUsedOverride;
      delete currentOv.calibrationWeekly;
    } else {
      delete currentOv.customLimit;
      delete currentOv.manualUsedOverride;
      delete currentOv.calibration5h;
    }
    if (Object.keys(currentOv).length === 0) {
      delete nextOverrides[agentId];
    } else {
      nextOverrides[agentId] = currentOv;
    }
    updatePrefs({ ...currentPrefs, overrides: nextOverrides });
    setEditError(null);
    setEditingId(null);
  };

  const handleResetSession = async (agentId: AiCodingAgentId) => {
    if (confirmResetId !== agentId) {
      setConfirmResetId(agentId);
      if (confirmTimerRef.current !== null) {
        window.clearTimeout(confirmTimerRef.current);
      }
      confirmTimerRef.current = window.setTimeout(() => {
        setConfirmResetId((cur) => (cur === agentId ? null : cur));
      }, 3000);
      return;
    }

    if (confirmTimerRef.current !== null) {
      window.clearTimeout(confirmTimerRef.current);
      confirmTimerRef.current = null;
    }
    setConfirmResetId(null);
    setResettingId(agentId);
    if (editingId === agentId) {
      setEditingId(null);
      setEditError(null);
    }

    const optimisticPrefs = saveAiQuotaPreferences(
      clearManualUsedOverridesForAgent(agentId, prefsRef.current)
    );
    const optimisticVersion = ++prefsVersionRef.current;
    prefsRef.current = optimisticPrefs;
    setPrefs(optimisticPrefs);
    setSnapshot(computeAgentQuotaStatuses(lastTelemetryRef.current, optimisticPrefs));

    try {
      const res = await resetAgentQuotaSession(
        agentId,
        optimisticPrefs,
        lastTelemetryRef.current
      );
      lastTelemetryRef.current = res.agents;
      if (prefsVersionRef.current === optimisticVersion) {
        prefsVersionRef.current += 1;
        prefsRef.current = res.prefs;
        setPrefs(res.prefs);
        setSnapshot(computeAgentQuotaStatuses(res.agents, res.prefs));
      } else {
        setSnapshot(computeAgentQuotaStatuses(res.agents, prefsRef.current));
      }
      setGiliTodayTokens(loadUsageStats().todayTokens);
    } finally {
      setResettingId((prev) => (prev === agentId ? null : prev));
    }
  };

  const primary = snapshot.primary;
  const pillAgents = isCompact ? [primary] : snapshot.displayAgents;
  const isStackedPill = !isCompact && pillCount === 2 && pillAgents.length >= 2;
  const tone = getQuotaTone(primary.remainingPercent, isLight);
  const installedCount = snapshot.agents.filter((a) => a.installed).length;
  const visibleAgents = snapshot.agents.filter((a) => a.visible);
  const hiddenCount = prefs.hiddenAgents?.length ?? 0;
  const pinnedList = prefs.pinnedAgentIds?.length
    ? prefs.pinnedAgentIds
    : prefs.pinnedAgentId !== "auto"
    ? [prefs.pinnedAgentId]
    : [];
  const windowLabel = activeWindow === "5h" ? "5h" : tx(lang, "Weekly", "Mingguan");

  const formatTooltipEntry = (item: AiCodingAgentQuotaStatus, includeWindow: boolean) => {
    const itemReset = formatResetCountdown(item.activeResetInSecs, lang);
    const metaParts = [
      tx(lang, `${item.remainingPercent}% left (${item.remaining}/${item.limit})`, `Sisa ${item.remainingPercent}% (${item.remaining}/${item.limit})`),
      item.activeTokens > 0 ? `${formatCompactTokens(item.activeTokens)} tok` : "",
      itemReset || "",
    ].filter(Boolean);
    const nameWithAccount = item.account_label ? `${item.name} · ${item.account_label}` : item.name;
    return `${nameWithAccount}${includeWindow ? ` (${windowLabel})` : ""} · ${metaParts.join(" · ")}`;
  };

  const tooltipText =
    pillAgents.length > 1
      ? `${windowLabel}: ${pillAgents.map((item) => formatTooltipEntry(item, false)).join("  |  ")}`
      : formatTooltipEntry(primary, true);

  const renderPillQuotaLine = (item: AiCodingAgentQuotaStatus, stacked: boolean) => {
    const itemTone = getQuotaTone(item.remainingPercent, isLight);
    return (
      <div
        key={item.id}
        className={`w-full flex items-center ${stacked ? "gap-1.5 leading-none" : "gap-2"}`}
      >
        <AiCodingAgentLogo id={item.id} size={stacked ? 12 : 17} />
        <div
          className={`flex-1 min-w-0 ${stacked ? "h-[4px]" : "h-[6px]"} rounded-full overflow-hidden ${itemTone.track}`}
        >
          <div
            className={`h-full rounded-full transition-[width] duration-200 ${itemTone.bar}`}
            style={{ width: `${item.remainingPercent}%` }}
          />
        </div>
        <span
          className={`${
            stacked ? "text-[9.5px] leading-none w-[28px]" : "text-[11px] w-[33px]"
          } text-right font-bold tabular-nums shrink-0 ${itemTone.text}`}
        >
          {item.remainingPercent}%
        </span>
      </div>
    );
  };

  const triggerBgClass = isLight
    ? "bg-black/[0.06] hover:bg-black/[0.11] text-slate-900"
    : "bg-white/[0.06] hover:bg-white/[0.11] text-white";
  const pillBorderClass = isLight ? "border border-black/[0.09]" : "border border-white/[0.07]";
  const actionChipClass = isLight
    ? "bg-black/[0.06] hover:bg-black/[0.11] text-zinc-800 border border-black/[0.08]"
    : "bg-white/[0.06] hover:bg-white/[0.12] text-zinc-200 border border-white/[0.06]";
  const segmentedShellClass = isLight
    ? "bg-black/[0.06] border-black/[0.08]"
    : "bg-white/[0.06] border-white/[0.06]";
  const segmentedInactiveClass = isLight
    ? "text-zinc-600 hover:text-zinc-900"
    : "text-zinc-400 hover:text-zinc-200";

  return (
    <>
      <Tooltip content={tooltipText} side={tooltipSide} disabled={isOpen} isLightMode={isLight} wrapperClassName={isVertical ? "w-full" : ""}>
        <div
          ref={anchorRef}
          onClick={handleToggle}
          {...makeTriggerA11yProps(handleToggle, tooltipText, isOpen)}
          className={`relative flex items-center cursor-pointer select-none transition-colors ${TRIGGER_FOCUS_RING} ${
            isCompact
              ? isVertical
                ? `relative gili-mod-compact gili-mod-vertical justify-center rounded-[12px] ${triggerBgClass}`
                : `relative gili-mod-compact justify-center rounded-[12px] ${triggerBgClass}`
              : `gili-mod-pill px-2.5 rounded-[12px] ${triggerBgClass} ${pillBorderClass}`
          }`}
        >
          {isCompact ? (
            <CircularRingSvg
              percent={primary.remainingPercent}
              color={tone.stroke}
              size={26}
              strokeWidth={2.4}
            >
              <AiCodingAgentLogo id={primary.id} size={13} />
            </CircularRingSvg>
          ) : (
            <div
              className={`${PILL_CONTENT_WIDTH_CLASS} flex ${
                isStackedPill ? "flex-col justify-center gap-[3px]" : "items-center"
              }`}
            >
              {(isStackedPill ? pillAgents.slice(0, 2) : [primary]).map((item) =>
                renderPillQuotaLine(item, isStackedPill)
              )}
            </div>
          )}
        </div>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={handleClosePopover}
        anchorRef={anchorRef}
        title={tx(lang, "AI Coding Quota", "Sisa Kuota AI")}
        moduleId="kuota_ai"
        currentView={view}
        config={config}
        width={340}
        needsKeyboardFocus={true}
      >
        <div className="flex flex-col gap-2">
          <div className="flex items-center justify-between gap-1 text-[10.5px]">
            <div className="flex items-center gap-1">
              <div className={`inline-flex items-center rounded-[7px] p-0.5 border ${segmentedShellClass}`}>
                {(["5h", "weekly"] as QuotaWindowType[]).map((win) => {
                  const selected = activeWindow === win;
                  return (
                    <button
                      key={win}
                      type="button"
                      aria-pressed={selected}
                      onClick={() => handleWindowSwitch(win)}
                      className={`px-2 py-0.5 rounded-[5px] text-[10px] font-semibold transition-all cursor-pointer ${TRIGGER_FOCUS_RING} ${
                        selected ? "bg-blue-600 text-white shadow-sm" : segmentedInactiveClass
                      }`}
                    >
                      {win === "5h" ? "5h" : tx(lang, "Weekly", "Mingguan")}
                    </button>
                  );
                })}
              </div>

              <div
                className={`inline-flex items-center rounded-[7px] p-0.5 border ${segmentedShellClass}`}
                title={tx(
                  lang,
                  "Pill display count: 1 AI row or 2 AI stacked rows",
                  "Jumlah di mode Pill: 1 AI atau 2 AI atas-bawah"
                )}
              >
                {([1, 2] as const).map((cnt) => {
                  const selected = pillCount === cnt;
                  return (
                    <button
                      key={cnt}
                      type="button"
                      aria-pressed={selected}
                      aria-label={tx(
                        lang,
                        `Show ${cnt} AI in pill mode`,
                        `Tampilkan ${cnt} AI di mode Pill`
                      )}
                      onClick={() => handlePillCountSwitch(cnt)}
                      className={`px-1.5 py-0.5 rounded-[5px] text-[10px] font-semibold transition-all cursor-pointer tabular-nums ${TRIGGER_FOCUS_RING} ${
                        selected ? "bg-blue-600 text-white shadow-sm" : segmentedInactiveClass
                      }`}
                    >
                      {cnt === 1 ? "1" : "2 AI"}
                    </button>
                  );
                })}
              </div>
            </div>

            <div className="flex items-center gap-1">
              <button
                type="button"
                onClick={() => setShowAgentFilter((v) => !v)}
                aria-expanded={showAgentFilter}
                aria-label={tx(lang, "Show or hide agents", "Tampilkan atau sembunyikan agen")}
                className={`inline-flex items-center gap-1 px-1.5 py-0.5 rounded cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
                  showAgentFilter
                    ? "bg-blue-600 text-white border border-blue-600"
                    : actionChipClass
                }`}
              >
                <ListFilter size={10} />
                <span>{tx(lang, "Agents", "Agen")}</span>
                {hiddenCount > 0 && (
                  <span className="text-[9px] font-bold opacity-85 tabular-nums">({visibleAgents.length})</span>
                )}
              </button>
              <button
                type="button"
                onClick={() => loadSnapshot(true)}
                aria-label={tx(lang, "Refresh quota telemetry", "Segarkan data kuota")}
                className={`inline-flex items-center gap-1 px-1.5 py-0.5 rounded cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${actionChipClass}`}
              >
                <RefreshCw size={10} className={refreshing ? "animate-spin" : ""} />
                <span>{tx(lang, "Refresh", "Segarkan")}</span>
              </button>
            </div>
          </div>

          {showAgentFilter && (
            <div
              className={`rounded-[9px] border p-2 flex flex-col gap-1.5 ${
                isLight ? "bg-black/[0.03] border-black/[0.08]" : "bg-white/[0.03] border-white/[0.07]"
              }`}
            >
              <div className="flex items-center justify-between text-[10px]">
                <span className={isLight ? "text-zinc-600 font-medium" : "text-zinc-400 font-medium"}>
                  {tx(lang, "Visible AI agents", "Agen AI yang ditampilkan")}
                </span>
                {(hiddenCount > 0 || (prefs.shownAgents?.length ?? 0) > 0) && (
                  <button
                    type="button"
                    onClick={handleResetVisibility}
                    className={`text-[9.5px] font-medium cursor-pointer hover:underline rounded px-1 ${TRIGGER_FOCUS_RING} ${
                      isLight ? "text-blue-700" : "text-blue-400"
                    }`}
                  >
                    {tx(lang, "Auto reset", "Reset otomatis")}
                  </button>
                )}
              </div>
              <div className="flex flex-wrap gap-1">
                {snapshot.agents.map((agent) => (
                  <button
                    key={agent.id}
                    type="button"
                    onClick={() => handleToggleAgentVisible(agent)}
                    aria-pressed={agent.visible}
                    title={
                      agent.installed
                        ? tx(lang, `${agent.name} (detected)`, `${agent.name} (terdeteksi)`)
                        : tx(lang, `${agent.name} (not detected)`, `${agent.name} (tidak terdeteksi)`)
                    }
                    className={`inline-flex items-center gap-1 px-2 py-1 rounded-[7px] border text-[10px] font-medium cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${
                      agent.visible
                        ? isLight
                          ? "bg-blue-500/12 border-blue-600/35 text-blue-900"
                          : "bg-blue-500/15 border-blue-400/40 text-white"
                        : isLight
                        ? "bg-black/[0.03] border-black/[0.08] text-zinc-700 hover:text-zinc-950"
                        : "bg-white/[0.03] border-white/[0.07] text-zinc-400 hover:text-zinc-200"
                    }`}
                  >
                    <AiCodingAgentLogo id={agent.id} size={12} />
                    <span>{agent.shortName}</span>
                    {agent.visible ? <Eye size={10} /> : <EyeOff size={10} />}
                  </button>
                ))}
              </div>
            </div>
          )}

          <div className="flex flex-col gap-1.5 max-h-[210px] overflow-y-auto pr-0.5">
            {visibleAgents.length > 0 ? (
              visibleAgents.map((agent) => {
                const pinIdx = pinnedList.indexOf(agent.id);
                const pinSlot = pinIdx === 0 ? 1 : pinIdx === 1 ? 2 : null;
                return (
                  <AiQuotaAgentRow
                    key={agent.id}
                    agent={agent}
                    activeWindow={activeWindow}
                    lang={lang}
                    isLight={isLight}
                    isPinned={pinSlot !== null}
                    pinSlot={pinSlot}
                    showPinSlot={pillCount === 2}
                    isEditing={editingId === agent.id}
                    isResetting={resettingId === agent.id}
                    confirmResetPending={confirmResetId === agent.id}
                    editError={editingId === agent.id ? editError : null}
                    draftLimit={draftLimit}
                    draftUsed={draftUsed}
                    draftSyncPercent={draftSyncPercent}
                    draftResetCountdown={draftResetCountdown}
                    onDraftLimitChange={setDraftLimit}
                    onDraftUsedChange={(v) => {
                      setDraftUsed(v);
                      if (editError) setEditError(null);
                    }}
                    onDraftSyncPercentChange={(v) => {
                      setDraftSyncPercent(v);
                      if (editError) setEditError(null);
                    }}
                    onDraftResetCountdownChange={(v) => {
                      setDraftResetCountdown(v);
                      if (editError) setEditError(null);
                    }}
                    onPin={handlePinAgent}
                    onResetSession={handleResetSession}
                    onHide={(id) => handleToggleAgentVisible({ id, installed: agent.installed })}
                    onToggleEdit={handleToggleEdit}
                    onSaveEdit={handleSaveEdit}
                    onResetOverride={handleResetOverride}
                  />
                );
              })
            ) : (
              <div
                className={`rounded-[9px] border p-3 text-center flex flex-col items-center gap-1.5 text-[10.5px] ${
                  isLight ? "bg-black/[0.03] border-black/[0.08] text-zinc-700" : "bg-white/[0.03] border-white/[0.07] text-zinc-400"
                }`}
              >
                <span>
                  {installedCount > 0
                    ? tx(lang, "All detected AI agents are hidden.", "Semua agen AI yang terdeteksi sedang disembunyikan.")
                    : tx(lang, "No local AI CLI or .jsonl logs found.", "Belum ada CLI AI atau log .jsonl lokal yang terdeteksi.")}
                </span>
                <button
                  type="button"
                  onClick={() => (installedCount > 0 ? handleResetVisibility() : setShowAgentFilter(true))}
                  className={`px-2.5 py-1 rounded-[6px] bg-blue-600 hover:bg-blue-500 text-white text-[10px] font-semibold cursor-pointer ${TRIGGER_FOCUS_RING}`}
                >
                  {installedCount > 0
                    ? tx(lang, "Restore detected agents", "Tampilkan agen terdeteksi")
                    : tx(lang, "Select agents manually", "Pilih agen manual")}
                </button>
              </div>
            )}
          </div>

          <div
            className={`flex items-center justify-between pt-1.5 border-t text-[10.5px] ${
              isLight ? "border-black/[0.08]" : "border-white/[0.08]"
            }`}
          >
            <span className={`tabular-nums ${isLight ? "text-zinc-600" : "text-zinc-400"}`}>
              {tx(lang, `Gili AI today: ${formatCompactTokens(giliTodayTokens)} tok`, `Gili AI hari ini: ${formatCompactTokens(giliTodayTokens)} tok`)}
            </span>
            <button
              type="button"
              onClick={() => {
                if (onOpenPanel) onOpenPanel("ai_chat");
                else invoke("trigger_notch_action", { action: "open_tab:ai_chat" }).catch(() => {});
                setIsOpen(false);
              }}
              className={`inline-flex items-center gap-1 px-2 h-6 rounded-[6px] cursor-pointer transition-colors ${TRIGGER_FOCUS_RING} ${actionChipClass}`}
            >
              <span>AI Chat</span>
              <ExternalLink size={10} />
            </button>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

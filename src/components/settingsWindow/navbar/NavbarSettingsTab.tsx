import React, { useState, useEffect, useRef } from "react";
import { invoke } from "@tauri-apps/api/core";
import { emit } from "@tauri-apps/api/event";
import { NavbarConfig, DEFAULT_NAVBAR_CONFIG } from "../../../types/navbar";
import {
  fetchLatestNavbarConfig,
  loadNavbarConfig,
  saveNavbarConfig,
  subscribeToNavbarConfig,
} from "../../../services/navbarConfigService";
import { NavbarLivePreview } from "./NavbarLivePreview";
import { NavbarShapeCard } from "./NavbarShapeCard";
import { NavbarPositionCard } from "./NavbarPositionCard";
import { NavbarLookCard } from "./NavbarLookCard";
import { NavbarIconThemeCard } from "./NavbarIconThemeCard";
import { NavbarBehaviorCard } from "./NavbarBehaviorCard";
import { NavbarModulesOrderCard } from "./NavbarModulesOrderCard";
import {
  NavbarClusterNav,
  NavbarSettingsCluster,
  getSavedNavbarSettingsCluster,
  saveNavbarSettingsCluster,
} from "./NavbarClusterNav";
import { AddModuleDialog } from "./AddModuleDialog";
import { NavbarPresetsModal } from "./NavbarPresetsModal";
import { NavbarStyleShareModal } from "./NavbarStyleShareModal";
import { TaskbarProBanner } from "./TaskbarProBanner";
import { getNavbarModuleById } from "../../../modules/registry";
import { isSameCatalogModuleId } from "../../../modules/moduleAliases";
import { ArrowCounterClockwise } from "@phosphor-icons/react/ArrowCounterClockwise";
import { Layout } from "@phosphor-icons/react/Layout";
import { ShareNetwork } from "@phosphor-icons/react/ShareNetwork";
import { Language, getLanguage } from "../../../services/i18n";
import { useGiliProLicense } from "../../../hooks/useGiliProLicense";

interface NavbarSettingsTabProps {
  isLightMode?: boolean;
  optLanguage?: Language;
  sectionHeader?: React.ReactNode;
}

export const NavbarSettingsTab: React.FC<NavbarSettingsTabProps> = ({
  isLightMode = false,
  optLanguage,
  sectionHeader,
}) => {
  const currentLang = optLanguage || getLanguage();
  const isId = currentLang === "id";
  const [config, setConfig] = useState<NavbarConfig>(DEFAULT_NAVBAR_CONFIG);
  const [isLoading, setIsLoading] = useState(true);
  const [activeCluster, setActiveCluster] = useState<NavbarSettingsCluster>(() =>
    getSavedNavbarSettingsCluster()
  );
  const scrollContainerRef = useRef<HTMLDivElement>(null);
  const [isAddModuleOpen, setIsAddModuleOpen] = useState(false);
  const [isPresetsOpen, setIsPresetsOpen] = useState(false);
  const [isStyleShareOpen, setIsStyleShareOpen] = useState(false);
  const {
    proStatus,
    isProLocked,
    isPurchasing,
    isRefreshingLicense,
    proFeedback,
    bannerPulse,
    proBannerRef,
    handlePurchasePro,
    handleRefreshLicense,
    promptProUpgrade,
  } = useGiliProLicense(currentLang);
  const configRef = useRef<NavbarConfig>(DEFAULT_NAVBAR_CONFIG);
  configRef.current = config;

  const [undoSnapshot, setUndoSnapshot] = useState<{
    prevConfig: NavbarConfig;
    presetName: string;
  } | null>(null);

  useEffect(() => {
    let active = true;
    loadNavbarConfig().then((loaded) => {
      if (!active) return;
      setConfig(loaded);
      setIsLoading(false);
    });
    const unsubscribe = subscribeToNavbarConfig((synced) => {
      setConfig(synced);
    });
    return () => {
      active = false;
      unsubscribe();
    };
  }, []);

  const effectiveEnabled = !isProLocked && config.enabled;

  // The native taskbar can change module views while this window is hidden; always edit the freshest copy.
  const syncLatestConfig = async (): Promise<NavbarConfig> => {
    const latest = await fetchLatestNavbarConfig(configRef.current);
    configRef.current = latest;
    setConfig(latest);
    return latest;
  };

  useEffect(() => {
    const refreshOnReturn = () => {
      if (document.visibilityState === "hidden") return;
      void syncLatestConfig();
    };
    window.addEventListener("focus", refreshOnReturn);
    document.addEventListener("visibilitychange", refreshOnReturn);
    return () => {
      window.removeEventListener("focus", refreshOnReturn);
      document.removeEventListener("visibilitychange", refreshOnReturn);
    };
  }, []);

  const handleAddModule = async (
    moduleId: string,
    preferredView?: "compact" | "full"
  ) => {
    const latest = await syncLatestConfig();
    const existingIndex = latest.modules.findIndex((m) =>
      isSameCatalogModuleId(m.id, moduleId)
    );
    if (existingIndex !== -1) {
      if (preferredView) {
        const updated = latest.modules.map((m, idx) =>
          idx === existingIndex ? { ...m, view: preferredView, enabled: true } : m
        );
        handlePatch({ modules: updated });
      }
      return;
    }
    const def = getNavbarModuleById(moduleId);
    const targetGroup = def?.group || (2 as const);
    const newModule = {
      id: def?.id || moduleId,
      group: targetGroup,
      enabled: true,
      view: preferredView || def?.defaultView || ("full" as const),
    };
    const nextModules = [...latest.modules];
    let insertIdx = nextModules.length;
    if (latest.shape !== "fullWidth") {
      let lastInGroup = -1;
      for (let i = 0; i < nextModules.length; i++) {
        if (nextModules[i].group <= targetGroup) {
          lastInGroup = i;
        }
      }
      insertIdx = lastInGroup + 1;
    }
    nextModules.splice(insertIdx, 0, newModule);
    handlePatch({ modules: nextModules });
  };

  const handleChangeModuleView = async (
    moduleId: string,
    view: "compact" | "full"
  ) => {
    const latest = await syncLatestConfig();
    const nextModules = latest.modules.map((m) =>
      m.id === moduleId ? { ...m, view } : m
    );
    handlePatch({ modules: nextModules });
  };

  const handleRemoveModule = async (moduleId: string) => {
    const latest = await syncLatestConfig();
    handlePatch({
      modules: latest.modules.filter((m) => m.id !== moduleId),
    });
  };

  const handlePatch = async (patch: Partial<NavbarConfig>) => {
    const safePatch: Partial<NavbarConfig> = isProLocked
      ? {
          ...patch,
          ...(patch.enabled !== undefined ? { enabled: false } : {}),
          ...(patch.hideWindowsTaskbar !== undefined ? { hideWindowsTaskbar: false } : {}),
        }
      : patch;

    const nextConfig: NavbarConfig = { ...configRef.current, ...safePatch };
    configRef.current = nextConfig;
    setConfig(nextConfig);

    await saveNavbarConfig(nextConfig);

    if (isProLocked) {
      return;
    }

    if (safePatch.enabled !== undefined) {
      try {
        await invoke("toggle_navbar", { enabled: safePatch.enabled });
        if (safePatch.enabled && nextConfig.hideWindowsTaskbar) {
          await invoke("set_windows_taskbar_visible", { visible: false });
        } else if (!safePatch.enabled) {
          await invoke("set_windows_taskbar_visible", { visible: true });
        }
      } catch (err) {
        console.error("Failed to toggle navbar:", err);
      }
    }

    if (safePatch.hideWindowsTaskbar !== undefined) {
      try {
        if (nextConfig.enabled) {
          await invoke("set_windows_taskbar_visible", {
            visible: !safePatch.hideWindowsTaskbar,
          });
        }
      } catch (err) {
        console.error("Failed to toggle taskbar visibility:", err);
      }
    }
  };

  const enableUnlockedNavbar = async (autoEnable: boolean) => {
    if (!autoEnable) return;
    const unlockedConfig: NavbarConfig = {
      ...configRef.current,
      enabled: true,
    };
    setConfig(unlockedConfig);
    await saveNavbarConfig(unlockedConfig);
    await invoke("toggle_navbar", { enabled: true }).catch(() => {});
    if (unlockedConfig.hideWindowsTaskbar) {
      await invoke("set_windows_taskbar_visible", { visible: false }).catch(() => {});
    }
  };

  const handlePurchase = (autoEnableAfter = false) =>
    handlePurchasePro(( ) => enableUnlockedNavbar(autoEnableAfter));

  const handleRequirePro = () => promptProUpgrade(() => enableUnlockedNavbar(true));

  const handleApplyPreset = (
    presetPatch: Partial<NavbarConfig>,
    presetName: string
  ) => {
    setUndoSnapshot({ prevConfig: config, presetName });
    handlePatch(presetPatch);
  };

  const handleUndoPreset = () => {
    if (!undoSnapshot) return;
    const prev = undoSnapshot.prevConfig;
    setUndoSnapshot(null);
    handlePatch(prev);
  };

  const handleReset = async () => {
    setUndoSnapshot(null);
    setConfig(DEFAULT_NAVBAR_CONFIG);
    await saveNavbarConfig(DEFAULT_NAVBAR_CONFIG);
    try {
      await invoke("toggle_navbar", { enabled: DEFAULT_NAVBAR_CONFIG.enabled });
      await invoke("set_windows_taskbar_visible", {
        visible: !DEFAULT_NAVBAR_CONFIG.hideWindowsTaskbar,
      });
      await invoke("broadcast_navbar_config_update", {
        config: DEFAULT_NAVBAR_CONFIG,
      });
      await emit("navbar_config_updated", DEFAULT_NAVBAR_CONFIG);
      await emit("gili-navbar-config-sync", DEFAULT_NAVBAR_CONFIG);
    } catch {}
  };

  if (isLoading) {
    return (
      <div
        className={`flex items-center justify-center p-12 text-[12px] ${
          isLightMode ? "text-neutral-600" : "text-zinc-400"
        }`}
      >
        {isId ? "Memuat konfigurasi Taskbar..." : "Loading Taskbar configuration..."}
      </div>
    );
  }

  const enabledModulesCount = config.modules.filter((m) => m.enabled).length;

  const handleSelectCluster = (cluster: NavbarSettingsCluster) => {
    setActiveCluster(cluster);
    saveNavbarSettingsCluster(cluster);
    scrollContainerRef.current?.scrollTo({ top: 0 });
  };

  return (
    <div className="flex flex-col flex-1 min-h-0 w-full select-none overflow-hidden">
      {/* 1. Pinned Top Live Preview & Cluster Switcher (stays visible while scrolling active group) */}
      <NavbarLivePreview
        config={config}
        isProLocked={isProLocked}
        isLightMode={isLightMode}
      />

      <NavbarClusterNav
        activeCluster={activeCluster}
        onSelectCluster={handleSelectCluster}
        accentColor={config.accent}
        enabledModulesCount={enabledModulesCount}
        isLightMode={isLightMode}
        isId={isId}
      />

      {/* 2. Scrollable Taskbar Settings Content */}
      <div
        ref={scrollContainerRef}
        className="flex-1 min-h-0 overflow-y-auto overflow-x-hidden settings-scroll px-6 pt-4 pb-12 flex flex-col gap-5"
      >
        {sectionHeader}

        {/* Top Quick Status & Presets Bar */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div className="flex items-center gap-2">
          <span
            className={`inline-flex items-center gap-1.5 px-3 py-1 rounded-full text-[11.5px] font-semibold border ${
              effectiveEnabled
                ? isLightMode
                  ? "bg-emerald-500/10 text-emerald-700 border-emerald-500/20"
                  : "bg-emerald-500/15 text-emerald-400 border-emerald-500/25"
                : isProLocked
                ? isLightMode
                  ? "bg-[#eff6ff] text-[#1d4ed8] border-blue-600/25"
                  : "bg-[#0a84ff]/15 text-[#93c5fd] border-[#60a5fa]/30"
                : isLightMode
                ? "bg-black/[0.05] text-neutral-600 border-black/[0.08]"
                : "bg-white/[0.06] text-zinc-400 border-white/[0.08]"
            }`}
          >
            <span
              className={`w-1.5 h-1.5 rounded-full ${
                effectiveEnabled
                  ? "bg-emerald-500"
                  : isProLocked
                  ? "bg-[#60a5fa]"
                  : "bg-zinc-500"
              }`}
            />
            {effectiveEnabled
              ? isId
                ? "Taskbar Aktif"
                : "Taskbar Enabled"
              : isProLocked
              ? isId
                ? "Gili Pro · Mode Preview"
                : "Gili Pro · Preview Only"
              : isId
              ? "Taskbar Nonaktif"
              : "Taskbar Disabled"}
          </span>
          <span
            className={`px-2.5 py-1 rounded-full text-[11px] font-medium border ${
              isLightMode
                ? "bg-white text-neutral-600 border-black/[0.08]"
                : "bg-white/[0.04] text-zinc-400 border-white/[0.07]"
            }`}
          >
            {isId
              ? `${enabledModulesCount} modul aktif`
              : `${enabledModulesCount} active modules`}
          </span>
        </div>
        <div className="flex items-center gap-2 shrink-0 flex-wrap">
          <button
            type="button"
            onClick={() => setIsStyleShareOpen(true)}
            className={`flex items-center gap-1.5 px-3 py-2 rounded-[10px] border text-[12px] font-semibold transition-colors active:scale-[0.98] cursor-pointer shrink-0 focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
              isLightMode
                ? "bg-white text-[#14171F] hover:bg-[#F1F3F7] border-black/[0.1] shadow-[inset_0_1px_0_rgba(255,255,255,0.9)]"
                : "bg-[#171921] text-[#F3F4F8] hover:bg-[#1F222C] border-white/[0.1] shadow-[inset_0_1px_0_rgba(255,255,255,0.05)]"
            }`}
          >
            <ShareNetwork size={15} weight="fill" aria-hidden="true" />
            <span>{isId ? "Bagikan Style" : "Share Style"}</span>
          </button>
          <button
            type="button"
            onClick={() => setIsPresetsOpen(true)}
            className={`flex items-center gap-1.5 px-3.5 py-2 rounded-[10px] border text-[12px] font-semibold transition-colors active:scale-[0.98] cursor-pointer shrink-0 focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
              isLightMode
                ? "bg-white text-[#14171F] hover:bg-[#F1F3F7] border-black/[0.1] shadow-[inset_0_1px_0_rgba(255,255,255,0.9)]"
                : "bg-[#171921] text-[#F3F4F8] hover:bg-[#1F222C] border-white/[0.1] shadow-[inset_0_1px_0_rgba(255,255,255,0.05)]"
            }`}
          >
            <Layout
              size={15}
              weight="fill"
              aria-hidden="true"
              className={isLightMode ? "text-[#1D4ED8]" : "text-[#60A5FA]"}
            />
            <span>{isId ? "Preset Taskbar" : "Taskbar Presets"}</span>
          </button>
        </div>
      </div>

      {/* Undo Preset Banner */}
      {undoSnapshot && (
        <div
          className={`flex items-center justify-between gap-3 px-4 py-2.5 rounded-[12px] border text-[12px] ${
            isLightMode
              ? "bg-blue-50/90 border-blue-500/35 text-neutral-900"
              : "bg-[#111829] border-[#2f8bff]/40 text-[#e4e4e7]"
          }`}
        >
          <span>
            {isId ? (
              <>
                <strong>{undoSnapshot.presetName}</strong> diterapkan ke taskbar.
              </>
            ) : (
              <>
                <strong>{undoSnapshot.presetName}</strong> applied to taskbar.
              </>
            )}
          </span>
          <div className="flex items-center gap-2">
            <button
              type="button"
              onClick={handleUndoPreset}
              className="inline-flex items-center gap-1.5 px-2.5 py-1 rounded-[8px] bg-[#2f8bff] text-white font-semibold hover:bg-[#1d7ae8] transition-colors cursor-pointer"
            >
              <ArrowCounterClockwise size={13} weight="bold" aria-hidden="true" />
              <span>{isId ? "Urungkan" : "Undo"}</span>
            </button>
            <button
              type="button"
              onClick={() => setUndoSnapshot(null)}
              className={`px-2 py-1 cursor-pointer transition-colors ${
                isLightMode
                  ? "text-neutral-600 hover:text-neutral-900"
                  : "text-[#8a8fa0] hover:text-white"
              }`}
            >
              {isId ? "Tutup" : "Dismiss"}
            </button>
          </div>
        </div>
      )}

      {/* Pro Upgrade Banner (MSIX Store builds when locked) */}
      {isProLocked && (
        <div ref={proBannerRef}>
          <TaskbarProBanner
            context="taskbar"
            proStatus={proStatus}
            isPurchasing={isPurchasing}
            isRefreshing={isRefreshingLicense}
            feedback={proFeedback}
            highlightPulse={bannerPulse}
            onPurchase={() => handlePurchase(true)}
            onRefreshLicense={() => handleRefreshLicense()}
            isLightMode={isLightMode}
            optLanguage={currentLang}
          />
        </div>
      )}

      {activeCluster === "layout" && (
        <>
          <NavbarShapeCard
            config={config}
            onChange={handlePatch}
            isProLocked={isProLocked}
            onRequirePro={handleRequirePro}
            isLightMode={isLightMode}
            optLanguage={currentLang}
          />
          <NavbarPositionCard
            config={config}
            onChange={handlePatch}
            isLightMode={isLightMode}
            optLanguage={currentLang}
          />
        </>
      )}

      {activeCluster === "modules" && (
        <NavbarModulesOrderCard
          config={config}
          onChange={handlePatch}
          onOpenAddModule={() => setIsAddModuleOpen(true)}
          isLightMode={isLightMode}
          optLanguage={currentLang}
        />
      )}

      {activeCluster === "look" && (
        <NavbarLookCard
          config={config}
          onChange={handlePatch}
          isLightMode={isLightMode}
          optLanguage={currentLang}
        />
      )}

      {activeCluster === "icons" && (
        <NavbarIconThemeCard
          config={config}
          onChange={handlePatch}
          isLightMode={isLightMode}
          optLanguage={currentLang}
        />
      )}

      {activeCluster === "behavior" && (
        <NavbarBehaviorCard
          config={config}
          onChange={handlePatch}
          onReset={handleReset}
          isProLocked={isProLocked}
          onRequirePro={handleRequirePro}
          isLightMode={isLightMode}
          optLanguage={currentLang}
        />
      )}
      </div>

      {/* 9. Add Module Gallery Modal */}
      <AddModuleDialog
        isOpen={isAddModuleOpen}
        onClose={() => setIsAddModuleOpen(false)}
        config={config}
        onAddModule={handleAddModule}
        onRemoveModule={handleRemoveModule}
        onChangeModuleView={handleChangeModuleView}
        isLightMode={isLightMode}
        optLanguage={currentLang}
      />

      {/* 10. Presets Modal */}
      <NavbarPresetsModal
        isOpen={isPresetsOpen}
        onClose={() => setIsPresetsOpen(false)}
        config={config}
        onApplyPreset={handleApplyPreset}
        isLightMode={isLightMode}
        optLanguage={currentLang}
      />

      {/* 11. Share & Import Style Modal */}
      <NavbarStyleShareModal
        isOpen={isStyleShareOpen}
        onClose={() => setIsStyleShareOpen(false)}
        config={config}
        onApplyStyle={handleApplyPreset}
        isLightMode={isLightMode}
        optLanguage={currentLang}
      />
    </div>
  );
};

import React, { useMemo } from "react";
import { FileText } from "lucide-react";
import { AbsoluteFill, useCurrentFrame, useVideoConfig } from "remotion";
import { DEFAULT_NAVBAR_MODULES, NavbarConfig } from "../../../src/types/navbar";
import { DEMO_TODO_ITEMS } from "../shims/giliDemoFixtures";
import { VideoLayoutMode, getLayoutPreset } from "../theme/layoutPresets";
import { SoundtrackLayer } from "../audio/SoundtrackLayer";
import { AnimatedCursor } from "../components/base/AnimatedCursor";
import { ClutteredDesktopOverlay } from "../components/base/ClutteredDesktopOverlay";
import { FeatureBadge } from "../components/base/FeatureBadge";
import { GiliWallpaper } from "../components/base/GiliWallpaper";
import { KineticHeadline } from "../components/base/KineticHeadline";
import { LaptopViewportStage } from "../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../components/base/PioneerSplitLayout";
import {
  FinaleHeroCta,
  FinaleHeroLaptop,
  SolidVsLiquidComparison,
} from "../components/base/SolidLiquidFinaleStage";
import { GiliDockShowcase } from "../components/gili/GiliDockShowcase";
import { GiliFlyoutsShowcase } from "../components/gili/GiliFlyoutsShowcase";
import { GiliMiniPlayerShowcase } from "../components/gili/GiliMiniPlayerShowcase";
import { GiliNativeHost } from "../components/gili/GiliNativeHost";
import { GiliNotchShowcase } from "../components/gili/GiliNotchShowcase";
import {
  CUTDOWN_15S_CONFIG,
  CUTDOWN_30S_CONFIG,
  CutdownVariant,
} from "./cutdown/cutdownConfig";
import { evaluateCutdown15s, evaluateCutdown30s } from "./cutdown/evaluateCutdownState";

export interface V5CutdownProps {
  variant?: CutdownVariant;
  layout?: VideoLayoutMode;
  withAudio?: boolean;
}

const MODAL_STAGE_CSS = `
.cutdown-modal-only [data-taskbar-theme] > :not([data-gili-modal-stage]) {
  display: none !important;
}
.cutdown-modal-only [data-gili-modal-stage] {
  margin-top: 0 !important;
}
`;

export const V5CutdownScene: React.FC<V5CutdownProps> = ({
  variant = "30s",
  layout = "9x16",
  withAudio = true,
}) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const config = variant === "15s" ? CUTDOWN_15S_CONFIG : CUTDOWN_30S_CONFIG;
  const state =
    variant === "15s"
      ? evaluateCutdown15s(frame, fps, layout)
      : evaluateCutdown30s(frame, fps, layout);

  const richDockConfig = useMemo<Partial<NavbarConfig>>(
    () => ({
      modules: [
        { id: "startSearch", group: 1, enabled: true, view: "compact" },
        { id: "jaringan", group: 1, enabled: true, view: "full" },
        { id: "pinnedApps", group: 2, enabled: true, view: "compact" },
        { id: "pomodoro", group: 2, enabled: true, view: "full" },
        { id: "pantau_sistem", group: 2, enabled: true, view: "full" },
        { id: "gpu_suhu", group: 2, enabled: true, view: "full" },
        { id: "output_audio", group: 3, enabled: true, view: "full" },
        ...DEFAULT_NAVBAR_MODULES.filter((m) => m.group === 3),
      ],
    }),
    []
  );

  const flyoutDockConfig = useMemo<Partial<NavbarConfig>>(
    () => ({
      useGiliStart: true,
      useGiliSearch: true,
      useGiliQuickSettings: true,
      useGiliVolumeOutput: true,
      useGiliNotificationsCalendar: true,
      useGiliTray: true,
    }),
    []
  );

  const dynamicTodos = useMemo(
    () =>
      DEMO_TODO_ITEMS.map((item, idx) =>
        idx === 1 ? { ...item, completed: state.todoDoneClicked } : item
      ),
    [state.todoDoneClicked]
  );

  const activeCopyBeat = useMemo(() => {
    let matched = config.copyBeats[0];
    for (const beat of config.copyBeats) {
      if (frame >= beat.startFrame) matched = beat;
    }
    return matched;
  }, [config.copyBeats, frame]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const dockConfigOverride = state.useFlyoutDockConfig
    ? flyoutDockConfig
    : state.useRichDockConfig
    ? richDockConfig
    : undefined;

  const desktopOverlay = (
    <>
      <ClutteredDesktopOverlay opacity={state.clutterOpacity} />
      {state.miniPlayerReveal > 0.02 && (
        <div
          style={{
            position: "absolute",
            right: 28,
            bottom: 72,
            zIndex: 22,
            opacity: state.miniPlayerReveal,
            transform: `translateY(${(1 - state.miniPlayerReveal) * 18}px) scale(${0.92 + state.miniPlayerReveal * 0.08})`,
            pointerEvents: "none",
          }}
        >
          <GiliMiniPlayerShowcase mode="card" theme="liquid" scale={0.86} secondsOffset={46} />
        </div>
      )}
      {state.dragFileOpacity > 0.01 && (
        <div
          style={{
            position: "absolute",
            left: state.dragFileX + 18,
            top: state.dragFileY + 14,
            zIndex: 80,
            opacity: state.dragFileOpacity,
            display: "flex",
            alignItems: "center",
            gap: 8,
            padding: "8px 14px",
            borderRadius: 12,
            backgroundColor: "rgba(18, 25, 42, 0.96)",
            border: "1px solid rgba(56, 130, 246, 0.65)",
            boxShadow: "0 14px 32px rgba(0, 0, 0, 0.56)",
            color: "#f4f4f5",
            fontSize: 14,
            fontWeight: 600,
            whiteSpace: "nowrap",
            pointerEvents: "none",
          }}
        >
          <FileText size={16} color="#60a5fa" />
          <span>Brief_Desain.pdf</span>
        </div>
      )}
      {state.showAddModuleModal && state.modalReveal > 0.01 && (
        <div
          className="cutdown-modal-only w-full h-full flex items-center justify-center pb-14"
          style={{
            position: "relative",
            zIndex: 26,
            opacity: state.modalReveal,
            transform: `scale(${0.95 + state.modalReveal * 0.05})`,
            pointerEvents: "none",
          }}
        >
          <style>{MODAL_STAGE_CSS}</style>
          <GiliDockShowcase
            variant="solidFloating"
            width={860}
            modalHeight={476}
            showAddModuleDialog
            activeModalCategory="Semua"
            modalScrollY={state.modalScrollY}
            configOverride={richDockConfig}
          />
        </div>
      )}
      {state.activeFlyout && state.flyoutPopScale > 0.02 && (
        <div
          key={state.activeFlyout}
          style={{
            position: "absolute",
            bottom: 86,
            left: state.flyoutAnchorLeft,
            right: state.flyoutAnchorRight,
            zIndex: 30,
            transform: `translateY(${(1 - state.flyoutPopScale) * 14}px) scale(${0.92 + state.flyoutPopScale * 0.08})`,
            transformOrigin: state.flyoutAnchorLeft !== undefined ? "bottom left" : "bottom right",
            opacity: Math.min(1, state.flyoutPopScale * 1.15),
            pointerEvents: "none",
          }}
        >
            <GiliFlyoutsShowcase
            flyout={state.activeFlyout}
            theme="solid"
            scale={state.activeFlyout === "notificationsCalendar" ? 0.66 : 0.92}
            height={state.activeFlyout === "notificationsCalendar" ? 640 : undefined}
          />
        </div>
      )}
    </>
  );

  const laptopVisual = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={state.camZoom}
      panX={state.camPanX}
      panY={state.camPanY}
      wallpaperMix={state.vibrantMix}
      showMockWorkspace
      framed
      desktopContentSlot={desktopOverlay}
      notchSlot={
        state.giliReveal > 0.02 ? (
          <div style={{ opacity: state.giliReveal }}>
            <GiliNotchShowcase
              panel={state.notchPanel}
              morphFromState={state.notchMorphFrom}
              morphProgress={state.notchMorphProgress}
              theme={state.notchTheme}
              scale={1}
              focusMode={state.focusMode}
              isHotspotOn={state.isHotspotOn}
              transferModalMode={state.transferModalMode}
              todoItemsOverride={dynamicTodos}
            />
          </div>
        ) : undefined
      }
      dockSlot={
        state.giliReveal > 0.02 ? (
          <div style={{ opacity: state.giliReveal, translate: `0 ${(1 - state.giliReveal) * 16}px` }}>
            <GiliDockShowcase
              variant={state.dockVariant}
              width={1080}
              scale={1}
              configOverride={dockConfigOverride}
            />
          </div>
        ) : undefined
      }
      dockBottomOffset={state.dockBottomOffset}
      cursorSlot={
        state.cursorOpacity > 0.02 ? (
          <div style={{ position: "relative", width: "100%", height: "100%", opacity: state.cursorOpacity }}>
            <AnimatedCursor keyframes={[...config.cursorKeyframes]} scale={1.32} />
          </div>
        ) : undefined
      }
    />
  );

  const headerDelay =
    activeCopyBeat.startFrame === 0 ? 0 : Math.max(0, activeCopyBeat.startFrame - 12);
  const activeCopy = (
    <div style={state.inComparePhase ? { opacity: state.compareOpacity } : undefined} className="flex flex-col gap-4">
      <FeatureBadge
        label={activeCopyBeat.badge}
        accentColor={activeCopyBeat.accentColor}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={activeCopyBeat.id}
        lines={activeCopyBeat.lines}
        subtitle={activeCopyBeat.subtitle}
        accentWord={activeCopyBeat.accentWord}
        accentColor={activeCopyBeat.accentColor}
        fontSize={layout === "9x16" ? activeCopyBeat.fontSize9x16 ?? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={headerDelay}
      />
    </div>
  );

  return (
    <AbsoluteFill>
      <GiliWallpaper vibrantMix={state.vibrantMix} />
      {withAudio && <SoundtrackLayer cues={config.sfxCues} />}

      <GiliNativeHost className="w-full h-full">
        <PioneerSplitLayout
          layout={layout}
          visual={
            state.inFinaleHero ? (
              <FinaleHeroLaptop
                stageW={stageW}
                stageH={stageH}
                baseScale={baseScale}
                finalePop={state.finalePop}
              />
            ) : state.inComparePhase ? (
              <SolidVsLiquidComparison
                layout={layout}
                stageW={stageW}
                stageH={stageH}
                baseScale={baseScale}
                compareOpacity={state.compareOpacity}
                solidPop={state.solidPop}
                liquidPop={state.liquidPop}
                handoffLaptopOpacity={state.handoffLaptopOpacity}
                handoffWallpaperMix={state.vibrantMix}
                handoffTheme="liquid"
              />
            ) : (
              laptopVisual
            )
          }
          copy={
            state.inFinaleHero ? (
              <FinaleHeroCta
                layout={layout}
                finalePop={state.finalePop}
                subtitleSize={preset.subheadlineSize}
                headlineDelayFrames={state.finaleHeadlineDelay}
                headlineKey={`${variant}-finale`}
              />
            ) : (
              activeCopy
            )
          }
          topVisualHeight={state.inFinaleHero ? 960 : 990}
          copyTop={state.inFinaleHero ? 1084 : 1128}
        />
      </GiliNativeHost>
    </AbsoluteFill>
  );
};

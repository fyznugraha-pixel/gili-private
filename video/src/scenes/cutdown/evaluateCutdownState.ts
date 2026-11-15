import { interpolate } from "remotion";
import { EASE_GILI_IN_OUT, clampedInterpolate, giliSpring } from "../../theme/timing";
import type { VideoLayoutMode } from "../../theme/layoutPresets";
import type { GiliThemeMode } from "../../theme/tokens";
import type { NotchPanelTab } from "../../components/gili/GiliNotchShowcase";
import type { NotchVisualState } from "../../components/gili/GiliNotchShell";
import type { DockShowcaseVariant } from "../../components/gili/GiliDockShowcase";
import type { GiliFlyoutKind } from "../../components/gili/GiliFlyoutsShowcase";
import type { ShelfTransferMode } from "../../../../src/types/shelfTransfer";

export interface CutdownFrameState {
  clutterOpacity: number;
  giliReveal: number;
  cursorOpacity: number;
  camZoom: number;
  camPanX: number;
  camPanY: number;
  vibrantMix: number;
  notchPanel: NotchPanelTab;
  notchMorphFrom?: NotchVisualState;
  notchMorphProgress: number;
  notchTheme: GiliThemeMode;
  focusMode: "Normal" | "DND";
  isHotspotOn: boolean;
  transferModalMode: ShelfTransferMode;
  todoDoneClicked: boolean;
  dockVariant: DockShowcaseVariant;
  dockBottomOffset: number;
  useRichDockConfig: boolean;
  useFlyoutDockConfig: boolean;
  miniPlayerReveal: number;
  dragFileOpacity: number;
  dragFileX: number;
  dragFileY: number;
  showAddModuleModal: boolean;
  modalReveal: number;
  modalScrollY: number;
  activeFlyout: GiliFlyoutKind | null;
  flyoutPopScale: number;
  flyoutAnchorLeft?: number;
  flyoutAnchorRight?: number;
  inComparePhase: boolean;
  inFinaleHero: boolean;
  handoffLaptopOpacity: number;
  compareOpacity: number;
  solidPop: number;
  liquidPop: number;
  finalePop: number;
  finaleHeadlineDelay: number;
}

export function evaluateCutdown30s(
  frame: number,
  fps: number,
  layout: VideoLayoutMode
): CutdownFrameState {
  const clutterOpacity = clampedInterpolate(frame, [54, 78], [1, 0]);
  const giliReveal = clampedInterpolate(frame, [62, 86], [0, 1]);
  const cursorOpacity =
    clampedInterpolate(frame, [118, 140], [0, 1]) * clampedInterpolate(frame, [1490, 1510], [1, 0]);

  const notchCompactSpring = giliSpring(frame, fps, "snappy", 72);
  const hoverSpring = giliSpring(frame, fps, "snappy", 156);
  const expandSpring = giliSpring(frame, fps, "smooth", 180);
  const collapseMiniSpring = giliSpring(frame, fps, "smooth", 468);
  const shelfHoverSpring = giliSpring(frame, fps, "snappy", 648);
  const shelfOpenSpring = giliSpring(frame, fps, "smooth", 684);
  const shelfCloseSpring = giliSpring(frame, fps, "smooth", 836);
  const todoOpenSpring = giliSpring(frame, fps, "smooth", 864);
  const aiOpenSpring = giliSpring(frame, fps, "smooth", 942);
  const sweepIdleSpring = giliSpring(frame, fps, "smooth", 1020);

  let notchPanel: NotchPanelTab = "idle_compact";
  let notchMorphFrom: NotchVisualState | undefined;
  let notchMorphProgress = 1;

  if (frame < 72) {
    notchPanel = "idle_compact";
  } else if (frame < 156) {
    notchPanel = "idle_media";
    notchMorphFrom = "compact";
    notchMorphProgress = notchCompactSpring;
  } else if (frame < 180) {
    notchPanel = "hover_media";
    notchMorphFrom = "idle";
    notchMorphProgress = hoverSpring;
  } else if (frame < 360) {
    notchPanel = "control_center";
    notchMorphFrom = "hover";
    notchMorphProgress = expandSpring;
  } else if (frame < 468) {
    notchPanel = "media_lyrics";
  } else if (frame < 648) {
    notchPanel = "idle_media";
    notchMorphFrom = "expanded";
    notchMorphProgress = collapseMiniSpring;
  } else if (frame < 684) {
    notchPanel = "hover_media";
    notchMorphFrom = "idle";
    notchMorphProgress = shelfHoverSpring;
  } else if (frame < 836) {
    notchPanel = "drop_shelf";
    notchMorphFrom = "hover";
    notchMorphProgress = shelfOpenSpring;
  } else if (frame < 864) {
    notchPanel = "idle_media";
    notchMorphFrom = "expanded";
    notchMorphProgress = shelfCloseSpring;
  } else if (frame < 942) {
    notchPanel = "quick_todo";
    notchMorphFrom = "idle";
    notchMorphProgress = todoOpenSpring;
  } else if (frame < 1020) {
    notchPanel = "quick_ai";
    notchMorphFrom = "quick_todo";
    notchMorphProgress = aiOpenSpring;
  } else {
    notchPanel = "idle_media";
    if (frame < 1060) {
      notchMorphFrom = "quick_ai";
      notchMorphProgress = sweepIdleSpring;
    }
  }

  const miniPlayerReveal =
    frame >= 468 && frame < 608
      ? giliSpring(frame, fps, "smooth", 472) * clampedInterpolate(frame, [584, 608], [1, 0])
      : 0;

  const dragProgress = interpolate(frame, [616, 684], [0, 1], {
    easing: EASE_GILI_IN_OUT,
    extrapolateLeft: "clamp",
    extrapolateRight: "clamp",
  });
  const dragFileOpacity =
    frame >= 596 && frame < 688
      ? clampedInterpolate(frame, [596, 612], [0, 1]) * clampedInterpolate(frame, [676, 688], [1, 0])
      : 0;
  const dragFileX = interpolate(dragProgress, [0, 1], [720, 540]);
  const dragFileY = interpolate(dragProgress, [0, 1], [310, 48]);

  const showAddModuleModal = frame >= 1196 && frame < 1296;
  const modalReveal =
    showAddModuleModal
      ? giliSpring(frame, fps, "smooth", 1196) * clampedInterpolate(frame, [1278, 1296], [1, 0])
      : 0;
  const modalScrollY = clampedInterpolate(frame, [1206, 1280], [0, 110]);

  let activeFlyout: GiliFlyoutKind | null = null;
  let flyoutPopScale = 0;
  let flyoutAnchorLeft: number | undefined;
  let flyoutAnchorRight: number | undefined;
  let flyoutStepPanX = 0;

  if (frame >= 1296 && frame < 1512) {
    if (frame < 1368) {
      activeFlyout = "start";
      flyoutAnchorLeft = 162;
      flyoutStepPanX = clampedInterpolate(frame, [1296, 1318], [0, 105]);
      flyoutPopScale = giliSpring(frame - 1296, fps, "snappy", 2);
    } else if (frame < 1440) {
      activeFlyout = "quickSettings";
      flyoutAnchorRight = 245;
      flyoutStepPanX = clampedInterpolate(frame, [1368, 1390], [105, -90]);
      flyoutPopScale = giliSpring(frame - 1368, fps, "snappy", 2);
    } else {
      activeFlyout = "notificationsCalendar";
      flyoutAnchorRight = 104;
      flyoutStepPanX =
        frame >= 1482
          ? clampedInterpolate(frame, [1482, 1512], [-105, 0])
          : clampedInterpolate(frame, [1440, 1462], [-90, -105]);
      flyoutPopScale =
        frame >= 1484
          ? clampedInterpolate(frame, [1484, 1506], [1, 0])
          : giliSpring(frame - 1440, fps, "snappy", 2);
    }
  }

  const camZoom = clampedInterpolate(
    frame,
    [0, 68, 144, 180, 360, 468, 520, 612, 684, 864, 1020, 1080, 1136, 1200, 1296, 1482, 1512],
    [0.96, 1.0, 1.14, 1.35, 1.35, 1.35, 1.06, 1.06, 1.35, 1.35, 1.35, 1.24, 1.42, 1.15, layout === "9x16" ? 1.22 : 1.14, 1.22, 1.0]
  );
  const basePanY9 = clampedInterpolate(
    frame,
    [0, 100, 144, 180, 468, 520, 612, 684, 1020, 1080, 1136, 1200, 1296, 1482, 1512],
    [0, 0, 24, 58, 58, 12, 12, 64, 64, -115, -125, -12, -20, -20, 0]
  );
  const basePanY16 = clampedInterpolate(
    frame,
    [0, 100, 144, 180, 468, 520, 612, 684, 1020, 1080, 1136, 1200, 1296, 1482, 1512],
    [0, 0, 16, 72, 72, 8, 8, 72, 72, -80, -88, -8, -32, -32, 0]
  );

  const dockPanX =
    frame >= 1080 && frame < 1296
      ? clampedInterpolate(frame, [1080, 1128, 1188, 1208], [0, 56, -72, 0])
      : 0;
  const rawPanX = frame >= 1296 && frame < 1512 ? flyoutStepPanX : dockPanX;

  const vibrantMix =
    frame < 1468
      ? 0
      : frame < 1512
      ? clampedInterpolate(frame, [1468, 1512], [0, 0.3])
      : clampedInterpolate(frame, [1512, 1546], [0.3, 1]);

  const isLiquidDock = frame >= 1468;
  const isFloatingDock = frame >= 1128;
  const dockVariant: DockShowcaseVariant = !isFloatingDock
    ? "solidAnchored"
    : isLiquidDock
    ? "liquidFloating"
    : "solidFloating";

  const inComparePhase = frame >= 1512 && frame < 1632;
  const inFinaleHero = frame >= 1632;

  return {
    clutterOpacity,
    giliReveal,
    cursorOpacity,
    camZoom,
    camPanX: layout === "9x16" ? rawPanX : rawPanX * 0.7,
    camPanY: layout === "9x16" ? basePanY9 : basePanY16,
    vibrantMix,
    notchPanel,
    notchMorphFrom,
    notchMorphProgress,
    notchTheme: isLiquidDock ? "liquid" : "solid",
    focusMode: frame >= 252 && frame < 360 ? "DND" : "Normal",
    isHotspotOn: frame >= 288 && frame < 360,
    transferModalMode: frame >= 756 && frame < 836 ? "send" : "idle",
    todoDoneClicked: frame >= 908,
    dockVariant,
    dockBottomOffset: isFloatingDock ? 8 : 0,
    useRichDockConfig: frame >= 1128 && frame < 1296,
    useFlyoutDockConfig: frame >= 1296 && frame < 1512,
    miniPlayerReveal,
    dragFileOpacity,
    dragFileX,
    dragFileY,
    showAddModuleModal,
    modalReveal,
    modalScrollY,
    activeFlyout,
    flyoutPopScale,
    flyoutAnchorLeft,
    flyoutAnchorRight,
    inComparePhase,
    inFinaleHero,
    handoffLaptopOpacity: clampedInterpolate(frame, [1512, 1536], [1, 0]),
    compareOpacity: clampedInterpolate(frame, [1614, 1634], [1, 0]),
    solidPop: giliSpring(frame, fps, "smooth", 1516),
    liquidPop: giliSpring(frame, fps, "smooth", 1546),
    finalePop: giliSpring(frame, fps, "gentle", 1634),
    finaleHeadlineDelay: 1628,
  };
}

export function evaluateCutdown15s(
  frame: number,
  fps: number,
  layout: VideoLayoutMode
): CutdownFrameState {
  const clutterOpacity = clampedInterpolate(frame, [52, 76], [1, 0]);
  const giliReveal = clampedInterpolate(frame, [62, 84], [0, 1]);
  const cursorOpacity =
    clampedInterpolate(frame, [118, 140], [0, 1]) * clampedInterpolate(frame, [626, 646], [1, 0]);

  const notchCompactSpring = giliSpring(frame, fps, "snappy", 72);
  const hoverSpring = giliSpring(frame, fps, "snappy", 152);
  const expandSpring = giliSpring(frame, fps, "smooth", 172);
  const closeShelfSpring = giliSpring(frame, fps, "smooth", 428);

  let notchPanel: NotchPanelTab = "idle_compact";
  let notchMorphFrom: NotchVisualState | undefined;
  let notchMorphProgress = 1;

  if (frame < 72) {
    notchPanel = "idle_compact";
  } else if (frame < 152) {
    notchPanel = "idle_media";
    notchMorphFrom = "compact";
    notchMorphProgress = notchCompactSpring;
  } else if (frame < 172) {
    notchPanel = "hover_media";
    notchMorphFrom = "idle";
    notchMorphProgress = hoverSpring;
  } else if (frame < 288) {
    notchPanel = "control_center";
    notchMorphFrom = "hover";
    notchMorphProgress = expandSpring;
  } else if (frame < 348) {
    notchPanel = "media_lyrics";
  } else if (frame < 428) {
    notchPanel = "drop_shelf";
  } else {
    notchPanel = "idle_media";
    if (frame < 462) {
      notchMorphFrom = "expanded";
      notchMorphProgress = closeShelfSpring;
    }
  }

  const showFlyout = frame >= 526 && frame < 648;
  const flyoutPopScale = showFlyout
    ? frame >= 618
      ? clampedInterpolate(frame, [618, 644], [1, 0])
      : giliSpring(frame - 526, fps, "snappy", 2)
    : 0;

  const camZoom = clampedInterpolate(
    frame,
    [0, 68, 144, 176, 428, 464, 526, 614, 648],
    [0.96, 1.0, 1.16, 1.35, 1.35, 1.32, layout === "9x16" ? 1.2 : 1.14, layout === "9x16" ? 1.2 : 1.14, 1.0]
  );
  const basePanY9 = clampedInterpolate(
    frame,
    [0, 100, 144, 176, 428, 464, 526, 614, 648],
    [0, 0, 28, 58, 58, -110, -20, -20, 0]
  );
  const basePanY16 = clampedInterpolate(
    frame,
    [0, 100, 144, 176, 428, 464, 526, 614, 648],
    [0, 0, 16, 72, 72, -84, -32, -32, 0]
  );

  const rawPanX =
    frame >= 464 && frame < 526
      ? clampedInterpolate(frame, [464, 514], [48, -32])
      : frame >= 526 && frame < 648
      ? clampedInterpolate(frame, [526, 548, 614, 648], [-32, -92, -92, 0])
      : 0;

  const vibrantMix =
    frame < 596
      ? 0
      : frame < 648
      ? clampedInterpolate(frame, [596, 648], [0, 0.3])
      : clampedInterpolate(frame, [648, 680], [0.3, 1]);

  const isLiquidDock = frame >= 596;
  const isFloatingDock = frame >= 486;

  return {
    clutterOpacity,
    giliReveal,
    cursorOpacity,
    camZoom,
    camPanX: layout === "9x16" ? rawPanX : rawPanX * 0.7,
    camPanY: layout === "9x16" ? basePanY9 : basePanY16,
    vibrantMix,
    notchPanel,
    notchMorphFrom,
    notchMorphProgress,
    notchTheme: isLiquidDock ? "liquid" : "solid",
    focusMode: frame >= 228 && frame < 288 ? "DND" : "Normal",
    isHotspotOn: false,
    transferModalMode: frame >= 354 && frame < 428 ? "send" : "idle",
    todoDoneClicked: false,
    dockVariant: !isFloatingDock ? "solidAnchored" : isLiquidDock ? "liquidFloating" : "solidFloating",
    dockBottomOffset: isFloatingDock ? 8 : 0,
    useRichDockConfig: frame >= 486 && frame < 526,
    useFlyoutDockConfig: showFlyout,
    miniPlayerReveal: 0,
    dragFileOpacity: 0,
    dragFileX: 0,
    dragFileY: 0,
    showAddModuleModal: false,
    modalReveal: 0,
    modalScrollY: 0,
    activeFlyout: showFlyout ? "quickSettings" : null,
    flyoutPopScale,
    flyoutAnchorRight: showFlyout ? 245 : undefined,
    inComparePhase: frame >= 648 && frame < 756,
    inFinaleHero: frame >= 756,
    handoffLaptopOpacity: clampedInterpolate(frame, [648, 672], [1, 0]),
    compareOpacity: clampedInterpolate(frame, [740, 758], [1, 0]),
    solidPop: giliSpring(frame, fps, "smooth", 652),
    liquidPop: giliSpring(frame, fps, "smooth", 682),
    finalePop: giliSpring(frame, fps, "gentle", 758),
    finaleHeadlineDelay: 752,
  };
}

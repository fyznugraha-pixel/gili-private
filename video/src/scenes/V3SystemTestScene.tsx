import React from "react";
import { AbsoluteFill, Sequence, useCurrentFrame, useVideoConfig } from "remotion";
import { GILI_ACCENTS } from "../theme/tokens";
import { clampedInterpolate, giliSpring } from "../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../theme/layoutPresets";
import { GiliWallpaper } from "../components/base/GiliWallpaper";
import { CameraStage, ScreenFrame } from "../components/base/ScreenFrame";
import { LaptopScreenFrame } from "../components/base/LaptopScreenFrame";
import { FeatureBadge } from "../components/base/FeatureBadge";
import { KineticHeadline } from "../components/base/KineticHeadline";
import { AnimatedCursor } from "../components/base/AnimatedCursor";
import { SceneTransition } from "../components/base/SceneTransition";
import { GiliNativeHost } from "../components/gili/GiliNativeHost";
import { GiliNotchShowcase } from "../components/gili/GiliNotchShowcase";
import { GiliDockShowcase } from "../components/gili/GiliDockShowcase";
import { GiliFlyoutsShowcase, GiliFlyoutKind } from "../components/gili/GiliFlyoutsShowcase";

export interface V3SystemTestProps {
  layout?: VideoLayoutMode;
  showSafeZoneDebug?: boolean;
}

const SegmentNotchMorph: React.FC<{ layout: VideoLayoutMode }> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);
  const morphToExpanded = giliSpring(frame, fps, "smooth", 34);
  const morphIdle = giliSpring(frame, fps, "snappy", 8);

  const inCompactPhase = frame < 8;
  const inExpandedPhase = frame >= 34;

  const panel = inExpandedPhase ? "control_center" : inCompactPhase ? "idle_compact" : "idle_media";
  const morphFrom = inExpandedPhase ? "idle" : inCompactPhase ? undefined : "compact";
  const morphProgress = inExpandedPhase ? morphToExpanded : inCompactPhase ? 1 : morphIdle;

  const cursorNode = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 740, y: 390 },
        { frame: 28, x: 540, y: 18 },
        { frame: 34, x: 540, y: 18, clickAtFrame: 32 },
        { frame: 72, x: 615, y: 148, clickAtFrame: 72 },
      ]}
      scale={1.35}
    />
  );

  const laptopNode = (
    <LaptopScreenFrame
      screenWidth={1080}
      screenHeight={640}
      scale={layout === "9x16" ? 0.75 : 0.84}
      wallpaper="darkSapphire"
      showMockWorkspace
      notchSlot={
        <GiliNotchShowcase
          panel={panel}
          morphFromState={morphFrom}
          morphProgress={morphProgress}
          theme="solid"
          scale={1}
          focusMode={frame > 65 ? "DND" : "Normal"}
          isHotspotOn={frame > 78}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={cursorNode}
    />
  );

  if (layout === "16x9") {
    return (
      <CameraStage zoomFrom={1.03} zoomTo={1} durationFrames={120}>
        <SceneTransition>
          <ScreenFrame layout={layout} showSafeZoneDebug={false}>
            <div className="grid grid-cols-12 gap-8 items-center h-full">
              <div className="col-span-5 flex flex-col gap-5">
                <FeatureBadge
                  label="LAPTOP MOCKUP // NOTCH + DOCK"
                  accentColor={GILI_ACCENTS.sapphire}
                  fontSize={preset.badgeSize}
                />
                <KineticHeadline
                  lines={["Layar laptop Windows", "langsung naik level."]}
                  subtitle="Notch hidup di atas plus Dock rapi di bawah, nyatu seamless di kerjaan lo."
                  accentWord="level."
                  accentColor={GILI_ACCENTS.cyan}
                  fontSize={52}
                  subtitleSize={24}
                  delayFrames={4}
                />
                <div className="flex flex-col items-start gap-3 mt-4">
                  <FeatureBadge
                    label="FLOATING ISLAND // PENGINGAT MINUM"
                    accentColor={GILI_ACCENTS.cyan}
                    fontSize={15}
                    delayFrames={0}
                  />
                  <GiliNotchShowcase
                    panel="water_toast"
                    theme="liquid"
                    isIsland
                    scale={1.05}
                  />
                </div>
              </div>

              <div className="col-span-7 flex justify-center">
                {laptopNode}
              </div>
            </div>
          </ScreenFrame>
        </SceneTransition>
      </CameraStage>
    );
  }

  return (
    <CameraStage zoomFrom={1.03} zoomTo={1} durationFrames={120}>
      <SceneTransition>
        <ScreenFrame layout={layout} showSafeZoneDebug={false}>
          <div className="flex flex-col gap-5">
            <FeatureBadge
              label="LAPTOP MOCKUP // NOTCH + DOCK"
              accentColor={GILI_ACCENTS.sapphire}
              fontSize={preset.badgeSize}
            />
            <KineticHeadline
              lines={["Layar laptop Windows", "langsung naik level."]}
              subtitle="Notch hidup di atas plus Dock rapi di bawah, nyatu seamless di kerjaan lo."
              accentWord="level."
              accentColor={GILI_ACCENTS.cyan}
              fontSize={preset.headlineSize}
              subtitleSize={preset.subheadlineSize}
              delayFrames={4}
            />
          </div>

          <div className="mt-8 flex flex-col items-center gap-8">
            {laptopNode}

            <div className="flex flex-col items-center gap-3 mt-2">
              <FeatureBadge
                label="FLOATING ISLAND // PENGINGAT MINUM"
                accentColor={GILI_ACCENTS.cyan}
                fontSize={16}
                delayFrames={0}
                alignSelf="center"
              />
              <GiliNotchShowcase
                panel="water_toast"
                theme="liquid"
                isIsland
                scale={1.25}
              />
            </div>
          </div>
        </ScreenFrame>
      </SceneTransition>
    </CameraStage>
  );
};

const SegmentMediaShelfTodo: React.FC<{ layout: VideoLayoutMode }> = ({ layout }) => {
  const preset = getLayoutPreset(layout);
  const frame = useCurrentFrame();
  const cardRise = clampedInterpolate(frame, [10, 40], [20, 0]);

  return (
    <SceneTransition>
      <ScreenFrame layout={layout}>
        <div className="flex flex-col gap-4">
          <FeatureBadge
            label="MEDIA + LIRIK + SHELF // LIQUID GLASS"
            accentColor={GILI_ACCENTS.lavender}
            fontSize={preset.badgeSize}
          />
          <KineticHeadline
            lines={["Musik, lirik, sama drop file", "numpuk rapi di notch."]}
            subtitle="Tarik berkas atau cek To-Do kilat tanpa nutup kerjaan utama."
            accentWord="rapi"
            accentColor={GILI_ACCENTS.lavender}
            fontSize={layout === "9x16" ? 58 : 50}
            subtitleSize={preset.subheadlineSize}
          />
        </div>

        <div
          className={`mt-5 flex ${
            layout === "9x16" ? "flex-col items-center gap-5" : "flex-row flex-wrap justify-center gap-6"
          }`}
          style={{ transform: `translateY(${cardRise}px)` }}
        >
          <GiliNotchShowcase
            panel="media_lyrics"
            theme="liquid"
            scale={layout === "9x16" ? 1.06 : 0.88}
            mediaSecondsOffset={1.2}
          />
          <GiliNotchShowcase
            panel="drop_shelf"
            theme="solid"
            isIsland
            scale={layout === "9x16" ? 1.06 : 0.88}
          />
          {layout === "9x16" && (
            <GiliNotchShowcase
              panel="quick_todo"
              theme="liquid"
              isIsland
              scale={1.06}
            />
          )}
        </div>
      </ScreenFrame>
    </SceneTransition>
  );
};

const SegmentDockAndModules: React.FC<{ layout: VideoLayoutMode }> = ({ layout }) => {
  const preset = getLayoutPreset(layout);

  if (layout === "16x9") {
    return (
      <SceneTransition>
        <ScreenFrame layout={layout}>
          <div className="grid grid-cols-12 gap-8 items-start h-full">
            <div className="col-span-6 flex flex-col gap-6 pt-2">
              <FeatureBadge
                label="TASKBAR DOCK // SOLID VS LIQUID"
                accentColor={GILI_ACCENTS.emerald}
                fontSize={preset.badgeSize}
              />
              <KineticHeadline
                lines={["Pilih vibe lo sendiri:", "Solid tegas atau", "Liquid bening."]}
                subtitle="Dock nempel atau floating, plus galeri 40+ modul dari monitor CPU sampai Pomodoro."
                accentWord="Liquid"
                accentColor={GILI_ACCENTS.emerald}
                fontSize={52}
                subtitleSize={24}
              />
              <div className="flex flex-col gap-2 pt-2">
                <span className="text-[12px] font-semibold tracking-wider uppercase text-zinc-400">
                  Solid Anchored Dock
                </span>
                <GiliDockShowcase variant="solidAnchored" width={820} />
              </div>
              <div className="flex flex-col gap-2">
                <span className="text-[12px] font-semibold tracking-wider uppercase text-zinc-300">
                  Solid Floating Dock
                </span>
                <GiliDockShowcase variant="solidFloating" width={820} />
              </div>
              <div className="flex flex-col gap-2">
                <span className="text-[12px] font-semibold tracking-wider uppercase text-sky-300">
                  Liquid Glass Floating Dock
                </span>
                <GiliDockShowcase variant="liquidFloating" width={820} />
              </div>
            </div>

            <div className="col-span-6 flex justify-center">
              <GiliDockShowcase
                variant="liquidFloating"
                width={800}
                modalHeight={740}
                showAddModuleDialog
              />
            </div>
          </div>
        </ScreenFrame>
      </SceneTransition>
    );
  }

  return (
    <SceneTransition>
      <ScreenFrame layout={layout}>
        <div className="flex flex-col gap-4">
          <FeatureBadge
            label="TASKBAR DOCK // SOLID VS LIQUID"
            accentColor={GILI_ACCENTS.emerald}
            fontSize={preset.badgeSize}
          />
          <KineticHeadline
            lines={["Pilih vibe lo sendiri:", "Solid tegas atau Liquid bening."]}
            subtitle="Komplit sama galeri 40+ modul dari monitor CPU sampai Pomodoro."
            accentWord="Liquid"
            accentColor={GILI_ACCENTS.emerald}
            fontSize={56}
            subtitleSize={preset.subheadlineSize}
          />
        </div>

        <div className="mt-7 flex flex-col items-center gap-5 w-full">
          <div className="flex flex-col items-center gap-2 w-full">
            <span className="text-[13px] font-semibold tracking-wider uppercase text-zinc-400">
              Solid Floating Dock
            </span>
            <GiliDockShowcase variant="solidFloating" width={860} />
          </div>

          <div className="flex flex-col items-center gap-2 w-full">
            <span className="text-[13px] font-semibold tracking-wider uppercase text-sky-300">
              Liquid Glass Floating Dock
            </span>
            <GiliDockShowcase
              variant="liquidFloating"
              width={860}
              modalHeight={560}
              showAddModuleDialog
            />
          </div>
        </div>
      </ScreenFrame>
    </SceneTransition>
  );
};

const FLYOUT_TEST_GRID: { kind: GiliFlyoutKind; theme: "solid" | "liquid"; tag: string }[] = [
  { kind: "start", theme: "solid", tag: "Start Menu (Solid)" },
  { kind: "quickSettings", theme: "liquid", tag: "Quick Settings (Liquid)" },
  { kind: "volume", theme: "solid", tag: "Mixer Audio (Solid)" },
  { kind: "notificationsCalendar", theme: "liquid", tag: "Notifikasi & Kalender (Liquid)" },
  { kind: "search", theme: "solid", tag: "Pencarian Kilat (Solid)" },
  { kind: "tray", theme: "liquid", tag: "System Tray (Liquid)" },
];

const SegmentFlyoutsComparison: React.FC<{ layout: VideoLayoutMode }> = ({ layout }) => {
  const preset = getLayoutPreset(layout);

  return (
    <SceneTransition>
      <ScreenFrame layout={layout}>
        <div className="flex flex-col gap-3">
          <FeatureBadge
            label="SISTEM FLYOUT // SOLID & LIQUID"
            accentColor={GILI_ACCENTS.amber}
            fontSize={preset.badgeSize}
          />
          <KineticHeadline
            lines={["Semua jendela sistem,", "satu bahasa desain."]}
            subtitle="Start, pencarian, mixer suara, sampai pusat notifikasi selaras total."
            accentWord="satu"
            accentColor={GILI_ACCENTS.amber}
            fontSize={layout === "9x16" ? 54 : 46}
            subtitleSize={layout === "9x16" ? 24 : 22}
          />
        </div>

        <div
          className="mt-6 grid gap-4 w-full"
          style={{
            gridTemplateColumns: layout === "9x16" ? "repeat(2, minmax(0, 1fr))" : "repeat(3, minmax(0, 1fr))",
          }}
        >
          {FLYOUT_TEST_GRID.map((item) => {
            const boxH = layout === "9x16" ? 318 : 306;
            const scale = layout === "9x16" ? 0.68 : 0.65;
            const rawW = item.kind === "tray" ? 340 : 460;
            const rawH = Math.round(boxH / scale);
            return (
              <div key={item.kind} className="flex flex-col items-center gap-1.5">
                <span className="text-[12px] font-medium text-zinc-300">{item.tag}</span>
                <div
                  className="flex items-center justify-center overflow-hidden"
                  style={{ height: boxH, width: "100%" }}
                >
                  <GiliFlyoutsShowcase
                    flyout={item.kind}
                    theme={item.theme}
                    width={rawW}
                    height={rawH}
                    scale={scale}
                  />
                </div>
              </div>
            );
          })}
        </div>
      </ScreenFrame>
    </SceneTransition>
  );
};

export const V3SystemTestScene: React.FC<V3SystemTestProps> = ({
  layout = "9x16",
}) => {
  const frame = useCurrentFrame();
  const wallpaperVariant = frame < 120 ? "darkSapphire" : "vibrantLiquid";

  return (
    <AbsoluteFill>
      <GiliWallpaper variant={wallpaperVariant} />
      <GiliNativeHost className="w-full h-full">
        <Sequence durationInFrames={120}>
          <SegmentNotchMorph layout={layout} />
        </Sequence>
        <Sequence from={120} durationInFrames={120}>
          <SegmentMediaShelfTodo layout={layout} />
        </Sequence>
        <Sequence from={240} durationInFrames={120}>
          <SegmentDockAndModules layout={layout} />
        </Sequence>
        <Sequence from={360} durationInFrames={120}>
          <SegmentFlyoutsComparison layout={layout} />
        </Sequence>
      </GiliNativeHost>
    </AbsoluteFill>
  );
};

import React, { useEffect, useRef } from "react";
import { NotchSurface } from "../components/ui/NotchSurface";
import { IdleSlotView, type IdleRuntimeData } from "../components/ui/IdleLayoutSetting";
import { AudioVisualizer } from "../components/ui/AudioVisualizer";
import { UniformHudPill, AutoLayoutNotifCard } from "../components/ui/NotchNotifications";
import { PanelFrame } from "../components/ui/PanelNavHeader";
import { ScrollingText } from "../components/ui/ScrollingText";
import { setLanguage } from "../services/i18n";
import { NotchTabsParityView } from "./NotchTabsParityView";

const FIXED_DATE = new Date(2026, 10, 24, 9, 41, 0);

function installParityMocks() {
  if (typeof window === "undefined") return;
  const w = window as any;
  if (!w.__TAURI_INTERNALS__) {
    w.__TAURI_INTERNALS__ = {
      invoke: async (cmd: string) => {
        if (cmd === "is_miniplayer_open") return false;
        if (cmd === "get_lyrics_offset") return 0;
        if (cmd.startsWith("plugin:event|")) return 0;
        if (cmd === "get_audio_endpoints") {
          return [{ id: "spk-1", name: "Speakers (Realtek Audio)", device_type: "speakers", is_default: true }];
        }
        if (cmd === "get_audio_sessions") {
          return [
            { pid: 101, name: "Spotify.exe", path: null, volume: 0.82, muted: false },
            { pid: 102, name: "Discord.exe", path: null, volume: 0.55, muted: false },
          ];
        }
        return null;
      },
      transformCallback: () => 0,
      unregisterCallback: () => {},
      metadata: { currentWindow: { label: "main" } },
    };
  }
}

function createGradientCoverDataUrl(): string {
  const c = document.createElement("canvas");
  c.width = 64;
  c.height = 64;
  const ctx = c.getContext("2d");
  if (!ctx) return "";
  const img = ctx.createImageData(64, 64);
  for (let y = 0; y < 64; y++) {
    const ty = y / 63;
    for (let x = 0; x < 64; x++) {
      const tx = x / 63;
      const t = Math.min(1, Math.max(0, tx * 0.5 + ty * 0.5));
      const idx = (y * 64 + x) * 4;
      img.data[idx] = Math.round(239 * (1 - t) + 59 * t);
      img.data[idx + 1] = Math.round(68 * (1 - t) + 130 * t);
      img.data[idx + 2] = Math.round(68 * (1 - t) + 246 * t);
      img.data[idx + 3] = 255;
    }
  }
  ctx.putImageData(img, 0, 0);
  return c.toDataURL("image/png");
}

const COVER_URL = typeof document !== "undefined" ? createGradientCoverDataUrl() : "";

const EXPANDED_TABS = [
  "media_expanded",
  "quick_control",
  "todo",
  "pomodoro",
  "drop_shelf",
  "sys_monitor",
  "clipboard",
  "mini_note",
];

export const NotchParityHarness: React.FC<{ target: string }> = ({ target }) => {
  installParityMocks();
  const pillRef = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    setLanguage("en");
    document.documentElement.classList.remove("light");
    document.body.style.margin = "0";
    document.body.style.overflow = "hidden";
  }, [target]);

  const isRichBg = target === "notch-idle-island-glass" || target === "notch-hud-volume";
  const bgStyle: React.CSSProperties = isRichBg
    ? {
        background: "linear-gradient(180deg, rgb(26, 39, 68) 0%, rgb(42, 56, 94) 50%, rgb(24, 34, 60) 100%)",
      }
    : { background: "rgb(20, 25, 38)" };

  const scene = (() => {
    switch (target) {
      case "notch-idle-solid":
        return {
          w: 196,
          h: 32,
          shape: "notch" as const,
          theme: "solid" as const,
          withEars: true,
          isExpanded: false,
          opacity: 1,
          blur: 0,
          topOffset: 0,
        };
      case "notch-idle-island-glass":
        return {
          w: 232,
          h: 32,
          shape: "island" as const,
          theme: "glass" as const,
          withEars: false,
          isExpanded: false,
          opacity: 0.78,
          blur: 68,
          topOffset: 14,
        };
      case "notch-idle-media":
        return {
          w: 264,
          h: 48,
          shape: "notch" as const,
          theme: "solid" as const,
          withEars: true,
          isExpanded: false,
          opacity: 1,
          blur: 0,
          topOffset: 0,
        };
      case "notch-hud-volume":
        return {
          w: 250,
          h: 48,
          shape: "island" as const,
          theme: "glass" as const,
          withEars: false,
          isExpanded: false,
          opacity: 0.78,
          blur: 68,
          topOffset: 14,
        };
      case "notch-hud-notif":
        return {
          w: 372,
          h: 88,
          shape: "notch" as const,
          theme: "solid" as const,
          withEars: true,
          isExpanded: true,
          opacity: 1,
          blur: 0,
          topOffset: 0,
        };
      case "notch-tab-notif":
        return {
          w: 680,
          h: 376,
          shape: "notch" as const,
          theme: "solid" as const,
          withEars: true,
          isExpanded: true,
          opacity: 1,
          blur: 0,
          topOffset: 0,
        };
      case "notch-tab-aichat":
        return {
          w: 680,
          h: 430,
          shape: "notch" as const,
          theme: "solid" as const,
          withEars: true,
          isExpanded: true,
          opacity: 1,
          blur: 0,
          topOffset: 0,
        };
      case "notch-expanded-frame":
      default:
        return {
          w: 680,
          h: 292,
          shape: "notch" as const,
          theme: "solid" as const,
          withEars: true,
          isExpanded: true,
          opacity: 1,
          blur: 0,
          topOffset: 0,
        };
    }
  })();

  const idleData: IdleRuntimeData = {
    battery: { percent: 84, is_charging: true },
    time: FIXED_DATE,
    dateDisplay: "24 Nov",
    fullDateTitle: "Tue, 24 Nov",
    weather: { temp: "28°C", code: 0 },
    networkPing: 24,
    pendingTodosCount: 2,
    stashedFilesCount: 1,
    unreadNotifCount: 3,
    fps: 60,
    cpuUsage: 24,
    ramUsage: 52,
    focusMode: "Normal",
    optLanguage: "en",
    isLightMode: false,
  };

  return (
    <div
      style={{
        width: "100vw",
        height: "100vh",
        display: "flex",
        justifyContent: "center",
        alignItems: "flex-start",
        paddingTop: scene.topOffset,
        boxSizing: "border-box",
        ...bgStyle,
      }}
    >
      {/* Freeze keyframe animations deterministically for pixel-accurate parity */}
      <style>{`
        .animate-pulse { animation: none !important; }
        .animate-eq-bar { animation: none !important; box-shadow: none !important; }
        .animate-eq-bar:nth-child(1) { transform: scaleY(0.55) !important; }
        .animate-eq-bar:nth-child(2) { transform: scaleY(1.0) !important; }
        .animate-eq-bar:nth-child(3) { transform: scaleY(0.72) !important; }
        .animate-eq-bar:nth-child(4) { transform: scaleY(0.86) !important; }
        .notch-nav-dot.is-active { box-shadow: none !important; }
        .media-control-btn.is-active { box-shadow: none !important; }
        svg *, svg g, svg path, svg circle { animation: none !important; }
      `}</style>

      <div
        ref={pillRef}
        id="notch-pill"
        data-position="top"
        data-notch-shape={scene.shape}
        data-theme-mode={scene.theme}
        data-font-size="default"
        data-idle-size="default"
        data-tab-size="default"
        className="text-white relative shrink-0 bg-transparent"
        style={{
          width: `${scene.w}px`,
          height: `${scene.h}px`,
          borderRadius:
            scene.shape === "island"
              ? `${scene.isExpanded ? 32 : Math.round(scene.h / 2)}px`
              : scene.isExpanded
              ? "0px 0px 24px 24px"
              : "0px 0px 12px 12px",
        }}
      >
        <NotchSurface
          containerRef={pillRef}
          position="top"
          notchShape={scene.shape}
          withEars={scene.withEars}
          isExpanded={scene.isExpanded}
          themeMode={scene.theme}
          opacity={scene.opacity}
          blur={scene.blur}
          isLightMode={false}
        />

        <div className="absolute inset-0 z-10 overflow-hidden rounded-[inherit]">
          {target === "notch-idle-solid" && (
            <div className="absolute inset-0 flex items-center justify-center px-4">
              <div className="flex gap-2.5 items-center justify-center w-full relative z-10">
                <div className="flex items-center shrink-0">
                  <IdleSlotView item="battery" data={idleData} />
                </div>
                <div className="flex items-center shrink-0">
                  <IdleSlotView item="clock" data={idleData} />
                </div>
                <div className="flex items-center shrink-0">
                  <IdleSlotView item="date" data={idleData} />
                </div>
                <div className="flex items-center gap-1.5 shrink-0 ml-0.5">
                  <div className="w-2 h-2 rounded-full bg-[#30d158] shrink-0" />
                </div>
              </div>
            </div>
          )}

          {target === "notch-idle-island-glass" && (
            <div className="absolute inset-0 flex items-center justify-center px-4">
              <div className="flex gap-2.5 items-center justify-center w-full relative z-10">
                <div className="flex items-center shrink-0">
                  <IdleSlotView item="weather" data={idleData} />
                </div>
                <div className="flex items-center shrink-0">
                  <IdleSlotView item="clock" data={idleData} />
                </div>
                <div className="flex items-center shrink-0">
                  <IdleSlotView item="cpu" data={idleData} />
                </div>
                <div className="flex items-center gap-1.5 shrink-0 ml-0.5">
                  <div className="w-2 h-2 rounded-full bg-[#30d158] shrink-0" />
                  <div className="w-2 h-2 rounded-full bg-[#ff9f0a] shrink-0" />
                </div>
              </div>
            </div>
          )}

          {target === "notch-idle-media" && (
            <div className="absolute inset-0 flex items-center justify-between gap-2.5 px-3">
              <div className="w-full flex items-center justify-between gap-2.5 overflow-hidden">
                <div className="w-8 h-8 rounded-[9px] bg-neutral-800/80 border border-white/10 shadow-sm flex items-center justify-center shrink-0 overflow-hidden relative">
                  <img src={COVER_URL} alt="cover" className="w-full h-full object-cover" />
                </div>
                <div className="flex flex-col justify-center overflow-hidden whitespace-nowrap flex-1 min-w-0">
                  <ScrollingText
                    text="Blinding Lights"
                    className="text-[13px] font-semibold tracking-tight leading-[1.2] translate-y-[3.5px] text-white"
                  />
                  <ScrollingText
                    text="The Weeknd"
                    className="text-[10.5px] font-medium leading-[1.2] mt-[1px] text-white/55"
                  />
                </div>
                <div className="flex items-center gap-1.5 shrink-0">
                  <AudioVisualizer isPlaying={true} onToggle={() => {}} />
                </div>
              </div>
            </div>
          )}

          {target === "notch-hud-volume" && (
            <UniformHudPill
              notif={{
                title: "Volume",
                body: "72%",
                icon: "volume",
                type: "volume",
              }}
              isLightMode={false}
              isBot={false}
            />
          )}

          {target === "notch-hud-notif" && (
            <AutoLayoutNotifCard
              notif={{
                appName: "Slack",
                title: "Slack",
                subtitle: "Slack · Design Team",
                headline: "New mockup uploaded for Gili Native",
                secondaryText: "Ready for 1:1 visual parity verification.",
                body: "New mockup uploaded for Gili Native",
                icon: "message",
              }}
              durationMs={999999}
              isBot={false}
              onOpen={() => {}}
              onDismiss={() => {}}
            />
          )}

          {target.startsWith("notch-tab-") && (
            <NotchTabsParityView target={target} coverUrl={COVER_URL} />
          )}

          {target === "notch-expanded-frame" && (
            <PanelFrame
              title="Control Center"
              hasPrev={true}
              hasNext={true}
              onPrev={() => {}}
              onNext={() => {}}
              onToggleSettings={() => {}}
              isSettingsActive={false}
              onToggleNotifications={() => {}}
              isNotificationsActive={false}
              unreadNotificationsCount={3}
              totalPages={EXPANDED_TABS.length}
              currentPageIndex={1}
              tabs={EXPANDED_TABS}
              optLanguage="en"
              battery={{ percent: 88, is_charging: true }}
              time={FIXED_DATE}
              weather={{ temp: "28°C", code: 0 }}
              camActive={true}
              micActive={false}
              isLightMode={false}
              themeMode="solid"
            >
              <div className="w-full h-full px-6 py-2 flex">
                <div className="w-full h-full rounded-[16px] bg-[#14141a] border border-white/[0.08] flex items-center justify-center text-[13px] font-medium text-[#a1a1aa]">
                  Tab Content Area
                </div>
              </div>
            </PanelFrame>
          )}
        </div>
      </div>
    </div>
  );
};

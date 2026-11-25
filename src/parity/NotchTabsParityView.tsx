import React, { useRef } from "react";
import { MediaExpandedPanel } from "../components/ui/MediaExpandedPanel";
import { ControlCenterPanel, type FocusModeOption } from "../components/ui/ControlCenterPanel";
import { VolumeMixerPanel, type AudioSession } from "../components/ui/VolumeMixerPanel";
import { PanelFrame } from "../components/ui/PanelNavHeader";
import type { LyricsData } from "../services/lyricsService";
import { NotchProductivityParityView } from "./NotchProductivityParityView";
import { NotchUtilityParityView } from "./NotchUtilityParityView";

const PRODUCTIVITY_TARGETS = new Set([
  "notch-tab-todo",
  "notch-tab-note",
  "notch-tab-pomodoro",
  "notch-tab-sysmon",
  "notch-tab-water",
  "notch-tab-prayer",
]);

const UTILITY_TARGETS = new Set([
  "notch-tab-shelf",
  "notch-tab-clipboard",
  "notch-tab-notif",
  "notch-tab-aichat",
]);

const FIXED_DATE = new Date(2026, 10, 24, 9, 41, 0);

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

const FOCUS_OPTIONS: FocusModeOption[] = [
  { id: "Normal", label: "Normal", desc: "All notifications active", icon: null, color: "#fbbf24" },
  { id: "DND", label: "Do Not Disturb", desc: "Silence incoming alerts", icon: null, color: "#a5a8ff" },
  { id: "Gaming", label: "Gaming", desc: "Hide overlay in games", icon: null, color: "#f87171" },
  { id: "Sleep", label: "Sleep", desc: "Quiet mode for rest", icon: null, color: "#5eead4" },
];

const MOCK_LYRICS: LyricsData = {
  synced: true,
  provider: "lrclib",
  providerName: "LRCLIB",
  lines: [
    { time: 60.0, text: "I've been tryna call" },
    { time: 72.0, text: "I've been on my own for long enough" },
    { time: 92.0, text: "Maybe you can show me how to love" },
    { time: 104.0, text: "I'm going through withdrawals" },
  ],
};

const MOCK_SESSIONS: AudioSession[] = [
  { pid: 101, name: "Spotify.exe", path: null, volume: 0.82, muted: false },
  { pid: 102, name: "Discord.exe", path: null, volume: 0.55, muted: false },
];

export const NotchTabsParityView: React.FC<{ target: string; coverUrl: string }> = ({
  target,
  coverUrl,
}) => {
  const isAdjustingVolRef = useRef(false);
  if (PRODUCTIVITY_TARGETS.has(target)) {
    return <NotchProductivityParityView target={target} />;
  }
  if (UTILITY_TARGETS.has(target)) {
    return <NotchUtilityParityView target={target} coverUrl={coverUrl} />;
  }
  const isMedia = target === "notch-tab-media" || target === "notch-tab-lyrics";
  const isLyrics = target === "notch-tab-lyrics";
  const isControl = target === "notch-tab-control";
  const isMixer = target === "notch-tab-mixer";

  const title = isMedia
    ? "Now Playing"
    : isControl
    ? "Control Center"
    : isMixer
    ? "Volume Mixer"
    : "Control Center";

  const currentPageIndex = isMedia ? 0 : isControl ? 1 : isMixer ? 6 : 1;

  return (
    <PanelFrame
      title={title}
      hasPrev={currentPageIndex > 0}
      hasNext={currentPageIndex < EXPANDED_TABS.length - 1}
      onPrev={() => {}}
      onNext={() => {}}
      onToggleSettings={() => {}}
      isSettingsActive={false}
      onToggleNotifications={() => {}}
      isNotificationsActive={false}
      unreadNotificationsCount={3}
      totalPages={EXPANDED_TABS.length}
      currentPageIndex={currentPageIndex}
      tabs={EXPANDED_TABS}
      optLanguage="en"
      isMusicPage={isMedia}
      battery={{ percent: 88, is_charging: true }}
      time={FIXED_DATE}
      weather={{ temp: "28°C", code: 0 }}
      camActive={false}
      micActive={false}
      isLightMode={false}
      themeMode="solid"
    >
      {isMedia && (
        <MediaExpandedPanel
          slideDirection={0}
          tabWidth={680}
          media={{
            title: "Blinding Lights",
            artist: "The Weeknd",
            album: "After Hours",
            app_id: "Spotify.exe",
            thumbnail: coverUrl,
            is_playing: true,
          }}
          isPlaying={true}
          onMediaControl={() => {}}
          optAccent="#38bdf8"
          showLyrics={isLyrics}
          onToggleLyrics={() => {}}
          lyricsData={MOCK_LYRICS}
          isLyricsLoading={false}
          currentLyricsProvider="auto"
          mediaProgress={{ position: 84, duration: 200 }}
          onSetMediaProgress={() => {}}
          isSeeking={false}
          onSetIsSeeking={() => {}}
          seekValue={42}
          onSetSeekValue={() => {}}
          soundLevel={68}
          onSetSoundLevel={() => {}}
          isAdjustingVolumeRef={isAdjustingVolRef}
          queueHistory={[
            { id: "q1", title: "Save Your Tears", artist: "The Weeknd", timestamp: 1 },
            { id: "q2", title: "Starboy", artist: "The Weeknd", timestamp: 2 },
          ]}
        />
      )}

      {isControl && (
        <ControlCenterPanel
          displayLevel={78}
          onSetDisplayLevel={() => {}}
          brightnessMode="manual"
          onSetBrightnessMode={() => {}}
          soundLevel={64}
          onSetSoundLevel={() => {}}
          wifiName="HomeFiber 5G"
          networkPing={18}
          btName="AirPods Pro (85%)"
          isHotspotOn={false}
          onToggleHotspot={() => {}}
          focusMode="Normal"
          onSelectFocusMode={() => {}}
          focusModeOptions={FOCUS_OPTIONS}
          stashedFilesCount={2}
          onGoToTab={() => {}}
          onClose={() => {}}
          isLightMode={false}
        />
      )}

      {isMixer && (
        <VolumeMixerPanel
          slideDirection={0}
          soundLevel={68}
          onSetSoundLevel={() => {}}
          audioSessions={MOCK_SESSIONS}
          onUpdateAudioSessions={() => {}}
          isLightMode={false}
        />
      )}
    </PanelFrame>
  );
};

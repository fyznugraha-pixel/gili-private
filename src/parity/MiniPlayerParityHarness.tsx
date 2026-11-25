import React from "react";
import { MiniPlayerBackground } from "../components/miniplayer/MiniPlayerBackground";
import { MiniPlayerBarMode } from "../components/miniplayer/MiniPlayerBarMode";
import { MiniPlayerCardMode } from "../components/miniplayer/MiniPlayerCardMode";
import { MiniPlayerToolbar } from "../components/miniplayer/MiniPlayerToolbar";
import { setLanguage } from "../services/i18n";
import type { LyricsPayload, MediaPayload } from "../services/mediaLyricsStore";

// Frozen deterministic fixture matching crates/gili-miniplayer/src/model.rs::parity_fixture 1:1
const FIXED_MEDIA: MediaPayload = {
  title: "Morning Horizon",
  artist: "Nova Pulse",
  album: "Clear Skies",
  thumbnail: null,
  is_playing: false,
  duration: 198,
  position: 42,
  playback_type: 1,
  app_id: "GiliAudio",
  is_browser: false,
  can_seek: true,
};

const FIXED_LYRICS: LyricsPayload = {
  artist: "Nova Pulse",
  title: "Morning Horizon",
  state: "synced",
  synced: true,
  lines: [
    { time: 30, text: "Soft lights drift along the harbor" },
    { time: 36, text: "Sunlight breaks across the quiet glass" },
    { time: 41, text: "Every window clears into the blue" },
    { time: 46, text: "One clean rhythm carrying the day" },
    { time: 51, text: "Nothing left to slow the morning down" },
    { time: 57, text: "Open skies ahead until the evening" },
  ],
  plain_lyrics: null,
  provider: "auto",
  provider_name: "Auto",
  offset: 0,
};

const FIXED_TINT = "#2563EB";
const noop = () => {};

function seedMiniPlayerParityStorage() {
  setLanguage("en");
  try {
    localStorage.setItem("gili_language", "en");
    localStorage.setItem("notch_lyrics_provider", "auto");
    localStorage.setItem("notch_lyrics_offset", "0");
  } catch {}
}

export const MiniPlayerParityHarness: React.FC<{ target: string }> = ({ target }) => {
  seedMiniPlayerParityStorage();

  const isCard = target === "miniplayer-card" || target === "miniplayer-card-hover";
  const showToolbar = target === "miniplayer-bar-hover" || target === "miniplayer-card-hover";
  const mode: "bar" | "card" = isCard ? "card" : "bar";

  const shellWidth = isCard ? 380 : 440;
  const shellHeight = isCard ? (showToolbar ? 340 : 298) : showToolbar ? 130 : 88;
  const shellRadius = isCard ? 20 : 24;

  const toolbarNode = (
    <MiniPlayerToolbar
      mode={mode}
      onSetMode={noop}
      offset={0}
      onOffsetChange={noop}
      onResetOffset={noop}
      isPinned={true}
      onTogglePin={noop}
      onReturnToNotch={noop}
      onShareLyrics={noop}
      media={FIXED_MEDIA}
      lyrics={FIXED_LYRICS}
    />
  );

  return (
    <div className="relative w-screen h-screen bg-black overflow-hidden select-none flex flex-col justify-end items-end">
      <div
        style={{
          width: shellWidth,
          height: shellHeight,
          borderRadius: shellRadius,
          isolation: "isolate",
        }}
        className="relative box-border overflow-hidden shadow-none border border-white/[0.09]"
      >
        <MiniPlayerBackground thumbnail={null} tintColor={FIXED_TINT} theme="solid" />

        <div className="w-full h-full flex flex-col justify-start overflow-hidden">
          {isCard ? (
            <MiniPlayerCardMode
              media={FIXED_MEDIA}
              lyrics={FIXED_LYRICS}
              theme="solid"
              tintColor={FIXED_TINT}
              showToolbar={showToolbar}
              toolbarNode={toolbarNode}
              isHidden={false}
              onToggleMode={noop}
            />
          ) : (
            <MiniPlayerBarMode
              media={FIXED_MEDIA}
              lyrics={FIXED_LYRICS}
              theme="solid"
              tintColor={FIXED_TINT}
              showToolbar={showToolbar}
              toolbarNode={toolbarNode}
              effectiveScale={1.0}
              isHidden={false}
              onToggleMode={noop}
            />
          )}
        </div>
      </div>
    </div>
  );
};

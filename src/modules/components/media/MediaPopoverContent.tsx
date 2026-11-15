import React from "react";
import {
  Music,
  Play,
  Pause,
  SkipBack,
  SkipForward,
  ExternalLink,
  MessageSquareQuote,
  Radio,
} from "lucide-react";
import { MediaPayload } from "../../../types";
import { ScrollingText } from "../../../components/ui/ScrollingText";
import { Tooltip } from "../../../components/ui/Tooltip";
import { tx } from "../../../services/taskbarI18n";
import { TRIGGER_FOCUS_RING } from "../../../utils/triggerA11y";
import { ModulePopoverButton } from "../primitives";
import { MediaArtworkThumb } from "./MediaArtworkThumb";
import { formatMediaTime } from "./useNavbarMediaState";

interface MediaPopoverContentProps {
  lang: "id" | "en";
  isLight: boolean;
  media: MediaPayload | null;
  title: string;
  artist: string;
  sourceLabel: string;
  isPlaying: boolean;
  progress: { position: number; duration: number };
  percent: number;
  toggleLabel: string;
  onAction: (action: "toggle" | "next" | "prev", e?: React.MouseEvent) => void;
  onSeek: (e: React.ChangeEvent<HTMLInputElement>) => void;
  onOpenNotch: (e?: React.MouseEvent) => void;
}

export const MediaPopoverContent: React.FC<MediaPopoverContentProps> = ({
  lang,
  isLight,
  media,
  title,
  artist,
  sourceLabel,
  isPlaying,
  progress,
  percent,
  toggleLabel,
  onAction,
  onSeek,
  onOpenNotch,
}) => (
  <div className="flex flex-col gap-3">
    <div className="flex items-center gap-3 min-w-0">
      <MediaArtworkThumb
        thumbnail={media?.thumbnail}
        isPlaying={isPlaying}
        sizeClass="w-[3.25rem] h-[3.25rem]"
        iconSize={20}
        radiusClass="rounded-[10px]"
      />

      <div className="min-w-0 flex-1 overflow-hidden">
        <ScrollingText
          text={title}
          className="font-semibold tracking-tight leading-snug"
          style={{ fontSize: "var(--mod-fs-md)", color: "var(--mod-text)" }}
        />
        <ScrollingText
          text={artist}
          className="font-medium tracking-tight leading-snug mt-0.5"
          style={{
            fontSize: "var(--mod-fs-sm)",
            color: "var(--mod-text-muted)",
          }}
        />

        <div className="flex items-center gap-2 mt-1.5 min-w-0">
          <div
            className="inline-flex items-center gap-1 max-w-full min-w-0 px-1.5 py-0.5 rounded-[6px] font-medium select-none"
            style={{
              fontSize: "var(--mod-fs-xs)",
              backgroundColor: "var(--mod-chip-bg)",
              color: "var(--mod-text-muted)",
            }}
          >
            {media?.web_source ? (
              <Radio
                size={11}
                strokeWidth={1.75}
                className="shrink-0"
                style={{ color: "var(--mod-accent-ink)" }}
              />
            ) : (
              <Music
                size={11}
                strokeWidth={1.75}
                className="shrink-0"
                style={{ color: "var(--mod-accent-ink)" }}
              />
            )}
            <span className="truncate max-w-[14ch] min-w-0">{sourceLabel}</span>
          </div>

          {isPlaying && (
            <div
              className="flex items-end gap-[2px] h-2.5 px-0.5 pointer-events-none"
              aria-hidden="true"
            >
              {[0, 150, 300].map((delay) => (
                <span
                  key={delay}
                  className="w-[1.5px] h-2.5 rounded-full animate-eq-bar"
                  style={{
                    backgroundColor: "var(--mod-accent-ink)",
                    animationDelay: `${delay}ms`,
                  }}
                />
              ))}
            </div>
          )}
        </div>
      </div>
    </div>

    {progress.duration > 0 && (
      <div className="flex flex-col gap-1.5 pt-0.5">
        <Tooltip
          content={`${tx(lang, "Seek", "Geser")}: ${formatMediaTime(progress.position)}`}
          side="top"
          isLightMode={isLight}
          wrapperClassName="w-full"
        >
          <div className="relative w-full h-3.5 flex items-center group/scrubber cursor-pointer">
            <input
              type="range"
              aria-label={tx(lang, "Track position", "Posisi lagu")}
              min={0}
              max={progress.duration}
              step={1}
              value={progress.position}
              onChange={onSeek}
              className="peer absolute inset-0 w-full h-full opacity-0 cursor-pointer z-10"
            />
            <div
              className="w-full h-1 group-hover/scrubber:h-1.5 peer-focus-visible:h-1.5 rounded-full transition-all overflow-hidden"
              style={{ backgroundColor: "var(--mod-chip-bg)" }}
            >
              <div
                className="h-full rounded-full transition-all duration-150"
                style={{
                  width: `${percent}%`,
                  backgroundColor: "var(--mod-accent-fill)",
                }}
              />
            </div>
            <div
              className="absolute top-1/2 -translate-y-1/2 -translate-x-1/2 w-2.5 h-2.5 rounded-full scale-0 group-hover/scrubber:scale-100 peer-focus-visible:scale-100 peer-focus-visible:ring-2 peer-focus-visible:ring-[var(--mod-accent-ink)] transition-transform pointer-events-none"
              style={{
                left: `${percent}%`,
                backgroundColor: "var(--mod-text)",
              }}
            />
          </div>
        </Tooltip>

        <div
          className="flex justify-between items-center select-none tabular-nums"
          style={{
            fontSize: "var(--mod-fs-xs)",
            color: "var(--mod-text-muted)",
          }}
        >
          <span className="font-medium">{formatMediaTime(progress.position)}</span>
          <span className="font-medium">
            -{formatMediaTime(Math.max(0, progress.duration - progress.position))}
          </span>
        </div>
      </div>
    )}

    <div className="flex items-center justify-center gap-3 py-0.5">
      <Tooltip
        content={tx(lang, "Previous Track", "Lagu Sebelumnya")}
        side="top"
        isLightMode={isLight}
      >
        <button
          type="button"
          aria-label={tx(lang, "Previous Track", "Lagu Sebelumnya")}
          onClick={() => onAction("prev")}
          className={`gili-mod-pop-btn gili-mod-pop-btn--secondary w-9 h-9 p-0 ${TRIGGER_FOCUS_RING}`}
        >
          <SkipBack size={15} strokeWidth={1.75} />
        </button>
      </Tooltip>
      <Tooltip content={toggleLabel} side="top" isLightMode={isLight}>
        <button
          type="button"
          aria-label={toggleLabel}
          onClick={() => onAction("toggle")}
          className={`w-10 h-10 rounded-full flex items-center justify-center transition-opacity hover:opacity-90 active:scale-95 cursor-pointer ${TRIGGER_FOCUS_RING}`}
          style={{
            backgroundColor: "var(--mod-accent-fill)",
            color: "var(--mod-accent-text)",
          }}
        >
          {isPlaying ? (
            <Pause size={16} strokeWidth={1.75} />
          ) : (
            <Play size={16} strokeWidth={1.75} className="ml-0.5" />
          )}
        </button>
      </Tooltip>
      <Tooltip
        content={tx(lang, "Next Track", "Lagu Berikutnya")}
        side="top"
        isLightMode={isLight}
      >
        <button
          type="button"
          aria-label={tx(lang, "Next Track", "Lagu Berikutnya")}
          onClick={() => onAction("next")}
          className={`gili-mod-pop-btn gili-mod-pop-btn--secondary w-9 h-9 p-0 ${TRIGGER_FOCUS_RING}`}
        >
          <SkipForward size={15} strokeWidth={1.75} />
        </button>
      </Tooltip>
    </div>

    <ModulePopoverButton
      variant="secondary"
      className="w-full justify-between"
      onClick={onOpenNotch}
    >
      <span className="flex items-center gap-2 min-w-0 flex-1">
        <MessageSquareQuote
          size={14}
          strokeWidth={1.75}
          className="shrink-0"
          style={{ color: "var(--mod-accent-ink)" }}
        />
        <span className="truncate">
          {tx(lang, "Open in Island (Lyrics & Queue)", "Buka di Island (Lirik & Antrean)")}
        </span>
      </span>
      <ExternalLink
        size={12}
        strokeWidth={1.75}
        className="shrink-0"
        style={{ color: "var(--mod-text-muted)" }}
      />
    </ModulePopoverButton>
  </div>
);

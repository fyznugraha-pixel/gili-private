import React, { useState, useRef, useCallback } from "react";
import { Play, Pause } from "lucide-react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { ScrollingText } from "../../components/ui/ScrollingText";
import { Tooltip } from "../../components/ui/Tooltip";
import { getMediaBranding } from "../../utils/playerBranding";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import {
  ModuleCapsuleButton,
  ModuleSplitGroup,
  ModuleSplitMainButton,
  ModuleSplitIconButton,
  ModuleStatusDot,
  ModuleProgressEdge,
} from "./primitives";
import { useNavbarMediaState } from "./media/useNavbarMediaState";
import { MediaArtworkThumb } from "./media/MediaArtworkThumb";
import { MediaPopoverContent } from "./media/MediaPopoverContent";

export const MediaNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement | null>(null);

  const bindAnchorRef = useCallback((el: HTMLElement | null) => {
    anchorRef.current = el;
  }, []);

  const { media, progress, triggerAction, handleSeek, openNotchMedia } =
    useNavbarMediaState();

  const isPlaying = Boolean(media?.is_playing);
  const hasMedia = Boolean(media?.title);
  const title = media?.title?.trim() || tx(lang, "No media playing", "Tidak ada media");
  const artist = media?.artist?.trim() || tx(lang, "Player ready", "Pemutar siap");
  const branding = getMediaBranding(media);
  const sourceLabel = media?.web_source || branding.name;

  const pct =
    progress.duration > 0
      ? Math.min(100, Math.max(0, (progress.position / progress.duration) * 100))
      : 0;

  const playStateLabel = isPlaying
    ? tx(lang, "Playing", "Sedang diputar")
    : tx(lang, "Paused", "Jeda");
  const toggleBtnLabel = isPlaying ? tx(lang, "Pause", "Jeda") : tx(lang, "Play", "Putar");
  const musicPrefix = tx(lang, "Music", "Musik");
  const triggerTooltip = hasMedia
    ? `${musicPrefix}: ${title} · ${artist} (${playStateLabel})`
    : `${musicPrefix}: ${title}`;

  return (
    <>
      {isCompact ? (
        <Tooltip
          content={triggerTooltip}
          side={tooltipSide}
          disabled={isOpen}
          isLightMode={isLight}
          wrapperClassName={isVertical ? "w-full" : undefined}
        >
          <ModuleCapsuleButton
            buttonRef={bindAnchorRef}
            variant="compact"
            isVertical={isVertical}
            expanded={isOpen}
            label={`${musicPrefix}: ${title}, ${artist}`}
            onClick={() => setIsOpen((v) => !v)}
          >
            <MediaArtworkThumb
              thumbnail={media?.thumbnail}
              isPlaying={isPlaying}
              sizeClass="w-6 h-6"
              iconSize={14}
              radiusClass="rounded-[6px]"
            />
            {isPlaying && <ModuleStatusDot tone="accent" />}
          </ModuleCapsuleButton>
        </Tooltip>
      ) : (
        <ModuleSplitGroup
          groupRef={bindAnchorRef}
          label={`${musicPrefix}: ${title}, ${artist}`}
        >
          <Tooltip
            content={triggerTooltip}
            side={tooltipSide}
            disabled={isOpen}
            isLightMode={isLight}
            wrapperClassName="min-w-0 flex-1"
          >
            <ModuleSplitMainButton
              expanded={isOpen}
              label={`${musicPrefix}: ${title}, ${artist}`}
              onClick={() => setIsOpen((v) => !v)}
            >
              <MediaArtworkThumb
                thumbnail={media?.thumbnail}
                isPlaying={isPlaying}
                sizeClass="w-[1.625rem] h-[1.625rem]"
                iconSize={13}
                radiusClass="rounded-[6px]"
              />

              <div
                className="flex flex-col justify-center min-w-0 leading-[1.15] flex-1 overflow-hidden"
                style={{ maxWidth: "18ch" }}
              >
                <ScrollingText
                  text={title}
                  className="font-semibold tracking-tight leading-tight"
                  style={{
                    fontSize: "var(--mod-fs-md)",
                    color: hasMedia ? "var(--mod-text)" : "var(--mod-text-muted)",
                  }}
                />
                <ScrollingText
                  text={artist}
                  className="font-medium tracking-tight leading-tight mt-[1px]"
                  style={{
                    fontSize: "var(--mod-fs-xs)",
                    color: "var(--mod-text-muted)",
                  }}
                />
              </div>
            </ModuleSplitMainButton>
          </Tooltip>

          {hasMedia && (
            <Tooltip
              content={toggleBtnLabel}
              side={tooltipSide}
              disabled={isOpen}
              isLightMode={isLight}
            >
              <ModuleSplitIconButton
                pressed={isPlaying}
                label={toggleBtnLabel}
                onClick={(e) => triggerAction("toggle", e)}
              >
                {isPlaying ? (
                  <Pause size={11} strokeWidth={1.75} />
                ) : (
                  <Play size={11} strokeWidth={1.75} />
                )}
              </ModuleSplitIconButton>
            </Tooltip>
          )}

          {progress.duration > 0 && isPlaying && (
            <ModuleProgressEdge percent={pct} />
          )}
        </ModuleSplitGroup>
      )}

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Now Playing", "Sedang Diputar")}
        moduleId="sedang_diputar"
        currentView={view}
        config={config}
        width={272}
      >
        <MediaPopoverContent
          lang={lang}
          isLight={isLight}
          media={media}
          title={title}
          artist={artist}
          sourceLabel={sourceLabel}
          isPlaying={isPlaying}
          progress={progress}
          percent={pct}
          toggleLabel={toggleBtnLabel}
          onAction={triggerAction}
          onSeek={handleSeek}
          onOpenNotch={(e) => openNotchMedia(e, () => setIsOpen(false))}
        />
      </NavbarPopoverShell>
    </>
  );
};

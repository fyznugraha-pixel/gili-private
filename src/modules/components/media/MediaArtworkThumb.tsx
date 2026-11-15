import React from "react";
import { Music } from "lucide-react";

interface MediaArtworkThumbProps {
  thumbnail?: string | null;
  isPlaying: boolean;
  sizeClass: string;
  iconSize: number;
  radiusClass: string;
}

export const MediaArtworkThumb: React.FC<MediaArtworkThumbProps> = ({
  thumbnail,
  isPlaying,
  sizeClass,
  iconSize,
  radiusClass,
}) => (
  <div
    className={`${sizeClass} ${radiusClass} flex items-center justify-center overflow-hidden shrink-0 border`}
    style={{
      backgroundColor: "var(--mod-chip-bg)",
      borderColor: "var(--mod-border)",
    }}
  >
    {thumbnail ? (
      <img
        src={thumbnail}
        alt=""
        className="w-full h-full object-cover select-none pointer-events-none"
      />
    ) : (
      <Music
        size={iconSize}
        strokeWidth={1.75}
        style={{
          color: isPlaying ? "var(--mod-accent-ink)" : "var(--mod-text-muted)",
        }}
      />
    )}
  </div>
);

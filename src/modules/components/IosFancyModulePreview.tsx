import React from "react";
import type { Language } from "../../services/i18n";
import { MODULE_ID_ALIASES } from "../moduleAliases";
import { IosFancyTrigger } from "./IosFancyCard";
import { IOS_FANCY_THEMES, type IosFancyModuleKey } from "./iosFancyTheme";
import {
  IOS_FANCY_PREVIEW_SPECS,
  pickPreviewCopy,
} from "./iosFancyPreviewData";
import { renderProductivityPreview } from "./iosFancyPreviewPartsA";
import { renderSystemMediaLifestylePreview } from "./iosFancyPreviewPartsB";
import { isUniformModuleSurface, useNavbarModuleAppearance } from "./navbarModuleThemeContext";

export function resolveIosFancyModuleKey(
  moduleId: string
): IosFancyModuleKey | null {
  const canonical = (MODULE_ID_ALIASES[moduleId] || moduleId) as IosFancyModuleKey;
  if (canonical in IOS_FANCY_THEMES) return canonical;
  if (moduleId in IOS_FANCY_THEMES) return moduleId as IosFancyModuleKey;
  return null;
}

export interface IosFancyModulePreviewProps {
  moduleId: string;
  variant?: "compact" | "pill" | "full";
  isVertical?: boolean;
  lang: Language;
  className?: string;
  style?: React.CSSProperties;
  onClick?: () => void;
}

export const IosFancyModulePreview: React.FC<IosFancyModulePreviewProps> =
  React.memo(({ moduleId, variant = "pill", isVertical = false, lang, className = "", style, onClick }) => {
    const resolvedKey = resolveIosFancyModuleKey(moduleId);
    if (!resolvedKey) {
      return (
        <div
          className={`gili-mod-compact rounded-[8px] bg-white/10 flex items-center justify-center text-zinc-400 text-xs ${className}`}
          style={style}
          onClick={onClick}
        >
          {moduleId.slice(0, 2).toUpperCase()}
        </div>
      );
    }

    const appearance = useNavbarModuleAppearance();
    const isFollowTaskbar = isUniformModuleSurface(appearance);
    const isFollowLight = isFollowTaskbar && appearance.isLightSurface;
    const compact = variant === "compact";
    const copy = pickPreviewCopy(IOS_FANCY_PREVIEW_SPECS[resolvedKey], lang);
    const themeOpts = { isFollowTaskbar, isFollowLight };
    const visual =
      renderProductivityPreview(resolvedKey, copy, compact, lang) ??
      renderSystemMediaLifestylePreview(resolvedKey, copy, compact, themeOpts);

    return (
      <IosFancyTrigger
        asDiv
        moduleId={resolvedKey}
        variant={compact ? "compact" : "pill"}
        isVertical={isVertical}
        backdrop={visual.backdrop}
        bottomProgress={visual.bottomProgress}
        onClick={onClick}
        style={{
          ...((resolvedKey === "kalender_mini" || resolvedKey === "sedang_diputar") &&
          !compact
            ? { paddingLeft: 0 }
            : undefined),
          ...style,
        }}
        className={`${variant === "full" ? "w-full justify-center" : ""} ${className}`.trim()}
      >
        {visual.content}
      </IosFancyTrigger>
    );
  });

IosFancyModulePreview.displayName = "IosFancyModulePreview";

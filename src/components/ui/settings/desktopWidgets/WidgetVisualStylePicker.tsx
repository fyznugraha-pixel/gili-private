import React, { useMemo, useState } from "react";
import { Check, LayoutTemplate } from "lucide-react";
import type { WidgetVisualStyle } from "../../../../services/desktopWidgetsService";
import {
  WIDGET_VISUAL_THEMES,
  type VisualThemeCategory,
} from "./widgetVisualThemes";
import { ThemeMiniSwatch } from "./WidgetVisualStyleSwatches";

interface WidgetVisualStylePickerProps {
  activeStyle: WidgetVisualStyle;
  isLightMode: boolean;
  isId: boolean;
  onSelectTheme: (themeId: WidgetVisualStyle, applyCuratedPalette: boolean) => void;
}

type CategoryFilter = "all" | VisualThemeCategory;

export const WidgetVisualStylePicker: React.FC<WidgetVisualStylePickerProps> = ({
  activeStyle,
  isLightMode,
  isId,
  onSelectTheme,
}) => {
  const [applyPalette, setApplyPalette] = useState(true);
  const [category, setCategory] = useState<CategoryFilter>("all");
  const tr = (idText: string, enText: string) => (isId ? idText : enText);
  const mutedText = isLightMode ? "text-neutral-500" : "text-zinc-400";

  const categories: { id: CategoryFilter; label: string }[] = [
    { id: "all", label: tr(`Semua (${WIDGET_VISUAL_THEMES.length})`, `All (${WIDGET_VISUAL_THEMES.length})`) },
    { id: "illustration", label: tr("Ilustrasi", "Illustration") },
    { id: "retro_tech", label: tr("Retro & Digital", "Retro & Digital") },
    { id: "craft", label: tr("Kertas & Material", "Craft & Material") },
  ];

  const visibleThemes = useMemo(
    () =>
      category === "all"
        ? WIDGET_VISUAL_THEMES
        : WIDGET_VISUAL_THEMES.filter((t) => t.category === category),
    [category]
  );

  return (
    <div className="flex flex-col gap-2.5 pt-2 border-t border-white/[0.06]">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <div className="flex items-center gap-2">
          <div className="w-7 h-7 rounded-[8px] bg-[#0a84ff]/15 text-[#0a84ff] flex items-center justify-center">
            <LayoutTemplate size={14} aria-hidden="true" />
          </div>
          <div>
            <div className="text-[12.5px] font-semibold">
              {tr("Tema Gaya Widget", "Widget Visual Theme")}
            </div>
            <div className={`text-[10.5px] ${mutedText}`}>
              {tr(
                "18 gaya bingkai, tekstur, font & elemen dalam (warna tetap bebas diubah)",
                "18 frame styles, textures, fonts & inner visuals (fully recolorable)"
              )}
            </div>
          </div>
        </div>

        <button
          type="button"
          onClick={() => setApplyPalette((prev) => !prev)}
          aria-pressed={applyPalette}
          className={`px-2.5 py-1 rounded-[9px] border text-[11px] font-medium cursor-pointer transition-colors focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff] ${
            applyPalette
              ? "border-[#0a84ff]/50 bg-[#0a84ff]/12 text-[#0a84ff]"
              : isLightMode
                ? "border-black/15 text-neutral-700 hover:bg-black/[0.04]"
                : "border-white/12 text-zinc-300 hover:bg-white/[0.05]"
          }`}
          title={tr(
            "Jika aktif, memilih tema juga menerapkan palet warna dan font bawaan tema",
            "When enabled, selecting a theme also applies its curated palette and font"
          )}
        >
          {applyPalette
            ? tr("Ikut warna & font tema", "Apply theme palette")
            : tr("Gaya bingkai saja", "Frame style only")}
        </button>
      </div>

      {/* Category Filter Pills */}
      <div className="flex flex-wrap items-center gap-1.5">
        {categories.map((cat) => {
          const active = category === cat.id;
          return (
            <button
              key={cat.id}
              type="button"
              aria-pressed={active}
              onClick={() => setCategory(cat.id)}
              className={`px-2.5 py-1 rounded-full text-[11px] font-medium cursor-pointer transition-colors focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff] ${
                active
                  ? "bg-[#0a84ff] text-white"
                  : isLightMode
                    ? "bg-black/[0.05] text-neutral-700 hover:bg-black/[0.09]"
                    : "bg-white/[0.06] text-zinc-300 hover:bg-white/[0.11]"
              }`}
            >
              {cat.label}
            </button>
          );
        })}
      </div>

      <div className="grid grid-cols-2 sm:grid-cols-3 gap-2">
        {visibleThemes.map((theme) => {
          const isSelected = activeStyle === theme.id;
          return (
            <button
              key={theme.id}
              type="button"
              aria-pressed={isSelected}
              onClick={() => onSelectTheme(theme.id, applyPalette)}
              className={`group relative rounded-[13px] p-2.5 border text-left flex flex-col gap-2 cursor-pointer transition-colors focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff] ${
                isSelected
                  ? "border-[#0a84ff] bg-[#0a84ff]/10"
                  : isLightMode
                    ? "border-black/10 bg-black/[0.02] hover:border-black/25 hover:bg-black/[0.04]"
                    : "border-white/10 bg-white/[0.025] hover:border-white/25 hover:bg-white/[0.05]"
              }`}
            >
              <ThemeMiniSwatch themeId={theme.id} />

              <div className="flex items-start justify-between gap-1.5 min-w-0">
                <div className="min-w-0">
                  <div className="text-[12px] font-semibold leading-tight truncate">
                    {tr(theme.nameId, theme.nameEn)}
                  </div>
                  <div className={`text-[10px] leading-snug mt-0.5 truncate ${mutedText}`}>
                    {tr(theme.hintId, theme.hintEn)}
                  </div>
                </div>
                {isSelected && (
                  <span className="w-4 h-4 rounded-full bg-[#0a84ff] text-white flex items-center justify-center shrink-0 mt-0.5">
                    <Check size={10} strokeWidth={3} aria-hidden="true" />
                  </span>
                )}
              </div>
            </button>
          );
        })}
      </div>
    </div>
  );
};

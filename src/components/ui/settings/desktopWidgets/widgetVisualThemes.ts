import type {
  WidgetStyleConfig,
  WidgetVisualStyle,
} from "../../../../services/desktopWidgetsService";

export {
  getThemedPreviewPresentation,
  type PreviewThemePresentation,
} from "./widgetVisualThemePreview";

export type VisualThemeCategory = "illustration" | "retro_tech" | "craft";

export interface VisualThemeDefinition {
  id: WidgetVisualStyle;
  category: VisualThemeCategory;
  nameId: string;
  nameEn: string;
  hintId: string;
  hintEn: string;
  curatedStyle: Partial<WidgetStyleConfig>;
}

export const WIDGET_VISUAL_THEMES: VisualThemeDefinition[] = [
  {
    id: "modern",
    category: "craft",
    nameId: "Modern",
    nameEn: "Modern",
    hintId: "Kaca halus & adaptif",
    hintEn: "Frosted glass & clean",
    curatedStyle: {
      visual_style: "modern",
      background_mode: "glass",
      card_color: { mode: "custom", color: { r: 0x16, g: 0x18, b: 0x20, a: 0.88 } },
      text_primary: { mode: "auto_contrast" },
      text_secondary: { mode: "auto_contrast" },
      accent: { mode: "auto_contrast" },
      font_family: "Segoe UI Variable",
      font_weight: 500,
      shadow_enabled: true,
    },
  },
  {
    id: "cartoon",
    category: "illustration",
    nameId: "Kartun Pop",
    nameEn: "Cartoon Pop",
    hintId: "Garis tebal & warna cerah",
    hintEn: "Bold outline & cel shadow",
    curatedStyle: {
      visual_style: "cartoon",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xff, g: 0xe6, b: 0x6d, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x14, g: 0x14, b: 0x18, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x3b, g: 0x38, b: 0x2d, a: 0.9 } },
      accent: { mode: "custom", color: { r: 0x25, g: 0x63, b: 0xeb, a: 1 } },
      font_family: "Trebuchet MS",
      font_weight: 700,
      shadow_enabled: false,
    },
  },
  {
    id: "comic",
    category: "illustration",
    nameId: "Panel Komik",
    nameEn: "Comic Panel",
    hintId: "Bingkai tinta & halftone",
    hintEn: "Ink panel & halftone dots",
    curatedStyle: {
      visual_style: "comic",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xff, g: 0xf7, b: 0xe0, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x11, g: 0x11, b: 0x16, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x40, g: 0x3b, b: 0x32, a: 0.9 } },
      accent: { mode: "custom", color: { r: 0xe1, g: 0x1d, b: 0x48, a: 1 } },
      font_family: "Bahnschrift",
      font_weight: 700,
      shadow_enabled: false,
    },
  },
  {
    id: "sketch",
    category: "illustration",
    nameId: "Sketsa Pulpen",
    nameEn: "Pen Sketch",
    hintId: "Coretan tangan & arsiran",
    hintEn: "Hand-drawn ink & hatch",
    curatedStyle: {
      visual_style: "sketch",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xfc, g: 0xfb, b: 0xf7, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x1e, g: 0x20, b: 0x28, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x52, g: 0x58, b: 0x66, a: 0.9 } },
      accent: { mode: "custom", color: { r: 0x25, g: 0x63, b: 0xeb, a: 1 } },
      font_family: "Segoe Print",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "pixel",
    category: "retro_tech",
    nameId: "Pixel 8-Bit",
    nameEn: "Pixel 8-Bit",
    hintId: "Sudut tangga & font 8-bit",
    hintEn: "Stepped RPG & 8-bit font",
    curatedStyle: {
      visual_style: "pixel",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x1d, g: 0x1b, b: 0x2e, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xff, g: 0xf4, b: 0xd6, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0xa7, g: 0x9f, b: 0xce, a: 0.94 } },
      accent: { mode: "custom", color: { r: 0x4a, g: 0xde, b: 0x80, a: 1 } },
      font_family: "Silkscreen",
      font_weight: 400,
      shadow_enabled: false,
    },
  },
  {
    id: "tech",
    category: "retro_tech",
    nameId: "Tech HUD",
    nameEn: "Tech HUD",
    hintId: "Sudut miring & grid neon",
    hintEn: "Chamfered HUD & micro-grid",
    curatedStyle: {
      visual_style: "tech",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x0b, g: 0x12, b: 0x20, a: 0.96 } },
      text_primary: { mode: "custom", color: { r: 0xe6, g: 0xf4, b: 0xff, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x7d, g: 0xd3, b: 0xfc, a: 0.84 } },
      accent: { mode: "custom", color: { r: 0x22, g: 0xd3, b: 0xee, a: 1 } },
      font_family: "Consolas",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "crt",
    category: "retro_tech",
    nameId: "CRT Terminal",
    nameEn: "CRT Terminal",
    hintId: "Scanline & fosfor hijau",
    hintEn: "Scanlines & phosphor glow",
    curatedStyle: {
      visual_style: "crt",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x07, g: 0x12, b: 0x0c, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x4a, g: 0xff, b: 0x91, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x2a, g: 0xb8, b: 0x66, a: 0.9 } },
      accent: { mode: "custom", color: { r: 0x39, g: 0xff, b: 0x88, a: 1 } },
      font_family: "Consolas",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "synthwave",
    category: "retro_tech",
    nameId: "Synthwave Neon",
    nameEn: "Synthwave Neon",
    hintId: "Grid horizon & glow neon",
    hintEn: "Outrun grid & neon rim",
    curatedStyle: {
      visual_style: "synthwave",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x13, g: 0x0a, b: 0x26, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xff, g: 0xf4, b: 0xff, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0xc4, g: 0xa5, b: 0xf5, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0xff, g: 0x2e, b: 0x97, a: 1 } },
      font_family: "Consolas",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "retro",
    category: "retro_tech",
    nameId: "Retro 90-an",
    nameEn: "Retro 90s",
    hintId: "Bevel 3D klasik desktop",
    hintEn: "Classic 3D bevel window",
    curatedStyle: {
      visual_style: "retro",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xd4, g: 0xd0, b: 0xc8, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x11, g: 0x11, b: 0x11, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x3d, g: 0x3d, b: 0x3d, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0x0a, g: 0x24, b: 0x6a, a: 1 } },
      font_family: "Consolas",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "blueprint",
    category: "retro_tech",
    nameId: "Blueprint Arsitek",
    nameEn: "Architect Blueprint",
    hintId: "Cetak biru & tanda bidik",
    hintEn: "Technical grid & crosshairs",
    curatedStyle: {
      visual_style: "blueprint",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x0d, g: 0x3b, b: 0x66, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xf2, g: 0xf8, b: 0xff, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x9e, g: 0xca, b: 0xf7, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0xfa, g: 0xcc, b: 0x15, a: 1 } },
      font_family: "Consolas",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "cassette",
    category: "retro_tech",
    nameId: "Kaset Lo-Fi",
    nameEn: "Lo-Fi Cassette",
    hintId: "Strip retro & baut sudut",
    hintEn: "Retro tape shell & stripes",
    curatedStyle: {
      visual_style: "cassette",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x23, g: 0x23, b: 0x2a, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xf7, g: 0xf4, b: 0xeb, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0xac, g: 0xa7, b: 0x9b, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0xf9, g: 0x73, b: 0x16, a: 1 } },
      font_family: "Consolas",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "paper",
    category: "craft",
    nameId: "Jurnal Kertas",
    nameEn: "Paper Journal",
    hintId: "Kertas dot-grid & serif",
    hintEn: "Dot-grid stationery & serif",
    curatedStyle: {
      visual_style: "paper",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xfa, g: 0xf6, b: 0xee, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x22, g: 0x1f, b: 0x1a, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x6e, g: 0x65, b: 0x5a, a: 0.9 } },
      accent: { mode: "custom", color: { r: 0xc2, g: 0x59, b: 0x3f, a: 1 } },
      font_family: "Georgia",
      font_weight: 500,
      shadow_enabled: false,
    },
  },
  {
    id: "newspaper",
    category: "craft",
    nameId: "Koran Editorial",
    nameEn: "Editorial Press",
    hintId: "Garis ganda tajam & serif",
    hintEn: "Broadsheet rules & print",
    curatedStyle: {
      visual_style: "newspaper",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xf2, g: 0xed, b: 0xe3, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x14, g: 0x14, b: 0x14, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x52, g: 0x50, b: 0x4a, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0xb9, g: 0x1c, b: 0x1c, a: 1 } },
      font_family: "Georgia",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "origami",
    category: "craft",
    nameId: "Origami Lipat",
    nameEn: "Origami Fold",
    hintId: "Sudut lipat & bidang kertas",
    hintEn: "Folded corner & crisp crease",
    curatedStyle: {
      visual_style: "origami",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xf8, g: 0xf9, b: 0xfc, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x1b, g: 0x22, b: 0x30, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x5b, g: 0x66, b: 0x7a, a: 0.9 } },
      accent: { mode: "custom", color: { r: 0xef, g: 0x44, b: 0x44, a: 1 } },
      font_family: "Segoe UI Variable",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "clay",
    category: "craft",
    nameId: "Soft Clay",
    nameEn: "Soft Clay",
    hintId: "Matte empuk & cahaya ganda",
    hintEn: "Sculpted matte neumorphic",
    curatedStyle: {
      visual_style: "clay",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0xe6, g: 0xeb, b: 0xf2, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0x1e, g: 0x29, b: 0x3b, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0x5b, g: 0x6b, b: 0x82, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0x3b, g: 0x82, b: 0xf6, a: 1 } },
      font_family: "Segoe UI Variable",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "chalkboard",
    category: "illustration",
    nameId: "Papan Kapur",
    nameEn: "Chalkboard",
    hintId: "Bingkai kayu & tulis kapur",
    hintEn: "Wood frame & chalk slate",
    curatedStyle: {
      visual_style: "chalkboard",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x1d, g: 0x35, b: 0x2b, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xf4, g: 0xf6, b: 0xee, a: 0.96 } },
      text_secondary: { mode: "custom", color: { r: 0xb8, g: 0xca, b: 0xbf, a: 0.88 } },
      accent: { mode: "custom", color: { r: 0xfd, g: 0xe0, b: 0x47, a: 1 } },
      font_family: "Segoe Print",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "stained_glass",
    category: "illustration",
    nameId: "Kaca Patri",
    nameEn: "Stained Glass",
    hintId: "Mozaik kaca & bingkai timah",
    hintEn: "Faceted glass & lead seams",
    curatedStyle: {
      visual_style: "stained_glass",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x17, g: 0x25, b: 0x44, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xf8, g: 0xfa, b: 0xff, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0xb8, g: 0xcc, b: 0xe8, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0xf5, g: 0x9e, b: 0x0b, a: 1 } },
      font_family: "Georgia",
      font_weight: 600,
      shadow_enabled: false,
    },
  },
  {
    id: "woodcraft",
    category: "craft",
    nameId: "Kayu & Bambu",
    nameEn: "Warm Woodcraft",
    hintId: "Serat kayu hangat & pin kuningan",
    hintEn: "Timber grain & brass pins",
    curatedStyle: {
      visual_style: "woodcraft",
      background_mode: "solid",
      card_color: { mode: "custom", color: { r: 0x2f, g: 0x1f, b: 0x15, a: 1 } },
      text_primary: { mode: "custom", color: { r: 0xfa, g: 0xf0, b: 0xe1, a: 1 } },
      text_secondary: { mode: "custom", color: { r: 0xce, g: 0xb8, b: 0x9c, a: 0.92 } },
      accent: { mode: "custom", color: { r: 0xe5, g: 0xa9, b: 0x3c, a: 1 } },
      font_family: "Georgia",
      font_weight: 500,
      shadow_enabled: false,
    },
  },
];

export function resolveVisualStyle(style: WidgetStyleConfig): WidgetVisualStyle {
  return style.visual_style ?? "modern";
}

export function applyVisualThemeSelection(
  current: WidgetStyleConfig,
  themeId: WidgetVisualStyle,
  applyCuratedPalette: boolean
): WidgetStyleConfig {
  if (!applyCuratedPalette) {
    return {
      ...current,
      visual_style: themeId,
      background_mode:
        themeId !== "modern" && current.background_mode === "none"
          ? "solid"
          : current.background_mode,
    };
  }
  const found = WIDGET_VISUAL_THEMES.find((t) => t.id === themeId);
  if (!found) return { ...current, visual_style: themeId };
  return {
    ...current,
    ...found.curatedStyle,
    visual_style: themeId,
  };
}

export function resetStyleColorsToTheme(
  current: WidgetStyleConfig,
  themeId: WidgetVisualStyle
): WidgetStyleConfig {
  const found = WIDGET_VISUAL_THEMES.find((t) => t.id === themeId);
  if (!found) return current;
  const curated = found.curatedStyle;
  return {
    ...current,
    background_mode: curated.background_mode ?? current.background_mode,
    card_color: curated.card_color ?? current.card_color,
    text_primary: curated.text_primary ?? current.text_primary,
    text_secondary: curated.text_secondary ?? current.text_secondary,
    accent: curated.accent ?? current.accent,
  };
}

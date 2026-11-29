export type IdleContentStyle =
  | "duotone"
  | "swiss"
  | "jewels"
  | "split_wing"
  | "pixel"
  | "dot_matrix"
  | "compact_badge";

export const DEFAULT_IDLE_CONTENT_STYLE: IdleContentStyle = "duotone";
export const IDLE_STYLE_STORAGE_KEY = "island_idle_style";
export const IDLE_STYLE_STORE_KEY = "opt_idle_style";

const VALID_IDLE_STYLES: ReadonlySet<string> = new Set([
  "duotone",
  "swiss",
  "jewels",
  "split_wing",
  "pixel",
  "dot_matrix",
  "compact_badge",
]);

export interface IdleStyleOptionMeta {
  id: IdleContentStyle;
  nameId: string;
  nameEn: string;
  tagId: string;
  tagEn: string;
}

export const IDLE_CONTENT_STYLE_META: readonly IdleStyleOptionMeta[] = [
  {
    id: "duotone",
    nameId: "SF Duotone",
    nameEn: "SF Duotone",
    tagId: "Apple Native",
    tagEn: "Apple Native",
  },
  {
    id: "swiss",
    nameId: "Swiss Geometric",
    nameEn: "Swiss Geometric",
    tagId: "Ultra Minimal",
    tagEn: "Ultra Minimal",
  },
  {
    id: "jewels",
    nameId: "Luminous Jewels",
    nameEn: "Luminous Jewels",
    tagId: "Fancy · Glossy",
    tagEn: "Fancy · Glossy",
  },
  {
    id: "split_wing",
    nameId: "Split-Wing",
    nameEn: "Split-Wing",
    tagId: "Dual Capsule",
    tagEn: "Dual Capsule",
  },
  {
    id: "pixel",
    nameId: "Pixel 8-Bit",
    nameEn: "Pixel 8-Bit",
    tagId: "Arcade",
    tagEn: "Arcade",
  },
  {
    id: "dot_matrix",
    nameId: "Dot Matrix",
    nameEn: "Dot Matrix",
    tagId: "Nothing LED",
    tagEn: "Nothing LED",
  },
  {
    id: "compact_badge",
    nameId: "Inside-Icon",
    nameEn: "Inside-Icon",
    tagId: "Ultra Slim",
    tagEn: "Ultra Slim",
  },
];

export function parseIdleContentStyle(raw: unknown): IdleContentStyle {
  if (typeof raw === "string" && VALID_IDLE_STYLES.has(raw)) {
    return raw as IdleContentStyle;
  }
  return DEFAULT_IDLE_CONTENT_STYLE;
}

export function getSavedIdleContentStyle(): IdleContentStyle {
  try {
    if (typeof localStorage === "undefined") return DEFAULT_IDLE_CONTENT_STYLE;
    return parseIdleContentStyle(localStorage.getItem(IDLE_STYLE_STORAGE_KEY));
  } catch {
    return DEFAULT_IDLE_CONTENT_STYLE;
  }
}

export function saveIdleContentStyleLocal(style: IdleContentStyle): void {
  try {
    if (typeof localStorage !== "undefined") {
      localStorage.setItem(IDLE_STYLE_STORAGE_KEY, parseIdleContentStyle(style));
    }
  } catch {}
}

/**
 * Splits a compact locale date string (e.g. "Min, 29" or "Sun 29") into weekday label and day numeral
 * so calendar tiles and split-tone date slots render cleanly across ID and EN locales.
 */
export function splitDateDisplay(
  dateDisplay: string,
  fallbackDate?: Date
): { dayLabel: string; dayNum: string } {
  const clean = (dateDisplay || "").trim();
  const numMatch = clean.match(/\d{1,2}/);
  const dayNum = numMatch
    ? numMatch[0]
    : String((fallbackDate ?? new Date()).getDate());

  const labelPart = clean
    .replace(/\d{1,2}/g, "")
    .replace(/[,.\-·]/g, " ")
    .trim()
    .split(/\s+/)[0];

  const dayLabel = labelPart || "";
  return { dayLabel, dayNum };
}

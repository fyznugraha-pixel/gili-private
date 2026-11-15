import React from "react";

export type ModuleDotTone = "ok" | "warn" | "err" | "accent" | "muted";

const DOT_COLOR_MAP: Record<ModuleDotTone, string> = {
  ok: "var(--mod-status-ok)",
  warn: "var(--mod-status-warn)",
  err: "var(--mod-status-err)",
  accent: "var(--mod-accent-ink)",
  muted: "var(--mod-text-muted)",
};

interface ModuleLabelStackProps {
  primary: React.ReactNode;
  secondary?: React.ReactNode;
  rollKey?: string | number;
  tabular?: boolean;
  maxCh?: number;
  primaryColor?: string;
}

/** Two-tier typography stack (13px / 11px in rem) scaled smoothly with system text size. */
export const ModuleLabelStack: React.FC<ModuleLabelStackProps> = ({
  primary,
  secondary,
  rollKey,
  tabular = false,
  maxCh = 18,
  primaryColor = "var(--mod-text)",
}) => (
  <span
    className="flex flex-col leading-[1.15] min-w-0"
    style={{ maxWidth: `${maxCh}ch` }}
  >
    <span
      key={rollKey}
      className={`font-semibold truncate ${tabular ? "tabular-nums" : ""} ${
        rollKey !== undefined ? "gili-mod-val-roll" : ""
      }`.trim()}
      style={{
        fontSize: "var(--mod-fs-md)",
        color: primaryColor,
      }}
    >
      {primary}
    </span>
    {secondary !== undefined && secondary !== null && (
      <span
        className={`font-medium truncate mt-[1px] ${tabular ? "tabular-nums" : ""}`.trim()}
        style={{
          fontSize: "var(--mod-fs-xs)",
          color: "var(--mod-text-muted)",
        }}
      >
        {secondary}
      </span>
    )}
  </span>
);

interface ModuleStatusDotProps {
  tone?: ModuleDotTone;
  sizePx?: number;
}

/** Static 6px status indicator dot without pulse animations. */
export const ModuleStatusDot: React.FC<ModuleStatusDotProps> = ({
  tone = "ok",
  sizePx = 6,
}) => (
  <span
    aria-hidden="true"
    className="shrink-0 rounded-full"
    style={{
      width: `${sizePx}px`,
      height: `${sizePx}px`,
      backgroundColor: DOT_COLOR_MAP[tone],
      opacity: tone === "muted" ? 0.65 : 1,
    }}
  />
);

interface ModuleCompactChipProps {
  children: React.ReactNode;
  tabular?: boolean;
}

/** High-contrast neutral pill chip paired with an icon inside 40px compact slots. */
export const ModuleCompactChip: React.FC<ModuleCompactChipProps> = ({
  children,
  tabular = true,
}) => (
  <span
    className={`px-1.5 py-[1px] rounded-full font-semibold leading-none shrink-0 ${
      tabular ? "tabular-nums" : ""
    }`.trim()}
    style={{
      fontSize: "var(--mod-fs-xs)",
      backgroundColor: "var(--mod-chip-bg)",
      color: "var(--mod-text)",
    }}
  >
    {children}
  </span>
);

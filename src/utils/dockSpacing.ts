import { BUILTIN_MODULE_ID_SET } from "../modules/moduleAliases";
import { NavbarIconSpacing } from "../types/navbar";

export type DockSlotKind = "apps" | "module" | "core";

export function resolveDockSlotKind(moduleId: string): DockSlotKind {
  if (moduleId === "pinnedApps" || moduleId === "runningApps") {
    return "apps";
  }
  if (BUILTIN_MODULE_ID_SET.has(moduleId)) {
    return "core";
  }
  return "module";
}

export function resolveBaseIconGapPx(spacing?: NavbarIconSpacing): number {
  if (spacing === "roomy") return 8;
  if (spacing === "normal") return 4;
  return 2;
}

export interface DockGapOptions {
  baseGapPx: number;
  moduleGapPx: number;
  moduleAppsGapPx: number;
}

export function resolveAdjacentDockGapPx(
  prevKind: DockSlotKind,
  nextKind: DockSlotKind,
  opts: DockGapOptions
): number {
  if (prevKind === "module" && nextKind === "module") {
    return opts.moduleGapPx;
  }
  if (
    (prevKind === "module" && nextKind === "apps") ||
    (prevKind === "apps" && nextKind === "module")
  ) {
    return opts.moduleAppsGapPx;
  }
  return opts.baseGapPx;
}

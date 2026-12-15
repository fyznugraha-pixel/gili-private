import React from "react";
import { Tooltip } from "./Tooltip";
import { t, Language } from "../../services/i18n";
import { getTextWidth } from "../../utils/text";
import { formatTemperature, getTemperatureUnit } from "../../utils/temperatureUnit";
import {
  getImmediatePrayerSchedule,
  getNextPrayerStatus,
  getPrayerShortName,
} from "../../services/prayerService";
import {
  DEFAULT_IDLE_CONTENT_STYLE,
  IDLE_CONTENT_STYLE_META,
  IDLE_STYLE_STORAGE_KEY,
  IDLE_STYLE_STORE_KEY,
  IdleContentStyle,
  getSavedIdleContentStyle,
  parseIdleContentStyle,
  saveIdleContentStyleLocal,
  splitDateDisplay,
} from "./idle/idleStyleTypes";
import {
  IdleBatteryGlyph,
  IdleCalendarTile,
  IdleCpuGlyph,
  IdleFocusGlyph,
  IdleNetGlyph,
  IdleNotifGlyph,
  IdlePingGlyph,
  IdlePrayerGlyph,
  IdleRamGlyph,
  IdleShelfGlyph,
  IdleTodoGlyph,
  IdleWeatherGlyph,
} from "./idle/IdleSlotIcons";

export {
  DEFAULT_IDLE_CONTENT_STYLE,
  IDLE_CONTENT_STYLE_META,
  IDLE_STYLE_STORAGE_KEY,
  IDLE_STYLE_STORE_KEY,
  getSavedIdleContentStyle,
  parseIdleContentStyle,
  saveIdleContentStyleLocal,
  splitDateDisplay,
};
export type { IdleContentStyle };

export type IdleSlotItem =
  | "battery"
  | "clock"
  | "date"
  | "cpu"
  | "ram"
  | "netspeed"
  | "smart"
  | "ping"
  | "weather"
  | "todo"
  | "prayer"
  | "fps"
  | "notifications"
  | "shelf"
  | "none";

export type IdleSlotPosition = "left" | "center" | "right";

export interface IdleLayoutConfig {
  left: IdleSlotItem;
  center: IdleSlotItem;
  right: IdleSlotItem;
}

export const DEFAULT_IDLE_LAYOUT: IdleLayoutConfig = {
  left: "battery",
  center: "clock",
  right: "date",
};

const VALID_ITEMS: Set<string> = new Set([
  "battery",
  "clock",
  "date",
  "cpu",
  "ram",
  "netspeed",
  "smart",
  "ping",
  "weather",
  "todo",
  "prayer",
  "fps",
  "notifications",
  "shelf",
  "none",
]);

function normalizeItem(val: unknown, fallback: IdleSlotItem): IdleSlotItem {
  if (typeof val !== "string") return fallback;
  const canon = val === "net_speed" ? "netspeed" : val;
  return VALID_ITEMS.has(canon) ? (canon as IdleSlotItem) : fallback;
}

export function parseIdleLayout(raw: unknown): IdleLayoutConfig {
  if (raw && typeof raw === "object") {
    const obj = raw as Record<string, unknown>;
    return {
      left: normalizeItem(obj.left, DEFAULT_IDLE_LAYOUT.left),
      center: normalizeItem(obj.center, DEFAULT_IDLE_LAYOUT.center),
      right: normalizeItem(obj.right, DEFAULT_IDLE_LAYOUT.right),
    };
  }
  return { ...DEFAULT_IDLE_LAYOUT };
}

export function getSavedIdleLayout(): IdleLayoutConfig {
  try {
    const saved = localStorage.getItem("island_idle_layout");
    if (saved) {
      return parseIdleLayout(JSON.parse(saved));
    }
    const legacyRight = localStorage.getItem("island_idle_slot");
    if (legacyRight && VALID_ITEMS.has(legacyRight)) {
      return {
        left: "battery",
        center: "clock",
        right: legacyRight as IdleSlotItem,
      };
    }
  } catch {}
  return { ...DEFAULT_IDLE_LAYOUT };
}

export interface IdleRuntimeData {
  battery: { is_charging: boolean; percent: number } | null;
  time: Date;
  dateDisplay: string;
  fullDateTitle: string;
  weather: { temp: string; code: number; locationName?: string } | null;
  networkPing: number | null;
  pendingTodosCount: number;
  stashedFilesCount: number;
  unreadNotifCount?: number;
  fps?: number;
  cpuUsage?: number;
  ramUsage?: number;
  ramUsedGb?: number;
  ramTotalGb?: number;
  netDownMbps?: number;
  netUpMbps?: number;
  focusMode: "Normal" | "DND" | "Gaming" | "Sleep";
  optLanguage: Language;
  isLightMode?: boolean;
  customTextColor?: string | null;
  idleStyle?: IdleContentStyle;
  onOpenTab?: (
    tab:
      | "quick_control"
      | "todo"
      | "drop_shelf"
      | "sys_monitor"
      | "prayer_reminder"
      | "notif_center"
  ) => void;
}

export function formatNetSpeed(mbps?: number): string {
  if (mbps === undefined || mbps === null || mbps <= 0.001) return "0 KB/s";
  const bytesPerSec = (mbps * 1_000_000) / 8;
  if (bytesPerSec >= 1024 * 1024 * 100) {
    return `${Math.round(bytesPerSec / (1024 * 1024))} MB/s`;
  }
  if (bytesPerSec >= 1024 * 1024) {
    return `${(bytesPerSec / (1024 * 1024)).toFixed(1)} MB/s`;
  }
  if (bytesPerSec >= 1024) {
    return `${Math.round(bytesPerSec / 1024)} KB/s`;
  }
  return "0 KB/s";
}

function splitNetSpeedParts(
  mbps: number | undefined,
  compactUnit: boolean
): { value: string; unit: string; isActive: boolean } {
  if (mbps === undefined || mbps === null || mbps <= 0.001) {
    return { value: "0", unit: compactUnit ? "K" : "KB/s", isActive: false };
  }
  const bytesPerSec = (mbps * 1_000_000) / 8;
  if (bytesPerSec >= 1024 * 1024 * 100) {
    return {
      value: String(Math.round(bytesPerSec / (1024 * 1024))),
      unit: compactUnit ? "M" : "MB/s",
      isActive: true,
    };
  }
  if (bytesPerSec >= 1024 * 1024) {
    return {
      value: (bytesPerSec / (1024 * 1024)).toFixed(1),
      unit: compactUnit ? "M" : "MB/s",
      isActive: true,
    };
  }
  if (bytesPerSec >= 1024) {
    return {
      value: String(Math.round(bytesPerSec / 1024)),
      unit: compactUnit ? "K" : "KB/s",
      isActive: true,
    };
  }
  return { value: "0", unit: compactUnit ? "K" : "KB/s", isActive: false };
}

export function getItemLabel(item: IdleSlotItem): string {
  switch (item) {
    case "battery":
      return t("settings_slot_battery");
    case "clock":
      return t("settings_slot_clock");
    case "date":
      return t("settings_slot_date");
    case "cpu":
      return t("settings_slot_cpu");
    case "ram":
      return t("settings_slot_ram");
    case "netspeed":
      return t("settings_slot_netspeed");
    case "smart":
      return t("settings_slot_smart");
    case "ping":
      return t("settings_slot_ping");
    case "weather":
      return t("settings_slot_weather");
    case "todo":
      return t("settings_slot_todo");
    case "prayer":
      return t("settings_slot_prayer") || "Sholat";
    case "fps":
      return t("settings_slot_fps");
    case "notifications":
      return t("settings_slot_notifications");
    case "shelf":
      return t("settings_slot_shelf");
    case "none":
      return t("settings_slot_none");
  }
}

function isJewelChipItem(item: IdleSlotItem, data: IdleRuntimeData): boolean {
  if (item === "prayer") return true;
  if (item === "todo") return data.pendingTodosCount > 0;
  if (item === "notifications") return (data.unreadNotifCount ?? 0) > 0;
  if (item === "shelf") return (data.stashedFilesCount ?? 0) > 0;
  if (item === "smart") {
    return (
      data.focusMode !== "Normal" ||
      data.pendingTodosCount > 0 ||
      data.stashedFilesCount > 0
    );
  }
  return false;
}

function resolveMeasureFont(statFont: string, style: IdleContentStyle): string {
  const sizeMatch = statFont.match(/(\d+(?:\.\d+)?)px/);
  const px = sizeMatch ? sizeMatch[1] : "10.5";
  if (style === "swiss" || style === "dot_matrix") {
    return `600 ${px}px 'Cascadia Mono', 'Consolas', monospace`;
  }
  if (style === "pixel") {
    const pxNum = Math.max(8, Number(px) - 1);
    return `700 ${pxNum}px 'Silkscreen', 'Consolas', monospace`;
  }
  return statFont;
}

function measureTextForStyle(
  text: string,
  statFont: string,
  style: IdleContentStyle
): number {
  const w = getTextWidth(text, resolveMeasureFont(statFont, style));
  if (style === "pixel") {
    const sizeMatch = statFont.match(/(\d+(?:\.\d+)?)px/);
    const pxNum = Math.max(8, Number(sizeMatch ? sizeMatch[1] : 10) - 1);
    const minPixelGlyphWidth = text.length * pxNum * 0.88;
    return Math.max(w * 1.14, minPixelGlyphWidth);
  }
  if (style === "swiss" || style === "dot_matrix") return w * 1.08;
  return w;
}

function measureCompactBadgeWidth(count: number): number {
  if (count <= 0) return 14;
  if (count >= 100) return 28;
  if (count >= 10) return 22;
  return 18;
}

export function measureIdleSlotItemWidth(
  item: IdleSlotItem,
  data: IdleRuntimeData,
  statFont: string,
  idleStyleOverride?: IdleContentStyle
): number {
  const style = idleStyleOverride ?? data.idleStyle ?? DEFAULT_IDLE_CONTENT_STYLE;
  const jewelExtra = style === "jewels" && isJewelChipItem(item, data) ? 14 : 0;

  switch (item) {
    case "none":
      return 0;
    case "battery": {
      if (data.battery && data.battery.percent <= 100) {
        if (style === "compact_badge") {
          return 26;
        }
        const iconW =
          style === "jewels"
            ? 23
            : style === "dot_matrix"
            ? 22
            : style === "pixel"
            ? 21
            : style === "swiss"
            ? 20
            : 22;
        const bareNum =
          style === "swiss" || style === "pixel" || style === "dot_matrix";
        const label = bareNum ? `${data.battery.percent}` : `${data.battery.percent}%`;
        return Math.ceil(measureTextForStyle(label, statFont, style) + iconW);
      }
      return measureIdleSlotItemWidth("date", data, statFont, style);
    }
    case "clock": {
      const timeText = data.time.toLocaleTimeString([], {
        hour: "2-digit",
        minute: "2-digit",
      });
      const factor =
        style === "pixel"
          ? 1.18
          : style === "swiss" || style === "dot_matrix"
          ? 1.18
          : 1.24;
      return Math.ceil(measureTextForStyle(timeText, statFont, style) * factor + 6);
    }
    case "date": {
      const { dayLabel, dayNum } = splitDateDisplay(data.dateDisplay, data.time);
      if (style === "compact_badge") {
        return 20;
      }
      if (style === "pixel") {
        return Math.ceil(measureTextForStyle(dayNum, statFont, style) + 18);
      }
      if (style === "dot_matrix") {
        const text = `${dayLabel.toUpperCase()} ${dayNum}`.trim();
        return Math.ceil(measureTextForStyle(text, statFont, style) + 20);
      }
      if (style === "swiss") {
        const text = `${dayLabel.toUpperCase()} ${dayNum}`.trim();
        return Math.ceil(measureTextForStyle(text, statFont, style) + 10);
      }
      return Math.ceil(measureTextForStyle(dayLabel || "Min", statFont, style) + 23);
    }
    case "cpu": {
      const cpuVal = data.cpuUsage !== undefined ? Math.round(data.cpuUsage) : 24;
      if (style === "compact_badge") {
        return Math.ceil(measureTextForStyle(`${cpuVal}`, statFont, style) + 25);
      }
      const iconW =
        style === "swiss" || style === "split_wing"
          ? 20
          : style === "pixel" || style === "dot_matrix"
          ? 16
          : 19;
      return Math.ceil(measureTextForStyle(`${cpuVal}%`, statFont, style) + iconW);
    }
    case "ram": {
      const ramVal = data.ramUsage !== undefined ? Math.round(data.ramUsage) : 52;
      if (style === "compact_badge") {
        return Math.ceil(measureTextForStyle(`${ramVal}`, statFont, style) + 25);
      }
      const iconW = style === "swiss" || style === "dot_matrix" ? 20 : 19;
      return Math.ceil(measureTextForStyle(`${ramVal}%`, statFont, style) + iconW);
    }
    case "netspeed": {
      const compactUnit =
        style === "swiss" ||
        style === "pixel" ||
        style === "dot_matrix" ||
        style === "compact_badge";
      const parts = splitNetSpeedParts(data.netDownMbps, compactUnit);
      return Math.ceil(
        measureTextForStyle(`${parts.value}${parts.unit}`, statFont, style) + 18
      );
    }
    case "smart": {
      if (data.focusMode !== "Normal") {
        const focusLabel = data.focusMode === "Gaming" ? "Game" : data.focusMode;
        return Math.ceil(
          measureTextForStyle(focusLabel, statFont, style) + 19 + jewelExtra
        );
      }
      if (data.pendingTodosCount > 0) {
        if (style === "compact_badge") {
          return measureCompactBadgeWidth(data.pendingTodosCount);
        }
        return Math.ceil(
          measureTextForStyle(`${data.pendingTodosCount}`, statFont, style) +
            19 +
            jewelExtra
        );
      }
      if (data.stashedFilesCount > 0) {
        if (style === "compact_badge") {
          return measureCompactBadgeWidth(data.stashedFilesCount);
        }
        return Math.ceil(
          measureTextForStyle(`${data.stashedFilesCount}`, statFont, style) +
            19 +
            jewelExtra
        );
      }
      return measureIdleSlotItemWidth("date", data, statFont, style);
    }
    case "ping": {
      const pingText = data.networkPing !== null ? `${data.networkPing}ms` : "Off";
      const iconW = style === "compact_badge" ? 13 : 19;
      return Math.ceil(measureTextForStyle(pingText, statFont, style) + iconW);
    }
    case "weather": {
      const tempText =
        data.weather?.temp || formatTemperature(28, getTemperatureUnit());
      const iconW = style === "compact_badge" ? 19 : 21;
      return Math.ceil(measureTextForStyle(tempText, statFont, style) + iconW);
    }
    case "todo": {
      if (style === "compact_badge") {
        return measureCompactBadgeWidth(data.pendingTodosCount);
      }
      const countText = data.pendingTodosCount > 0 ? `${data.pendingTodosCount}` : "";
      return Math.ceil(
        (countText ? measureTextForStyle(countText, statFont, style) + 19 : 16) +
          jewelExtra
      );
    }
    case "prayer": {
      const sched = getImmediatePrayerSchedule();
      const next = getNextPrayerStatus(sched, data.time);
      const label = `${getPrayerShortName(next.nextPrayer, data.optLanguage)} ${next.nextPrayerTime}`;
      return Math.ceil(measureTextForStyle(label, statFont, style) + 25 + jewelExtra);
    }
    case "fps": {
      const fpsText = `${data.fps || 60} FPS`;
      return Math.ceil(measureTextForStyle(fpsText, statFont, style) + 6);
    }
    case "notifications": {
      const count = data.unreadNotifCount ?? 0;
      if (style === "compact_badge") return measureCompactBadgeWidth(count);
      const countText = count > 0 ? `${count}` : "";
      return Math.ceil(
        (countText ? measureTextForStyle(countText, statFont, style) + 19 : 16) +
          jewelExtra
      );
    }
    case "shelf": {
      const count = data.stashedFilesCount ?? 0;
      if (style === "compact_badge") return measureCompactBadgeWidth(count);
      const countText = count > 0 ? `${count}` : "";
      return Math.ceil(
        (countText ? measureTextForStyle(countText, statFont, style) + 19 : 16) +
          jewelExtra
      );
    }
  }
}

export function measureIdleLayoutWidth(
  layout: IdleLayoutConfig,
  data: IdleRuntimeData,
  statFont: string,
  camActive: boolean,
  micActive: boolean,
  idleSize: "compact" | "default" | "large" = "default",
  idleStyleOverride?: IdleContentStyle
): number {
  const style = idleStyleOverride ?? data.idleStyle ?? DEFAULT_IDLE_CONTENT_STYLE;
  const entries: Array<{ pos: IdleSlotPosition; item: IdleSlotItem }> = [
    { pos: "left", item: layout.left },
    { pos: "center", item: layout.center },
    { pos: "right", item: layout.right },
  ];

  const activeCount = entries.filter(({ item }) => item !== "none").length;
  let totalWidth = 0;

  entries.forEach(({ pos, item }) => {
    const w = measureIdleSlotItemWidth(item, data, statFont, style);
    if (w > 0) {
      const wingPad = style === "split_wing" && activeCount > 1 && pos !== "center" ? 16 : 0;
      totalWidth += w + wingPad;
    }
  });

  // Camera & Mic privacy indicators are displayed alongside the right slot
  if (camActive || micActive) {
    const dotsCount = (camActive ? 1 : 0) + (micActive ? 1 : 0);
    totalWidth += dotsCount === 2 ? 24 : 14;
  }

  const slotGap =
    style === "split_wing"
      ? idleSize === "compact"
        ? 7
        : idleSize === "large"
        ? 11
        : 9
      : style === "compact_badge"
      ? idleSize === "compact"
        ? 8
        : idleSize === "large"
        ? 13
        : 10
      : idleSize === "compact"
      ? 10
      : idleSize === "large"
      ? 16
      : 13;
  const sidePadding =
    style === "split_wing"
      ? idleSize === "compact"
        ? 8
        : idleSize === "large"
        ? 12
        : 10
      : style === "compact_badge"
      ? idleSize === "compact"
        ? 11
        : idleSize === "large"
        ? 16
        : 13
      : idleSize === "compact"
      ? 14
      : idleSize === "large"
      ? 20
      : 16;
  const minWidth =
    style === "compact_badge"
      ? idleSize === "compact"
        ? 86
        : idleSize === "large"
        ? 114
        : 98
      : idleSize === "compact"
      ? 96
      : idleSize === "large"
      ? 132
      : 114;

  const gaps = Math.max(0, activeCount - 1);
  return Math.max(minWidth, totalWidth + gaps * slotGap + sidePadding * 2);
}

export const IdleSlotView: React.FC<{
  item: IdleSlotItem;
  data: IdleRuntimeData;
  isPreview?: boolean;
  slotPosition?: IdleSlotPosition;
  isSideCenter?: boolean;
  activeSlotCount?: number;
  idleStyleOverride?: IdleContentStyle;
}> = ({
  item,
  data,
  isPreview = false,
  slotPosition,
  isSideCenter = false,
  activeSlotCount,
  idleStyleOverride,
}) => {
  const style = idleStyleOverride ?? data.idleStyle ?? DEFAULT_IDLE_CONTENT_STYLE;
  const isLight = Boolean(data.isLightMode);
  const customColor = !isPreview ? data.customTextColor : null;
  const customStyle: React.CSSProperties | undefined = customColor
    ? { color: customColor }
    : undefined;
  const customAttr = customColor ? "1" : undefined;

  const isPixel = style === "pixel";
  const isMono = style === "swiss" || style === "dot_matrix";
  const monoClass = isPixel
    ? "idle-pixel-font tracking-[-0.02em]"
    : isMono
    ? "font-mono tracking-[-0.02em]"
    : "";

  const valClass = `${isPixel ? "text-[9px]" : "text-[10.5px]"} font-semibold leading-none tabular-nums idle-stat-number ${monoClass} ${
    customColor ? "" : isLight ? "text-slate-900" : isPixel ? "text-[#fff4d6]" : "text-white/95"
  }`;
  const mutedClass = `${isPixel ? "text-[8.5px]" : "text-[10px]"} font-medium leading-none idle-slot-muted ${monoClass} ${
    customColor ? "opacity-70" : isLight ? "text-slate-900/55" : "text-white/55"
  }`;
  const unitClass = `${isPixel ? "text-[7.5px]" : "text-[8.5px]"} font-semibold leading-none ml-[1px] idle-unit-sub ${monoClass} ${
    customColor ? "opacity-60" : isLight ? "text-slate-900/45" : "text-white/45"
  }`;

  const renderCompactBadgeCircle = (count: number, bg: string, textColor: string) => (
    <span
      data-custom-color="1"
      className="inline-flex items-center justify-center rounded-full font-extrabold leading-none tabular-nums idle-badge-inside shrink-0"
      style={{
        minWidth: 16,
        height: 16,
        padding: count >= 10 ? "0 4px" : "0",
        fontSize: 9,
        backgroundColor: bg,
        color: textColor,
      }}
    >
      {count}
    </span>
  );

  const hoverPillClass = isPreview
    ? ""
    : isLight
    ? "hover:bg-black/[0.06] rounded-full px-1 -mx-1 py-0.5 -my-0.5 transition-colors"
    : "hover:bg-white/[0.09] rounded-full px-1 -mx-1 py-0.5 -my-0.5 transition-colors";

  const isWingCapsule =
    style === "split_wing" &&
    !isSideCenter &&
    (activeSlotCount ?? 2) > 1 &&
    slotPosition !== undefined &&
    slotPosition !== "center" &&
    item !== "none";

  const wrapSlot = (
    content: React.ReactNode,
    options?: {
      jewelChip?: boolean;
      onClick?: (e: React.MouseEvent) => void;
      dimmed?: boolean;
    }
  ) => {
    const useJewelChip =
      !isWingCapsule && !isSideCenter && style === "jewels" && Boolean(options?.jewelChip);
    const interactive = Boolean(options?.onClick && !isPreview);

    let containerClass = "inline-flex items-center gap-[5px] shrink-0 leading-none";
    let containerStyle: React.CSSProperties | undefined;

    if (isWingCapsule) {
      containerClass += isLight
        ? " rounded-full px-2 py-[3px] bg-black/[0.055] border border-black/[0.07]"
        : " rounded-full px-2 py-[3px] bg-white/[0.075] border border-white/[0.065]";
      if (interactive) {
        containerClass += isLight
          ? " cursor-pointer hover:bg-black/[0.09] transition-colors"
          : " cursor-pointer hover:bg-white/[0.13] transition-colors";
      }
    } else if (useJewelChip) {
      containerClass += isLight
        ? " rounded-full px-[7px] py-[2.5px] border border-black/[0.10]"
        : " rounded-full px-[7px] py-[2.5px] border border-white/[0.13]";
      containerStyle = isLight
        ? {
            background:
              "linear-gradient(180deg, rgba(15,23,42,0.04) 0%, rgba(15,23,42,0.08) 100%)",
            boxShadow: "inset 0 1px 0 rgba(255,255,255,0.85)",
          }
        : {
            background:
              "linear-gradient(180deg, rgba(255,255,255,0.11) 0%, rgba(255,255,255,0.04) 100%)",
            boxShadow: "inset 0 1px 0 rgba(255,255,255,0.14)",
          };
      if (interactive) {
        containerClass += " cursor-pointer transition-opacity hover:opacity-90";
      }
    } else if (interactive) {
      containerClass += ` cursor-pointer ${hoverPillClass}`;
    }

    if (options?.dimmed) {
      containerClass += " opacity-45";
    }

    return (
      <div
        onClick={options?.onClick}
        className={containerClass}
        style={containerStyle}
      >
        {content}
      </div>
    );
  };

  const renderDateInner = () => {
    const { dayLabel, dayNum } = splitDateDisplay(data.dateDisplay, data.time);
    if (style === "compact_badge") {
      return (
        <IdleCalendarTile
          style={style}
          isLight={isLight}
          customColor={customColor}
          dayNum={dayNum}
          dayLabel={dayLabel}
        />
      );
    }
    if (style === "pixel") {
      return (
        <>
          <IdleCalendarTile
            style={style}
            isLight={isLight}
            customColor={customColor}
            dayNum={dayNum}
            dayLabel={dayLabel}
          />
          <span data-custom-color={customAttr} style={customStyle} className={mutedClass}>
            {dayNum}
          </span>
        </>
      );
    }
    if (style === "dot_matrix") {
      return (
        <>
          <IdleCalendarTile
            style={style}
            isLight={isLight}
            customColor={customColor}
            dayNum={dayNum}
            dayLabel={dayLabel}
          />
          <span className="inline-flex items-center gap-[3.5px]">
            {dayLabel && (
              <span
                data-custom-color={customAttr}
                style={customStyle}
                className={`${mutedClass} uppercase text-[9.5px]`}
              >
                {dayLabel}
              </span>
            )}
            <span data-custom-color={customAttr} style={customStyle} className={valClass}>
              {dayNum}
            </span>
          </span>
        </>
      );
    }
    if (style === "swiss") {
      return (
        <span className="inline-flex items-center gap-[4px]">
          <span
            className="w-[1.5px] h-[10px] rounded-full shrink-0"
            style={{
              backgroundColor:
                customColor || (isLight ? "rgba(15,23,42,0.38)" : "rgba(255,255,255,0.42)"),
            }}
          />
          {dayLabel && (
            <span
              data-custom-color={customAttr}
              style={customStyle}
              className={`${mutedClass} uppercase text-[9.5px]`}
            >
              {dayLabel}
            </span>
          )}
          <span data-custom-color={customAttr} style={customStyle} className={valClass}>
            {dayNum}
          </span>
        </span>
      );
    }
    return (
      <>
        <IdleCalendarTile
          style={style}
          isLight={isLight}
          customColor={customColor}
          dayNum={dayNum}
          dayLabel={dayLabel}
        />
        {dayLabel && (
          <span data-custom-color={customAttr} style={customStyle} className={mutedClass}>
            {dayLabel}
          </span>
        )}
      </>
    );
  };

  switch (item) {
    case "none":
      return isPreview ? (
        <span
          className={`text-[9.5px] font-medium italic ${
            isLight ? "text-black/30" : "text-white/30"
          }`}
        >
          {t("settings_slot_none")}
        </span>
      ) : null;

    case "battery": {
      if (data.battery && data.battery.percent <= 100) {
        const { percent, is_charging } = data.battery;
        if (style === "compact_badge") {
          return wrapSlot(
            <IdleBatteryGlyph
              style={style}
              isLight={isLight}
              customColor={customColor}
              percent={percent}
              isCharging={is_charging}
            />
          );
        }
        const isLow = !is_charging && percent <= 20;
        const stateColorClass = is_charging
          ? isLight
            ? "text-emerald-700 battery-charging idle-semantic-color"
            : "text-emerald-400 idle-semantic-color"
          : isLow
          ? isLight
            ? "text-red-700 battery-low idle-semantic-color"
            : "text-red-400 idle-semantic-color"
          : "";
        const useCustom = !is_charging && !isLow && Boolean(customColor);
        const batNumClass = stateColorClass
          ? `${isPixel ? "text-[9px]" : "text-[10.5px]"} font-semibold leading-none tabular-nums idle-stat-number ${monoClass} ${stateColorClass}`
          : valClass;
        const hidePercentSymbol =
          style === "swiss" || style === "pixel" || style === "dot_matrix";

        return wrapSlot(
          <>
            <IdleBatteryGlyph
              style={style}
              isLight={isLight}
              customColor={customColor}
              percent={percent}
              isCharging={is_charging}
            />
            <span
              data-custom-color={useCustom ? "1" : undefined}
              style={useCustom ? customStyle : undefined}
              className={batNumClass}
            >
              {percent}
              {!hidePercentSymbol && (
                <span
                  data-custom-color={useCustom ? "1" : undefined}
                  style={useCustom ? customStyle : undefined}
                  className={
                    stateColorClass
                      ? `${isPixel ? "text-[7.5px]" : "text-[8.5px]"} font-semibold ml-[1px] opacity-75 idle-unit-sub ${monoClass} ${stateColorClass}`
                      : unitClass
                  }
                >
                  %
                </span>
              )}
            </span>
          </>
        );
      }

      if (isPreview) {
        if (style === "compact_badge") {
          return wrapSlot(
            <IdleBatteryGlyph
              style={style}
              isLight={isLight}
              customColor={customColor}
              percent={86}
              isCharging={true}
            />
          );
        }
        const hidePercentSymbol =
          style === "swiss" || style === "pixel" || style === "dot_matrix";
        return wrapSlot(
          <>
            <IdleBatteryGlyph
              style={style}
              isLight={isLight}
              customColor={customColor}
              percent={86}
              isCharging={true}
            />
            <span data-custom-color={customAttr} style={customStyle} className={valClass}>
              86
              {!hidePercentSymbol && (
                <span data-custom-color={customAttr} style={customStyle} className={unitClass}>
                  %
                </span>
              )}
            </span>
          </>
        );
      }

      return (
        <Tooltip content={data.fullDateTitle} side="bottom">
          {wrapSlot(renderDateInner())}
        </Tooltip>
      );
    }

    case "clock": {
      const timeStr = data.time.toLocaleTimeString([], {
        hour: "2-digit",
        minute: "2-digit",
      });
      const colonIdx = timeStr.indexOf(":");
      const hours = colonIdx >= 0 ? timeStr.slice(0, colonIdx) : timeStr;
      const minsAndRest = colonIdx >= 0 ? timeStr.slice(colonIdx + 1) : "";

      const isJewelMetallic = style === "jewels" && !customColor && !isLight;
      const clockSizeClass =
        style === "pixel"
          ? "text-[10.5px] tracking-[-0.02em]"
          : style === "dot_matrix"
          ? "text-[12px] font-bold tracking-[0.04em]"
          : style === "split_wing"
          ? "text-[12.5px]"
          : style === "swiss"
          ? "text-[11.5px] tracking-[0.01em]"
          : "text-[12px] tracking-[-0.015em]";

      const clockStyle: React.CSSProperties | undefined = customColor
        ? customStyle
        : isJewelMetallic
        ? {
            background: "linear-gradient(180deg, #ffffff 30%, #cbd5e1 100%)",
            WebkitBackgroundClip: "text",
            WebkitTextFillColor: "transparent",
          }
        : undefined;

      const colonStyle: React.CSSProperties = isJewelMetallic
        ? { WebkitTextFillColor: "rgba(255,255,255,0.40)" }
        : style === "dot_matrix" && !customColor
        ? { color: isLight ? "#dc2626" : "#ef4444" }
        : { opacity: style === "pixel" ? 0.72 : 0.42 };

      return wrapSlot(
        <span
          data-custom-color={customAttr}
          style={clockStyle}
          className={`${clockSizeClass} font-semibold leading-none tabular-nums idle-clock-anchor ${monoClass} ${
            customColor || isJewelMetallic
              ? ""
              : isLight
              ? "text-slate-950"
              : style === "pixel"
              ? "text-[#fff4d6]"
              : "text-white"
          }`}
        >
          {colonIdx >= 0 ? (
            <>
              {hours}
              <span
                data-custom-color={style === "dot_matrix" && !customColor ? "1" : undefined}
                className="mx-[0.5px]"
                style={colonStyle}
              >
                :
              </span>
              {minsAndRest}
            </>
          ) : (
            timeStr
          )}
        </span>
      );
    }

    case "date":
      return (
        <Tooltip content={data.fullDateTitle} side="bottom">
          {wrapSlot(renderDateInner())}
        </Tooltip>
      );

    case "smart": {
      if (data.focusMode !== "Normal") {
        const focusLabel = data.focusMode === "Gaming" ? "Game" : data.focusMode;
        const focusTextClass =
          data.focusMode === "DND"
            ? isLight
              ? "text-indigo-700 idle-semantic-color"
              : "text-indigo-200 idle-semantic-color"
            : data.focusMode === "Gaming"
            ? isLight
              ? "text-rose-700 idle-semantic-color"
              : "text-rose-200 idle-semantic-color"
            : isLight
            ? "text-teal-700 idle-semantic-color"
            : "text-teal-200 idle-semantic-color";
        return (
          <Tooltip content={`Focus: ${data.focusMode}`} side="bottom">
            {wrapSlot(
              <>
                <IdleFocusGlyph style={style} isLight={isLight} mode={data.focusMode} />
                <span
                  data-custom-color={customAttr}
                  style={customStyle}
                  className={`${isPixel ? "text-[8.5px]" : "text-[10px]"} font-semibold leading-none idle-stat-number ${monoClass} ${
                    customColor ? "" : focusTextClass
                  }`}
                >
                  {focusLabel}
                </span>
              </>,
              {
                jewelChip: true,
                onClick: (e) => {
                  if (!isPreview && data.onOpenTab) {
                    e.stopPropagation();
                    data.onOpenTab("quick_control");
                  }
                },
              }
            )}
          </Tooltip>
        );
      }

      if (data.pendingTodosCount > 0) {
        return (
          <Tooltip content={`${data.pendingTodosCount} ${t("todo_badge")}`} side="bottom">
            {wrapSlot(
              style === "compact_badge" ? (
                renderCompactBadgeCircle(data.pendingTodosCount, "#fbbf24", "#090a0e")
              ) : (
                <>
                  <IdleTodoGlyph style={style} isLight={isLight} customColor={customColor} active={true} />
                  <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                    {data.pendingTodosCount}
                  </span>
                </>
              ),
              {
                jewelChip: true,
                onClick: (e) => {
                  if (!isPreview && data.onOpenTab) {
                    e.stopPropagation();
                    data.onOpenTab("todo");
                  }
                },
              }
            )}
          </Tooltip>
        );
      }

      if (data.stashedFilesCount > 0) {
        return (
          <Tooltip
            content={t("shelf_files_count", { count: data.stashedFilesCount })}
            side="bottom"
          >
            {wrapSlot(
              style === "compact_badge" ? (
                renderCompactBadgeCircle(data.stashedFilesCount, "#38bdf8", "#090a0e")
              ) : (
                <>
                  <IdleShelfGlyph style={style} isLight={isLight} customColor={customColor} active={true} />
                  <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                    {data.stashedFilesCount}
                  </span>
                </>
              ),
              {
                jewelChip: true,
                onClick: (e) => {
                  if (!isPreview && data.onOpenTab) {
                    e.stopPropagation();
                    data.onOpenTab("drop_shelf");
                  }
                },
              }
            )}
          </Tooltip>
        );
      }

      return (
        <Tooltip content={data.fullDateTitle} side="bottom">
          {wrapSlot(renderDateInner())}
        </Tooltip>
      );
    }

    case "ping": {
      const pingVal = data.networkPing;
      return (
        <Tooltip
          content={pingVal !== null ? `Ping: ${pingVal}ms` : "Offline"}
          side="bottom"
        >
          {wrapSlot(
            <>
              <IdlePingGlyph style={style} isLight={isLight} ping={pingVal} />
              <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                {pingVal !== null ? (
                  <>
                    {pingVal}
                    <span data-custom-color={customAttr} style={customStyle} className={unitClass}>
                      ms
                    </span>
                  </>
                ) : (
                  "Off"
                )}
              </span>
            </>
          )}
        </Tooltip>
      );
    }

    case "weather": {
      const tempText =
        data.weather?.temp || formatTemperature(28, getTemperatureUnit());
      return (
        <Tooltip
          content={data.weather?.locationName || undefined}
          side="bottom"
          disabled={!data.weather?.locationName}
        >
          {wrapSlot(
            <>
              <IdleWeatherGlyph
                style={style}
                isLight={isLight}
                customColor={customColor}
                code={data.weather?.code ?? 1}
              />
              <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                {tempText}
              </span>
            </>
          )}
        </Tooltip>
      );
    }

    case "todo": {
      const count = isPreview ? data.pendingTodosCount || 3 : data.pendingTodosCount;
      const active = count > 0;
      return (
        <Tooltip content={`${data.pendingTodosCount} ${t("todo_badge")}`} side="bottom">
          {wrapSlot(
            style === "compact_badge" && active ? (
              renderCompactBadgeCircle(count, "#fbbf24", "#090a0e")
            ) : (
              <>
                <IdleTodoGlyph style={style} isLight={isLight} customColor={customColor} active={active} />
                {active && (
                  <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                    {count}
                  </span>
                )}
              </>
            ),
            {
              jewelChip: active,
              dimmed: !active,
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("todo");
                }
              },
            }
          )}
        </Tooltip>
      );
    }

    case "prayer": {
      const sched = getImmediatePrayerSchedule();
      const next = getNextPrayerStatus(sched, data.time);
      const shortName = getPrayerShortName(next.nextPrayer, data.optLanguage);
      return (
        <Tooltip
          content={`${shortName} ${next.nextPrayerTime} (-${next.countdownText})`}
          side="bottom"
        >
          {wrapSlot(
            <>
              <IdlePrayerGlyph style={style} isLight={isLight} customColor={customColor} />
              <span data-custom-color={customAttr} style={customStyle} className={mutedClass}>
                {shortName}
              </span>
              <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                {next.nextPrayerTime}
              </span>
            </>,
            {
              jewelChip: true,
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("prayer_reminder");
                }
              },
            }
          )}
        </Tooltip>
      );
    }

    case "fps": {
      const currentFps = data.fps || 60;
      return (
        <Tooltip content={`Frame Rate: ${currentFps} FPS`} side="bottom">
          {wrapSlot(
            <span data-custom-color={customAttr} style={customStyle} className={valClass}>
              {currentFps}
              <span data-custom-color={customAttr} style={customStyle} className={`${unitClass} ml-[2px]`}>
                FPS
              </span>
            </span>
          )}
        </Tooltip>
      );
    }

    case "notifications": {
      const count = isPreview ? (data.unreadNotifCount ?? 0) || 4 : data.unreadNotifCount ?? 0;
      const active = count > 0;
      return (
        <Tooltip
          content={`${count} ${data.optLanguage === "id" ? "Notifikasi" : "Notifications"}`}
          side="bottom"
        >
          {wrapSlot(
            style === "compact_badge" && active ? (
              renderCompactBadgeCircle(count, isLight ? "#6366f1" : "#818cf8", "#ffffff")
            ) : (
              <>
                <IdleNotifGlyph style={style} isLight={isLight} customColor={customColor} active={active} />
                {active && (
                  <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                    {count}
                  </span>
                )}
              </>
            ),
            {
              jewelChip: active,
              dimmed: !active,
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("notif_center");
                }
              },
            }
          )}
        </Tooltip>
      );
    }

    case "shelf": {
      const count = isPreview ? (data.stashedFilesCount ?? 0) || 2 : data.stashedFilesCount ?? 0;
      const active = count > 0;
      return (
        <Tooltip content={t("shelf_files_count", { count })} side="bottom">
          {wrapSlot(
            style === "compact_badge" && active ? (
              renderCompactBadgeCircle(count, "#38bdf8", "#090a0e")
            ) : (
              <>
                <IdleShelfGlyph style={style} isLight={isLight} customColor={customColor} active={active} />
                {active && (
                  <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                    {count}
                  </span>
                )}
              </>
            ),
            {
              jewelChip: active,
              dimmed: !active,
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("drop_shelf");
                }
              },
            }
          )}
        </Tooltip>
      );
    }

    case "cpu": {
      const cpuVal =
        data.cpuUsage !== undefined ? Math.round(data.cpuUsage) : isPreview ? 24 : 0;
      const alertClass =
        cpuVal >= 90
          ? isLight
            ? "text-red-700 idle-semantic-color"
            : "text-red-400 idle-semantic-color"
          : cpuVal >= 75
          ? isLight
            ? "text-amber-700 idle-semantic-color"
            : "text-amber-300 idle-semantic-color"
          : "";
      const useCustom = !alertClass && Boolean(customColor);
      return (
        <Tooltip content={`CPU: ${cpuVal}%`} side="bottom">
          {wrapSlot(
            <>
              <IdleCpuGlyph style={style} isLight={isLight} customColor={customColor} usage={cpuVal} />
              <span
                data-custom-color={useCustom ? "1" : undefined}
                style={useCustom ? customStyle : undefined}
                className={
                  alertClass
                    ? `${isPixel ? "text-[9px]" : "text-[10.5px]"} font-semibold leading-none tabular-nums idle-stat-number ${monoClass} ${alertClass}`
                    : valClass
                }
              >
                {cpuVal}
                {style !== "compact_badge" && (
                  <span
                    data-custom-color={useCustom ? "1" : undefined}
                    style={useCustom ? customStyle : undefined}
                    className={
                      alertClass
                        ? `${isPixel ? "text-[7.5px]" : "text-[8.5px]"} font-semibold ml-[1px] opacity-75 idle-unit-sub ${monoClass} ${alertClass}`
                        : unitClass
                    }
                  >
                    %
                  </span>
                )}
              </span>
            </>,
            {
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("sys_monitor");
                }
              },
            }
          )}
        </Tooltip>
      );
    }

    case "ram": {
      const ramVal =
        data.ramUsage !== undefined ? Math.round(data.ramUsage) : isPreview ? 52 : 0;
      const usedGb = data.ramUsedGb?.toFixed(1);
      const totalGb = data.ramTotalGb?.toFixed(1);
      const tip =
        usedGb && totalGb
          ? `RAM: ${ramVal}% (${usedGb}/${totalGb} GB)`
          : `RAM: ${ramVal}%`;
      const alertClass =
        ramVal >= 88
          ? isLight
            ? "text-red-700 idle-semantic-color"
            : "text-red-400 idle-semantic-color"
          : ramVal >= 75
          ? isLight
            ? "text-amber-700 idle-semantic-color"
            : "text-amber-300 idle-semantic-color"
          : "";
      const useCustom = !alertClass && Boolean(customColor);
      return (
        <Tooltip content={tip} side="bottom">
          {wrapSlot(
            <>
              <IdleRamGlyph style={style} isLight={isLight} customColor={customColor} usage={ramVal} />
              <span
                data-custom-color={useCustom ? "1" : undefined}
                style={useCustom ? customStyle : undefined}
                className={
                  alertClass
                    ? `${isPixel ? "text-[9px]" : "text-[10.5px]"} font-semibold leading-none tabular-nums idle-stat-number ${monoClass} ${alertClass}`
                    : valClass
                }
              >
                {ramVal}
                {style !== "compact_badge" && (
                  <span
                    data-custom-color={useCustom ? "1" : undefined}
                    style={useCustom ? customStyle : undefined}
                    className={
                      alertClass
                        ? `${isPixel ? "text-[7.5px]" : "text-[8.5px]"} font-semibold ml-[1px] opacity-75 idle-unit-sub ${monoClass} ${alertClass}`
                        : unitClass
                    }
                  >
                    %
                  </span>
                )}
              </span>
            </>,
            {
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("sys_monitor");
                }
              },
            }
          )}
        </Tooltip>
      );
    }

    case "netspeed": {
      const mbps = data.netDownMbps ?? (isPreview ? 6.4 * 8 : undefined);
      const compactUnit =
        style === "swiss" ||
        style === "pixel" ||
        style === "dot_matrix" ||
        style === "compact_badge";
      const parts = splitNetSpeedParts(mbps, compactUnit);
      const downM = data.netDownMbps ? (data.netDownMbps / 8).toFixed(2) : "0.00";
      const upM = data.netUpMbps ? (data.netUpMbps / 8).toFixed(2) : "0.00";
      return (
        <Tooltip content={`↓ ${downM} MB/s · ↑ ${upM} MB/s`} side="bottom">
          {wrapSlot(
            <>
              <IdleNetGlyph
                style={style}
                isLight={isLight}
                customColor={customColor}
                isActive={parts.isActive}
                hasUpload={(data.netUpMbps ?? 0) > 0.05}
              />
              <span data-custom-color={customAttr} style={customStyle} className={valClass}>
                {parts.value}
                <span data-custom-color={customAttr} style={customStyle} className={unitClass}>
                  {parts.unit}
                </span>
              </span>
            </>,
            {
              dimmed: !parts.isActive,
              onClick: (e) => {
                if (!isPreview && data.onOpenTab) {
                  e.stopPropagation();
                  data.onOpenTab("sys_monitor");
                }
              },
            }
          )}
        </Tooltip>
      );
    }
  }
};

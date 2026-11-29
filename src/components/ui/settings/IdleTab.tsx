import React, { useState } from "react";
import { ArrowLeftRight, RotateCcw } from "lucide-react";
import {
  IdleContentStyle,
  IdleLayoutConfig,
  IdleSlotItem,
  IdleSlotPosition,
  IdleRuntimeData,
  DEFAULT_IDLE_CONTENT_STYLE,
  DEFAULT_IDLE_LAYOUT,
  IdleSlotView,
  getItemLabel,
  measureIdleLayoutWidth,
  splitDateDisplay,
} from "../IdleLayoutSetting";
import { IdleOptionGlyph } from "../idle/IdleOptionGlyph";
import { IdleStylePicker } from "./IdleStylePicker";
import { IdleMascot } from "../IdleMascot";
import { Tooltip } from "../Tooltip";
import { t } from "../../../services/i18n";

export interface IdleTabProps {
  layout: IdleLayoutConfig;
  onChangeLayout: (next: IdleLayoutConfig) => void;
  idleStyle?: IdleContentStyle;
  onChangeIdleStyle?: (next: IdleContentStyle) => void;
  runtimeData: IdleRuntimeData;
}

const ALL_IDLE_ITEMS: IdleSlotItem[] = [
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
  "notifications",
  "shelf",
  "fps",
  "none",
];

const getOptionBgClass = (
  id: IdleSlotItem,
  isSelected: boolean,
  isLightMode: boolean
) => {
  if (isSelected) {
    return isLightMode ? "bg-white text-[#007aff] shadow-sm" : "bg-white/20 text-white";
  }

  if (isLightMode) {
    switch (id) {
      case "battery":
        return "bg-emerald-100/90";
      case "clock":
        return "bg-blue-100/90";
      case "date":
        return "bg-sky-100/90";
      case "cpu":
        return "bg-violet-100/90";
      case "ram":
        return "bg-purple-100/90";
      case "netspeed":
        return "bg-sky-100/90";
      case "smart":
        return "bg-purple-100/90";
      case "ping":
        return "bg-green-100/90";
      case "weather":
        return "bg-amber-100/90";
      case "todo":
        return "bg-orange-100/90";
      case "prayer":
        return "bg-emerald-100/90";
      case "fps":
        return "bg-teal-100/90";
      case "notifications":
        return "bg-indigo-100/90";
      case "shelf":
        return "bg-cyan-100/90";
      case "none":
      default:
        return "bg-neutral-200/90";
    }
  }

  // Dark mode unselected
  switch (id) {
    case "battery":
      return "bg-[#132c1e]";
    case "clock":
      return "bg-[#142333]";
    case "date":
      return "bg-[#182338]";
    case "cpu":
      return "bg-[#221833]";
    case "ram":
      return "bg-[#2a1836]";
    case "netspeed":
      return "bg-[#102538]";
    case "smart":
      return "bg-[#26182e]";
    case "ping":
      return "bg-[#132c22]";
    case "weather":
      return "bg-[#2c2410]";
    case "todo":
      return "bg-[#2c2010]";
    case "prayer":
      return "bg-[#10291f]";
    case "fps":
      return "bg-[#132c2c]";
    case "notifications":
      return "bg-[#1d1b38]";
    case "shelf":
      return "bg-[#102936]";
    case "none":
    default:
      return "bg-[#1c1c20]";
  }
};

export const IdleTab: React.FC<IdleTabProps> = ({
  layout,
  onChangeLayout,
  idleStyle,
  onChangeIdleStyle,
  runtimeData,
}) => {
  const [activeSlot, setActiveSlot] = useState<IdleSlotPosition>("right");
  const activeStyle: IdleContentStyle =
    idleStyle ?? runtimeData.idleStyle ?? DEFAULT_IDLE_CONTENT_STYLE;

  const isLightMode =
    runtimeData.isLightMode ??
    (typeof document !== "undefined" && document.documentElement.classList.contains("light"));

  const handleSelectItem = (item: IdleSlotItem) => {
    const next: IdleLayoutConfig = { ...layout };
    const previousItemInActive = next[activeSlot];

    if (item !== "none") {
      (["left", "center", "right"] as IdleSlotPosition[]).forEach((pos) => {
        if (pos !== activeSlot && next[pos] === item) {
          next[pos] = previousItemInActive;
        }
      });
    }

    next[activeSlot] = item;
    onChangeLayout(next);
  };

  const handleSwapLeftRight = () => {
    onChangeLayout({
      left: layout.right,
      center: layout.center,
      right: layout.left,
    });
  };

  const handleReset = () => {
    onChangeLayout({ ...DEFAULT_IDLE_LAYOUT });
    onChangeIdleStyle?.(DEFAULT_IDLE_CONTENT_STYLE);
  };

  const activeSlotName =
    activeSlot === "left"
      ? t("settings_idle_pos_left")
      : activeSlot === "center"
      ? t("settings_idle_pos_center")
      : t("settings_idle_pos_right");

  const previewData: IdleRuntimeData = {
    ...runtimeData,
    battery: runtimeData.battery ?? { percent: 86, is_charging: true },
    pendingTodosCount: runtimeData.pendingTodosCount || 3,
    unreadNotifCount: (runtimeData.unreadNotifCount ?? 0) || 4,
    stashedFilesCount: (runtimeData.stashedFilesCount ?? 0) || 2,
    cpuUsage: runtimeData.cpuUsage ?? 24,
    ramUsage: runtimeData.ramUsage ?? 52,
    netDownMbps: runtimeData.netDownMbps ?? 6.4 * 8,
    isLightMode,
    idleStyle: activeStyle,
    customTextColor: null,
  };
  const activeCount =
    (layout.left !== "none" ? 1 : 0) +
    (layout.center !== "none" ? 1 : 0) +
    (layout.right !== "none" ? 1 : 0);
  const topPreviewEstWidth = measureIdleLayoutWidth(
    layout,
    previewData,
    "600 10.5px 'Inter', sans-serif",
    false,
    false,
    "default",
    activeStyle
  );
  const topPreviewScale =
    topPreviewEstWidth > 340
      ? Math.max(0.76, Math.min(1, 340 / topPreviewEstWidth))
      : 1;

  return (
    <div
      className={`w-full rounded-[18px] p-5 flex flex-col gap-4 ${
        isLightMode
          ? "bg-white border border-black/[0.08] shadow-[0_2px_10px_rgba(0,0,0,0.03)]"
          : "bg-[#121318] border border-white/[0.07] shadow-[0_4px_20px_rgba(0,0,0,0.28)]"
      }`}
    >
      {/* Header Row */}
      <div className="flex items-center justify-between">
        <span
          className={`text-[11px] font-semibold tracking-wider uppercase ${
            isLightMode ? "text-neutral-500" : "text-zinc-400"
          }`}
        >
          {t("settings_idle_preview_title")}
        </span>
        <div className="flex items-center gap-1.5">
          <button
            type="button"
            onClick={handleSwapLeftRight}
            className={`px-3 py-1 rounded-full text-[11px] font-medium flex items-center gap-1.5 transition-colors cursor-pointer ${
              isLightMode
                ? "bg-black/[0.05] hover:bg-black/[0.09] text-[#1d1d1f]"
                : "bg-white/[0.06] hover:bg-white/[0.12] text-white"
            }`}
          >
            <ArrowLeftRight size={12} />
            <span>{t("settings_idle_swap_lr")}</span>
          </button>
          <Tooltip content={t("settings_idle_reset")} side="top">
            <button
              type="button"
              onClick={handleReset}
              className={`w-7 h-7 rounded-full flex items-center justify-center transition-colors cursor-pointer ${
                isLightMode
                  ? "bg-black/[0.05] hover:bg-black/[0.09] text-neutral-600 hover:text-black"
                  : "bg-white/[0.06] hover:bg-white/[0.12] text-zinc-400 hover:text-white"
              }`}
            >
              <RotateCcw size={12} />
            </button>
          </Tooltip>
        </div>
      </div>

      {/* Simulated Notch Surface (1:1 parity with live IdleSlotView) */}
      <div
        className={`w-full h-[64px] rounded-[14px] flex items-center justify-center px-4 overflow-hidden select-none ${
          isLightMode ? "bg-neutral-100 border border-black/[0.06]" : "bg-[#0c0c10] border border-white/[0.06]"
        }`}
      >
        <div
          className={`h-[34px] rounded-full flex items-center justify-center shrink-0 whitespace-nowrap idle-preview-notch relative overflow-hidden ${
            activeStyle === "split_wing"
              ? "px-2.5 gap-[9px]"
              : activeStyle === "compact_badge"
              ? "px-3 gap-[10px]"
              : "px-4 gap-[13px]"
          } ${
            isLightMode
              ? "bg-white border border-black/10 shadow-sm"
              : activeStyle === "jewels"
              ? "border border-white/[0.16] shadow-sm"
              : activeStyle === "pixel"
              ? "bg-[#0d0c16] border border-white/[0.12] shadow-sm"
              : "bg-[#06070a] border border-white/[0.10] shadow-sm"
          }`}
          style={{
            transform: topPreviewScale < 1 ? `scale(${topPreviewScale})` : undefined,
            transformOrigin: "center",
            ...(!isLightMode && activeStyle === "jewels"
              ? {
                  background: "linear-gradient(180deg, #131620 0%, #06070b 100%)",
                  boxShadow: "inset 0 1px 0 rgba(255,255,255,0.14)",
                }
              : {}),
          }}
        >
          {layout.left === "none" && layout.center === "none" && layout.right === "none" ? (
            <div className="w-[140px] h-full relative">
              <IdleMascot idleHeight={30} loop={true} isLightMode={isLightMode} />
            </div>
          ) : (
            <>
              {layout.left !== "none" && (
                <IdleSlotView
                  item={layout.left}
                  data={previewData}
                  isPreview={true}
                  slotPosition="left"
                  activeSlotCount={activeCount}
                />
              )}
              {layout.center !== "none" && (
                <IdleSlotView
                  item={layout.center}
                  data={previewData}
                  isPreview={true}
                  slotPosition="center"
                  activeSlotCount={activeCount}
                />
              )}
              {layout.right !== "none" && (
                <IdleSlotView
                  item={layout.right}
                  data={previewData}
                  isPreview={true}
                  slotPosition="right"
                  activeSlotCount={activeCount}
                />
              )}
            </>
          )}
        </div>
      </div>

      {/* 7 Idle Visual Style Cards */}
      {onChangeIdleStyle && (
        <IdleStylePicker
          value={activeStyle}
          onChange={onChangeIdleStyle}
          layout={layout}
          runtimeData={previewData}
          isLightMode={isLightMode}
        />
      )}

      {/* 3 Slot Selector Tabs */}
      <div className="grid grid-cols-3 gap-2">
        {(["left", "center", "right"] as IdleSlotPosition[]).map((pos) => {
          const isSelected = activeSlot === pos;
          const posTitle =
            pos === "left"
              ? t("settings_idle_pos_left")
              : pos === "center"
              ? t("settings_idle_pos_center")
              : t("settings_idle_pos_right");
          const item = layout[pos];
          const itemText = getItemLabel(item);

          return (
            <button
              key={pos}
              type="button"
              onClick={() => setActiveSlot(pos)}
              className={`h-9 rounded-[10px] px-3 flex items-center justify-between text-[11.5px] transition-all cursor-pointer ${
                isSelected
                  ? "bg-[#0a84ff]/15 border border-[#0a84ff] text-[#0a84ff] shadow-sm font-semibold"
                  : isLightMode
                  ? "bg-neutral-50 hover:bg-neutral-100 border border-black/[0.08] text-neutral-600"
                  : "bg-white/[0.03] hover:bg-white/[0.06] border border-white/[0.06] text-zinc-400"
              }`}
            >
              <span
                className={`text-[10px] font-bold tracking-wider uppercase ${
                  isSelected ? "text-[#0a84ff]" : isLightMode ? "text-neutral-500" : "text-zinc-500"
                }`}
              >
                {posTitle}
              </span>
              <span
                className={`font-semibold truncate max-w-[90px] ${
                  isSelected ? "text-[#0a84ff]" : isLightMode ? "text-[#1d1d1f]" : "text-white/90"
                }`}
              >
                {itemText}
              </span>
            </button>
          );
        })}
      </div>

      {/* Options Section */}
      <div className="flex flex-col gap-2">
        <span
          className={`text-[11px] font-medium ${
            isLightMode ? "text-neutral-500" : "text-zinc-400"
          }`}
        >
          {t("settings_idle_pick_for", { pos: activeSlotName })}
        </span>

        {/* 3x5 Grid */}
        <div className="grid grid-cols-2 sm:grid-cols-3 gap-2">
          {ALL_IDLE_ITEMS.map((itemId) => {
            const isSelected = layout[activeSlot] === itemId;
            const label = getItemLabel(itemId);
            const { dayLabel, dayNum } = splitDateDisplay(previewData.dateDisplay, previewData.time);

            return (
              <button
                key={itemId}
                type="button"
                onClick={() => handleSelectItem(itemId)}
                className={`h-9 px-2.5 rounded-[10px] flex items-center gap-2 text-[12px] font-medium transition-all cursor-pointer ${
                  isSelected
                    ? "bg-[#0a84ff] text-white shadow-sm font-semibold"
                    : isLightMode
                    ? "bg-neutral-50 hover:bg-neutral-100 border border-black/[0.06] text-[#1d1d1f]"
                    : "bg-white/[0.03] hover:bg-white/[0.07] border border-white/[0.05] text-zinc-300 hover:text-white"
                }`}
              >
                <div
                  className={`w-6 h-5 rounded-[6px] flex items-center justify-center shrink-0 overflow-hidden idle-option-icon-box ${getOptionBgClass(
                    itemId,
                    isSelected,
                    isLightMode
                  )}`}
                >
                  <IdleOptionGlyph
                    item={itemId}
                    style={activeStyle}
                    isSelected={isSelected}
                    isLightMode={isLightMode}
                    dayNum={dayNum}
                    dayLabel={dayLabel}
                  />
                </div>
                <span className="truncate">{label}</span>
              </button>
            );
          })}
        </div>
      </div>
    </div>
  );
};

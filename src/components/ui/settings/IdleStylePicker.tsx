import React from "react";
import { Check } from "lucide-react";
import {
  IDLE_CONTENT_STYLE_META,
  IdleContentStyle,
  IdleLayoutConfig,
  IdleRuntimeData,
  IdleSlotView,
  measureIdleLayoutWidth,
} from "../IdleLayoutSetting";
import { t } from "../../../services/i18n";

interface IdleStylePickerProps {
  value: IdleContentStyle;
  onChange: (style: IdleContentStyle) => void;
  layout: IdleLayoutConfig;
  runtimeData: IdleRuntimeData;
  isLightMode: boolean;
}

export const IdleStylePicker: React.FC<IdleStylePickerProps> = ({
  value,
  onChange,
  layout,
  runtimeData,
  isLightMode,
}) => {
  const isId = runtimeData.optLanguage === "id";
  const hasAnySlot =
    layout.left !== "none" || layout.center !== "none" || layout.right !== "none";
  const sampleLayout: IdleLayoutConfig = hasAnySlot
    ? layout
    : { left: "battery", center: "clock", right: "date" };

  // Keep preview measurement inputs aligned with IdleSlotView(isPreview=true) sample fallbacks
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
    customTextColor: null,
  };
  const activeCount =
    (sampleLayout.left !== "none" ? 1 : 0) +
    (sampleLayout.center !== "none" ? 1 : 0) +
    (sampleLayout.right !== "none" ? 1 : 0);

  return (
    <div className="flex flex-col gap-2">
      <div className="flex items-center justify-between">
        <span
          className={`text-[11px] font-semibold tracking-wider uppercase ${
            isLightMode ? "text-neutral-500" : "text-zinc-400"
          }`}
        >
          {t("settings_idle_style")}
        </span>
        <span
          className={`text-[10.5px] ${
            isLightMode ? "text-neutral-400" : "text-zinc-500"
          }`}
        >
          {t("settings_idle_style_desc")}
        </span>
      </div>

      <div className="grid grid-cols-2 gap-2">
        {IDLE_CONTENT_STYLE_META.map((opt, idx) => {
          const isSelected = value === opt.id;
          const isWing = opt.id === "split_wing";
          const isJewels = opt.id === "jewels";
          const isPixel = opt.id === "pixel";
          const isCompact = opt.id === "compact_badge";
          const isTrailingOdd =
            IDLE_CONTENT_STYLE_META.length % 2 === 1 &&
            idx === IDLE_CONTENT_STYLE_META.length - 1;
          const estWidth = measureIdleLayoutWidth(
            sampleLayout,
            previewData,
            "600 10.5px 'Inter', sans-serif",
            false,
            false,
            "compact",
            opt.id
          );
          const maxPillBudget = isTrailingOdd ? 340 : 188;
          const previewScale =
            estWidth > maxPillBudget
              ? Math.max(0.72, Math.min(1, maxPillBudget / estWidth))
              : 1;

          return (
            <button
              key={opt.id}
              type="button"
              onClick={() => onChange(opt.id)}
              className={`group rounded-[13px] p-2.5 flex flex-col gap-2 text-left transition-all cursor-pointer border ${
                isTrailingOdd ? "col-span-2" : ""
              } ${
                isSelected
                  ? isLightMode
                    ? "bg-[#0a84ff]/[0.07] border-[#0a84ff] shadow-sm"
                    : "bg-[#0a84ff]/[0.12] border-[#0a84ff] shadow-sm"
                  : isLightMode
                  ? "bg-neutral-50 hover:bg-neutral-100/90 border-black/[0.07]"
                  : "bg-white/[0.025] hover:bg-white/[0.05] border-white/[0.07]"
              }`}
            >
              <div className="flex items-center justify-between gap-2 w-full">
                <div className="flex items-center gap-1.5 min-w-0">
                  <span
                    className={`text-[11.5px] font-semibold truncate ${
                      isSelected
                        ? "text-[#0a84ff]"
                        : isLightMode
                        ? "text-neutral-900"
                        : "text-white/95"
                    }`}
                  >
                    {isId ? opt.nameId : opt.nameEn}
                  </span>
                </div>
                {isSelected ? (
                  <span className="w-4 h-4 rounded-full bg-[#0a84ff] text-white flex items-center justify-center shrink-0">
                    <Check size={10} strokeWidth={3} />
                  </span>
                ) : (
                  <span
                    className={`text-[9px] font-semibold uppercase tracking-wider px-1.5 py-0.5 rounded-[5px] shrink-0 ${
                      isLightMode
                        ? "bg-black/[0.05] text-neutral-500"
                        : "bg-white/[0.06] text-zinc-400"
                    }`}
                  >
                    {isId ? opt.tagId : opt.tagEn}
                  </span>
                )}
              </div>

              {/* Mini simulated notch pill using real IdleSlotView */}
              <div
                className={`w-full h-[42px] rounded-[10px] flex items-center justify-center px-2 overflow-hidden select-none ${
                  isLightMode
                    ? "bg-neutral-200/75 border border-black/[0.05]"
                    : "bg-[#090a0e] border border-white/[0.05]"
                }`}
              >
                <div
                  className={`h-[28px] rounded-full flex items-center justify-center shrink-0 whitespace-nowrap idle-preview-notch ${
                    isWing
                      ? "px-2 gap-[6px]"
                      : isCompact
                      ? "px-2.5 gap-[8px]"
                      : "px-3 gap-[10px]"
                  } ${
                    isLightMode
                      ? "bg-white border border-black/10 shadow-sm"
                      : isJewels
                      ? "border border-white/[0.15] shadow-sm"
                      : isPixel
                      ? "bg-[#0d0c16] border border-white/[0.12] shadow-sm"
                      : "bg-[#06070a] border border-white/[0.10] shadow-sm"
                  }`}
                  style={{
                    transform: previewScale < 1 ? `scale(${previewScale})` : undefined,
                    transformOrigin: "center",
                    ...(!isLightMode && isJewels
                      ? {
                          background:
                            "linear-gradient(180deg, #131620 0%, #06070b 100%)",
                          boxShadow: "inset 0 1px 0 rgba(255,255,255,0.14)",
                        }
                      : {}),
                  }}
                >
                  {sampleLayout.left !== "none" && (
                    <IdleSlotView
                      item={sampleLayout.left}
                      data={previewData}
                      isPreview={true}
                      slotPosition="left"
                      activeSlotCount={activeCount}
                      idleStyleOverride={opt.id}
                    />
                  )}
                  {sampleLayout.center !== "none" && (
                    <IdleSlotView
                      item={sampleLayout.center}
                      data={previewData}
                      isPreview={true}
                      slotPosition="center"
                      activeSlotCount={activeCount}
                      idleStyleOverride={opt.id}
                    />
                  )}
                  {sampleLayout.right !== "none" && (
                    <IdleSlotView
                      item={sampleLayout.right}
                      data={previewData}
                      isPreview={true}
                      slotPosition="right"
                      activeSlotCount={activeCount}
                      idleStyleOverride={opt.id}
                    />
                  )}
                </div>
              </div>
            </button>
          );
        })}
      </div>
    </div>
  );
};

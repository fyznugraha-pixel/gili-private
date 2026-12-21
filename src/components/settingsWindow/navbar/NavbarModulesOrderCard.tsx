import React, { useState } from "react";
import {
  NavbarConfig,
  NavbarFullWidthAlign,
  resolveModuleFullWidthZone,
} from "../../../types/navbar";
import { GripVertical, Plus, X } from "lucide-react";
import { Language } from "../../../services/i18n";
import { useTaskbarLang, tx } from "../../../services/taskbarI18n";
import {
  getLocalizedModuleMeta,
} from "../../../modules/moduleI18n";
import { getCatalogModule } from "../../../modules/components/NavbarModuleUnifiedPreview";
import { IosFancyModulePreview } from "../../../modules/components/IosFancyModulePreview";
import { Tooltip } from "../../ui/Tooltip";
import { TactileModulesRailIcon } from "../SettingsTactileIcons";
import { NavbarCardHeader } from "./NavbarCardHeader";

const LocalizedOrderPreview: React.FC<{
  moduleId: string;
  variant: "compact" | "pill";
  lang: Language;
}> = React.memo(({ moduleId, variant, lang }) => {
  const item = getCatalogModule(moduleId);
  const resolvedId = item?.id ?? moduleId;
  return (
    <IosFancyModulePreview
      moduleId={resolvedId}
      variant={variant}
      lang={lang}
      className="pointer-events-none"
    />
  );
});

interface NavbarModulesOrderCardProps {
  config: NavbarConfig;
  onChange: (patch: Partial<NavbarConfig>) => void;
  onOpenAddModule: () => void;
  isLightMode?: boolean;
  optLanguage?: Language;
}

const CORE_MODULE_META: Record<
  string,
  {
    titleId: string;
    titleEn: string;
    descId: string;
    descEn: string;
    svg: React.ReactNode;
  }
> = {
  start: {
    titleId: "Menu Mulai",
    titleEn: "Start Menu",
    descId: "Tombol Windows Start",
    descEn: "Windows Start button",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
        <rect x="3" y="3" width="7" height="7" rx="1.5" />
        <rect x="14" y="3" width="7" height="7" rx="1.5" />
        <rect x="3" y="14" width="7" height="7" rx="1.5" />
        <rect x="14" y="14" width="7" height="7" rx="1.5" />
      </svg>
    ),
  },
  search: {
    titleId: "Pencarian",
    titleEn: "Search",
    descId: "Tombol pencarian aplikasi & file",
    descEn: "Search apps and files button",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.9" strokeLinecap="round" strokeLinejoin="round">
        <circle cx="11" cy="11" r="7" />
        <line x1="21" y1="21" x2="16.65" y2="16.65" />
      </svg>
    ),
  },
  pinnedApps: {
    titleId: "Aplikasi Disematkan",
    titleEn: "Pinned Apps",
    descId: "Aplikasi favorit di taskbar",
    descEn: "Apps you keep on the bar",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
        <path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" />
      </svg>
    ),
  },
  runningApps: {
    titleId: "Aplikasi Aktif",
    titleEn: "Running Apps",
    descId: "Jendela terbuka dengan live preview",
    descEn: "Open windows with live previews",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
        <circle cx="12" cy="12" r="9" />
        <path d="M3 12h18M12 3a14 14 0 0 1 0 18M12 3a14 14 0 0 0 0 18" />
      </svg>
    ),
  },
  hiddenTray: {
    titleId: "Tray Tersembunyi",
    titleEn: "Hidden Tray",
    descId: "Ikon panah untuk aplikasi latar belakang",
    descEn: "Overflow button for hidden tray apps",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round">
        <polyline points="6 15 12 9 18 15" />
      </svg>
    ),
  },
  systemIcons: {
    titleId: "Ikon Sistem",
    titleEn: "System Icons",
    descId: "Wi-Fi, volume & baterai",
    descEn: "Wi-Fi, volume & battery",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
        <path d="M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0M12 19.5h.01" />
      </svg>
    ),
  },
  notifications: {
    titleId: "Notifikasi",
    titleEn: "Notifications",
    descId: "Badge dan pusat notifikasi",
    descEn: "Badge and notification center",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
        <path d="M6 9a6 6 0 0 1 12 0c0 6 2 7 2 7H4s2-1 2-7M10 20a2 2 0 0 0 4 0" />
      </svg>
    ),
  },
  clockDate: {
    titleId: "Jam & Tanggal",
    titleEn: "Clock & Date",
    descId: "Waktu, tanggal dan kalender",
    descEn: "Time, date and calendar",
    svg: (
      <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
        <circle cx="12" cy="12" r="9" />
        <path d="M12 7v5l3 2" />
      </svg>
    ),
  },
};

export const NavbarModulesOrderCard: React.FC<NavbarModulesOrderCardProps> = ({
  config,
  onChange,
  onOpenAddModule,
  isLightMode = false,
  optLanguage,
}) => {
  const taskbarLang = useTaskbarLang();
  const lang: Language = optLanguage ?? taskbarLang;
  const isId = lang === "id";
  const [dragIndex, setDragIndex] = useState<number | null>(null);
  const [dragOverIndex, setDragOverIndex] = useState<number | null>(null);

  const cardBg = isLightMode
    ? "bg-white border-black/[0.09] shadow-[0_1px_2px_rgba(15,23,42,0.04)]"
    : "bg-[#171921] border-white/[0.08] shadow-[inset_0_1px_0_rgba(255,255,255,0.04)]";

  const handleToggleModule = (id: string) => {
    const nextModules = config.modules.map((m) =>
      m.id === id ? { ...m, enabled: !m.enabled } : m
    );
    onChange({ modules: nextModules });
  };

  const handleRemoveModule = (id: string) => {
    const nextModules = config.modules.filter((m) => m.id !== id);
    onChange({ modules: nextModules });
  };

  const handleSetViewMode = (id: string, view: "compact" | "full") => {
    const nextModules = config.modules.map((m) =>
      m.id === id ? { ...m, view } : m
    );
    onChange({ modules: nextModules });
  };

  const handleSetGroup = (id: string, group: 1 | 2 | 3) => {
    const syncCoreApps = id === "pinnedApps" || id === "runningApps";
    const nextModules = config.modules.map((m) =>
      m.id === id || (syncCoreApps && (m.id === "pinnedApps" || m.id === "runningApps"))
        ? { ...m, group }
        : m
    );
    onChange({ modules: nextModules });
  };

  const handleSetFullWidthZone = (id: string, fwZone: NavbarFullWidthAlign) => {
    const syncCoreApps = id === "pinnedApps" || id === "runningApps";
    const nextModules = config.modules.map((m) =>
      m.id === id || (syncCoreApps && (m.id === "pinnedApps" || m.id === "runningApps"))
        ? { ...m, fwZone }
        : m
    );
    onChange({ modules: nextModules });
  };

  const isFullWidth = config.shape === "fullWidth";
  const fullWidthAlign: NavbarFullWidthAlign =
    config.fullWidthAlign === "left" || config.fullWidthAlign === "right"
      ? config.fullWidthAlign
      : "center";
  const isVerticalEdge = config.position === "left" || config.position === "right";
  const zoneOptions: {
    value: 1 | 2 | 3;
    fwZone: NavbarFullWidthAlign;
    label: string;
    tip: string;
  }[] = isVerticalEdge
    ? [
        {
          value: 1,
          fwZone: "left",
          label: tx(lang, "Top", "Atas"),
          tip: isFullWidth
            ? tx(lang, "Place in Top zone", "Taruh di zona Atas")
            : tx(lang, "Group 1 (Top section)", "Grup 1 (Bagian Atas)"),
        },
        {
          value: 2,
          fwZone: "center",
          label: tx(lang, "Center", "Tengah"),
          tip: isFullWidth
            ? tx(lang, "Place in Center zone", "Taruh di zona Tengah")
            : tx(lang, "Group 2 (Center section)", "Grup 2 (Bagian Tengah)"),
        },
        {
          value: 3,
          fwZone: "right",
          label: tx(lang, "Bottom", "Bawah"),
          tip: isFullWidth
            ? tx(lang, "Place in Bottom zone", "Taruh di zona Bawah")
            : tx(lang, "Group 3 (Bottom section)", "Grup 3 (Bagian Bawah)"),
        },
      ]
    : [
        {
          value: 1,
          fwZone: "left",
          label: tx(lang, "Left", "Kiri"),
          tip: isFullWidth
            ? tx(lang, "Place in Left zone", "Taruh di zona Kiri")
            : tx(lang, "Group 1 (Left section)", "Grup 1 (Bagian Kiri)"),
        },
        {
          value: 2,
          fwZone: "center",
          label: tx(lang, "Center", "Tengah"),
          tip: isFullWidth
            ? tx(lang, "Place in Center zone", "Taruh di zona Tengah")
            : tx(lang, "Group 2 (Center section)", "Grup 2 (Bagian Tengah)"),
        },
        {
          value: 3,
          fwZone: "right",
          label: tx(lang, "Right", "Kanan"),
          tip: isFullWidth
            ? tx(lang, "Place in Right zone", "Taruh di zona Kanan")
            : tx(lang, "Group 3 (Right section)", "Grup 3 (Bagian Kanan)"),
        },
      ];

  const handleDragStart = (e: React.DragEvent, index: number) => {
    setDragIndex(index);
    e.dataTransfer.effectAllowed = "move";
    e.dataTransfer.setData("text/plain", String(index));
  };

  const handleDragOver = (e: React.DragEvent, index: number) => {
    e.preventDefault();
    e.dataTransfer.dropEffect = "move";
    if (dragOverIndex !== index) {
      setDragOverIndex(index);
    }
  };

  const handleDrop = (e: React.DragEvent, targetIndex: number) => {
    e.preventDefault();
    const fromIndex = dragIndex;
    setDragIndex(null);
    setDragOverIndex(null);
    if (fromIndex === null || fromIndex === targetIndex) return;

    const items = config.modules.map((m) => ({ ...m }));
    const targetNeighbor = items[targetIndex];
    const [moved] = items.splice(fromIndex, 1);
    const syncCoreApps = moved.id === "pinnedApps" || moved.id === "runningApps";
    if (targetNeighbor) {
      if (config.shape === "fullWidth") {
        const targetZone = resolveModuleFullWidthZone(targetNeighbor, fullWidthAlign);
        moved.fwZone = targetZone;
        if (syncCoreApps) {
          for (const m of items) {
            if (m.id === "pinnedApps" || m.id === "runningApps") {
              m.fwZone = targetZone;
            }
          }
        }
      } else {
        moved.group = targetNeighbor.group;
        if (syncCoreApps) {
          for (const m of items) {
            if (m.id === "pinnedApps" || m.id === "runningApps") {
              m.group = targetNeighbor.group;
            }
          }
        }
      }
    }
    items.splice(targetIndex, 0, moved);
    onChange({ modules: items });
  };

  const handleDragEnd = () => {
    setDragIndex(null);
    setDragOverIndex(null);
  };

  return (
    <div className={`flex flex-col gap-3.5 p-5 rounded-[16px] border ${cardBg}`}>
      <NavbarCardHeader
        icon={<TactileModulesRailIcon size={17} />}
        title={tx(lang, "Modules & Order", "Susunan Modul")}
        subtitle={tx(
          lang,
          "Drag & drop to reorder modules. Dock width adjusts automatically.",
          "Tarik & geser untuk atur urutan modul. Lebar dock otomatis menyesuaikan."
        )}
        isLightMode={isLightMode}
        rightSlot={
          <button
            type="button"
            onClick={onOpenAddModule}
            className="flex items-center gap-1.5 px-3.5 py-2 rounded-[10px] bg-[#1D64E0] text-white text-[12px] font-semibold shadow-[inset_0_1px_0_rgba(255,255,255,0.2)] hover:bg-[#1755C4] active:scale-[0.98] transition-colors cursor-pointer shrink-0 focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6]"
          >
            <Plus size={14} strokeWidth={2.4} aria-hidden="true" />
            <span>{tx(lang, "Add module", "Tambah modul")}</span>
          </button>
        }
      />

      {/* Module Rows List */}
      <div className="flex flex-col gap-2">
        {config.modules.map((m, idx) => {
          const coreMeta = CORE_MODULE_META[m.id];
          const isCore = Boolean(coreMeta);
          const catalogItem = !isCore ? getCatalogModule(m.id) : undefined;
          const localizedMeta = !isCore
            ? getLocalizedModuleMeta(
                m.id,
                lang,
                catalogItem?.name || m.id,
                catalogItem?.description ||
                  tx(lang, "Additional taskbar module", "Modul tambahan taskbar")
              )
            : null;

          const title = coreMeta
            ? isId
              ? coreMeta.titleId
              : coreMeta.titleEn
            : localizedMeta!.name;
          const desc = coreMeta
            ? isId
              ? coreMeta.descId
              : coreMeta.descEn
            : localizedMeta!.description;

          const isDragging = dragIndex === idx;
          const isDragOver = dragOverIndex === idx && dragIndex !== idx;

          return (
            <div
              key={m.id}
              draggable
              onDragStart={(e) => handleDragStart(e, idx)}
              onDragOver={(e) => handleDragOver(e, idx)}
              onDrop={(e) => handleDrop(e, idx)}
              onDragEnd={handleDragEnd}
              className={`flex flex-wrap items-center gap-x-3 gap-y-2 rounded-[14px] border transition-all select-none ${
                isCore ? "min-h-[56px] px-3.5 py-2" : "px-3 py-2.5"
              } ${
                isDragging ? "opacity-45 scale-[0.99]" : "opacity-100"
              } ${
                isDragOver
                  ? "border-[#0a84ff] ring-1 ring-[#0a84ff]/40"
                  : isLightMode
                  ? "bg-neutral-50/90 border-black/[0.07] hover:bg-neutral-100/80"
                  : "bg-[#181920] border-white/[0.06] hover:bg-[#1e2029]"
              }`}
            >
              {/* 1-3. Drag Handle, Preview & Name (stays readable without collapsing to 0px) */}
              <div className="flex items-center gap-3 flex-1 min-w-[240px]">
              {/* 1. Drag Handle */}
              <Tooltip
                content={tx(lang, "Drag to reorder", "Tarik untuk mengubah urutan")}
                allowFlip
                isLightMode={isLightMode}
                wrapperClassName="shrink-0"
              >
                <span
                  className={`flex cursor-grab active:cursor-grabbing shrink-0 ${
                    isLightMode
                      ? "text-neutral-400 hover:text-neutral-700"
                      : "text-zinc-500 hover:text-zinc-300"
                  }`}
                >
                  <GripVertical size={16} />
                </span>
              </Tooltip>

              {/* 2. Preview: 34x34 Tile for Core Modules OR Compact Dual Preview for Catalog Modules */}
              {isCore ? (
                <span
                  className={`w-[34px] h-[34px] rounded-[10px] inline-flex items-center justify-center shrink-0 ${
                    isLightMode
                      ? "bg-blue-500/[0.12] text-blue-600"
                      : "bg-blue-500/15 text-[#3882f6]"
                  }`}
                >
                  {coreMeta.svg}
                </span>
              ) : (
                <div
                  className={`navbar-preview-dark w-[176px] h-[48px] shrink-0 rounded-[10px] bg-black px-1.5 flex items-center justify-center gap-2 overflow-hidden ${
                    isLightMode ? "border border-black/15" : "border border-white/[0.06]"
                  }`}
                >
                  <Tooltip
                    content={tx(
                      lang,
                      "Use Icon Only (Compact) view",
                      "Gunakan tampilan Hanya Ikon (Ringkas)"
                    )}
                    allowFlip
                    isLightMode={isLightMode}
                    wrapperClassName="shrink-0"
                  >
                    <button
                      type="button"
                      aria-label={tx(
                        lang,
                        "Use Icon Only (Compact) view",
                        "Gunakan tampilan Hanya Ikon (Ringkas)"
                      )}
                      aria-pressed={(m.view || "compact") === "compact"}
                      onClick={() => handleSetViewMode(m.id, "compact")}
                      className={`p-0.5 rounded-[10px] transition-all cursor-pointer shrink-0 flex items-center justify-center focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                        (m.view || "compact") === "compact"
                          ? "ring-[1.5px] ring-[#2f8bff] bg-[#2f8bff]/15"
                          : "opacity-60 hover:opacity-100"
                      }`}
                    >
                      <LocalizedOrderPreview
                        moduleId={m.id}
                        variant="compact"
                        lang={lang}
                      />
                    </button>
                  </Tooltip>
                  <Tooltip
                    content={tx(
                      lang,
                      "Use Full (Expanded) view",
                      "Gunakan tampilan Panjang (Lengkap)"
                    )}
                    allowFlip
                    isLightMode={isLightMode}
                    wrapperClassName="min-w-0 max-w-full"
                  >
                    <button
                      type="button"
                      aria-label={tx(
                        lang,
                        "Use Full (Expanded) view",
                        "Gunakan tampilan Panjang (Lengkap)"
                      )}
                      aria-pressed={m.view === "full"}
                      onClick={() => handleSetViewMode(m.id, "full")}
                      className={`p-0.5 rounded-[10px] transition-all cursor-pointer min-w-0 max-w-full overflow-hidden flex items-center justify-center focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                        m.view === "full"
                          ? "ring-[1.5px] ring-[#2f8bff] bg-[#2f8bff]/15"
                          : "opacity-60 hover:opacity-100"
                      }`}
                    >
                      <LocalizedOrderPreview
                        moduleId={m.id}
                        variant="pill"
                        lang={lang}
                      />
                    </button>
                  </Tooltip>
                </div>
              )}

              {/* 3. Name & Description */}
              <div className="flex-1 min-w-[110px]">
                <div
                  className={`text-[13.5px] font-semibold leading-snug ${
                    isLightMode ? "text-neutral-900" : "text-[#f2f3f7]"
                  }`}
                >
                  {title}
                </div>
                <div
                  className={`text-[11.5px] leading-snug mt-0.5 line-clamp-2 ${
                    isLightMode ? "text-neutral-600" : "text-[#8a8fa0]"
                  }`}
                >
                  {desc}
                </div>
              </div>
              </div>

              {/* 4. Right Controls */}
              <div className="flex flex-wrap items-center justify-end gap-2 ml-auto">
                {/* Per-module 3-zone selector (Left / Center / Right) for ALL core & custom modules */}
                <div
                  role="group"
                  aria-label={tx(lang, `Zone for ${title}`, `Zona untuk ${title}`)}
                  className={`inline-flex items-center rounded-[8px] p-[2px] border shrink-0 ${
                    isLightMode
                      ? "bg-black/[0.05] border-black/[0.08]"
                      : "bg-[#111520] border-[#1e2436]"
                  }`}
                >
                  {zoneOptions.map((zone) => {
                    const active = isFullWidth
                      ? resolveModuleFullWidthZone(m, fullWidthAlign) === zone.fwZone
                      : (m.group || 2) === zone.value;
                    return (
                      <Tooltip
                        key={zone.value}
                        content={zone.tip}
                        allowFlip
                        isLightMode={isLightMode}
                        wrapperClassName="shrink-0"
                      >
                        <button
                          type="button"
                          aria-pressed={active}
                          onClick={() =>
                            isFullWidth
                              ? handleSetFullWidthZone(m.id, zone.fwZone)
                              : handleSetGroup(m.id, zone.value)
                          }
                          className={`h-[24px] px-2 rounded-[6px] text-[10.5px] font-semibold transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-1 focus-visible:outline-[#60a5fa] ${
                            active
                              ? "bg-[#2f8bff] text-white shadow-sm"
                              : isLightMode
                              ? "text-neutral-600 hover:text-neutral-900"
                              : "text-[#9aa0b0] hover:text-white"
                          }`}
                        >
                          {zone.label}
                        </button>
                      </Tooltip>
                    );
                  })}
                </div>

                {!isCore && (
                  <>
                    <div
                      className={`inline-flex items-center rounded-[8px] p-[2px] border ${
                        isLightMode
                          ? "bg-black/[0.05] border-black/[0.08]"
                          : "bg-[#111520] border-[#1e2436]"
                      }`}
                    >
                      <Tooltip
                        content={tx(
                          lang,
                          "Show icon only in taskbar",
                          "Tampilkan hanya ikon di taskbar"
                        )}
                        allowFlip
                        isLightMode={isLightMode}
                        wrapperClassName="shrink-0"
                      >
                        <button
                          type="button"
                          onClick={() => handleSetViewMode(m.id, "compact")}
                          className={`h-[26px] px-2 rounded-[6px] text-[11px] font-semibold transition-all cursor-pointer ${
                            (m.view || "compact") === "compact"
                              ? "bg-[#2f8bff] text-white"
                              : isLightMode
                              ? "text-neutral-600 hover:text-neutral-900"
                              : "text-[#9aa0b0] hover:text-white"
                          }`}
                        >
                          {tx(lang, "Icon", "Ikon")}
                        </button>
                      </Tooltip>
                      <Tooltip
                        content={tx(
                          lang,
                          "Show full info in taskbar",
                          "Tampilkan versi panjang (info lengkap) di taskbar"
                        )}
                        allowFlip
                        isLightMode={isLightMode}
                        wrapperClassName="shrink-0"
                      >
                        <button
                          type="button"
                          onClick={() => handleSetViewMode(m.id, "full")}
                          className={`h-[26px] px-2 rounded-[6px] text-[11px] font-semibold transition-all cursor-pointer ${
                            m.view === "full"
                              ? "bg-[#2f8bff] text-white"
                              : isLightMode
                              ? "text-neutral-600 hover:text-neutral-900"
                              : "text-[#9aa0b0] hover:text-white"
                          }`}
                        >
                          {tx(lang, "Full", "Panjang")}
                        </button>
                      </Tooltip>
                    </div>

                    <Tooltip
                      content={tx(
                        lang,
                        "Remove module from taskbar",
                        "Hapus modul dari taskbar"
                      )}
                      allowFlip
                      isLightMode={isLightMode}
                      wrapperClassName="shrink-0"
                    >
                      <button
                        type="button"
                        onClick={() => handleRemoveModule(m.id)}
                        aria-label={`${tx(lang, "Remove", "Hapus")} ${title}`}
                        className={`w-[32px] h-[32px] rounded-[8px] flex items-center justify-center transition-colors cursor-pointer ${
                          isLightMode
                            ? "bg-black/[0.05] text-neutral-500 hover:text-rose-600 hover:bg-rose-500/15"
                            : "bg-[#141926] text-[#9aa0b0] hover:text-rose-400 hover:bg-rose-500/15"
                        }`}
                      >
                        <X size={14} />
                      </button>
                    </Tooltip>
                  </>
                )}

                {/* Toggle Switch */}
                <button
                  type="button"
                  role="switch"
                  aria-label={title}
                  aria-checked={m.enabled}
                  onClick={() => handleToggleModule(m.id)}
                  style={{
                    backgroundColor: m.enabled ? config.accent || "#2f8bff" : undefined,
                  }}
                  className={`relative w-[42px] h-[24px] rounded-[12px] transition-colors cursor-pointer shrink-0 border-0 p-0 ${
                    m.enabled
                      ? ""
                      : isLightMode
                      ? "bg-black/20"
                      : "bg-[#2a2f3d]"
                  }`}
                >
                  <span
                    className={`absolute top-[2px] w-[20px] h-[20px] rounded-full bg-white shadow-sm transition-transform duration-150 ${
                      m.enabled ? "left-[20px]" : "left-[2px]"
                    }`}
                  />
                </button>
              </div>
            </div>
          );
        })}

        {/* Dashed Add Module Button at Bottom (Artboard 83 & 86) */}
        <button
          type="button"
          onClick={onOpenAddModule}
          className={`mt-1 h-[44px] rounded-[12px] border border-dashed text-[13px] font-semibold flex items-center justify-center gap-2 transition-all cursor-pointer ${
            isLightMode
              ? "border-black/20 hover:border-blue-500/60 bg-transparent hover:bg-blue-500/[0.05] text-neutral-600 hover:text-neutral-900"
              : "border-[#262c3b] hover:border-[#2f8bff]/60 bg-transparent hover:bg-[#131a2b]/40 text-[#9aa0b0] hover:text-white"
          }`}
        >
          <Plus size={15} strokeWidth={2.2} />
          <span>{tx(lang, "Add module", "Tambah modul")}</span>
        </button>
      </div>
    </div>
  );
};

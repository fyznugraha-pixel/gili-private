import React, { useState, useEffect, useRef, useCallback } from "react";
import { invoke } from "@tauri-apps/api/core";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosSegmentedStorageBar, IosSegmentedStorageRing } from "./iosFancyVisuals";

interface StorageDriveInfo {
  letter: string;
  free_gb: number;
  total_gb: number;
  used_pct: number;
}

export const StorageNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const [drives, setDrives] = useState<StorageDriveInfo[]>([]);

  const loadStorage = useCallback(async () => {
    try {
      const list = await invoke<StorageDriveInfo[]>("get_storage_drives");
      if (Array.isArray(list)) setDrives(list);
    } catch {}
  }, []);

  useEffect(() => {
    loadStorage();
    const id = setInterval(loadStorage, 30000);
    return () => clearInterval(id);
  }, [loadStorage]);

  const handleToggle = () => {
    if (!isOpen) loadStorage();
    setIsOpen((v) => !v);
  };

  const primary =
    drives.find((d) => d.letter.toUpperCase().startsWith("C")) || drives[0];
  const freeLabel = primary ? `${Math.round(primary.free_gb)} GB` : "--";
  const usedPct = primary ? primary.used_pct : 0;
  const driveLetter = primary?.letter || "C:";

  return (
    <>
      <Tooltip
        content={tx(
          lang,
          `Storage ${driveLetter}: ${freeLabel} free (${usedPct}% used)`,
          `Penyimpanan ${driveLetter}: ${freeLabel} bebas (${usedPct}% terpakai)`
        )}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="penyimpanan"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={tx(
            lang,
            `Storage ${driveLetter} ${freeLabel} free`,
            `Penyimpanan ${driveLetter} bebas ${freeLabel}`
          )}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex items-center justify-center">
              <IosSegmentedStorageRing usedPct={usedPct} size={30} />
              <span className="absolute inset-0 flex items-center justify-center text-[8px] font-bold text-white tabular-nums">
                {primary ? `${Math.round(primary.free_gb)}G` : "--"}
              </span>
            </span>
          ) : (
            <span className="relative z-[1] flex flex-col justify-center gap-1.5 min-w-[106px]">
              <span className="flex items-center justify-between gap-2 leading-none">
                <span className="text-[9.5px] font-semibold text-zinc-400">
                  {driveLetter}
                </span>
                <span className="text-[10.5px] font-bold text-white tabular-nums">
                  {freeLabel} {tx(lang, "Free", "Bebas")}
                </span>
              </span>
              <IosSegmentedStorageBar usedPct={usedPct} />
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Disk Storage", "Penyimpanan Disk")}
        moduleId="penyimpanan"
        currentView={view}
        config={config}
        width={268}
      >
        <div className="flex flex-col gap-2.5">
          {drives.length === 0 ? (
            <div className="text-[11px] text-zinc-400 py-2 text-center">
              {tx(lang, "Loading disk info...", "Memuat informasi disk...")}
            </div>
          ) : (
            <div className="flex flex-col gap-2 max-h-[150px] overflow-y-auto pr-0.5">
              {drives.map((d) => (
                <div key={d.letter} className="flex flex-col gap-1">
                  <div className="flex items-center justify-between gap-2 text-[11px] min-w-0">
                    <span className="text-zinc-200 font-semibold truncate min-w-0 flex-1">
                      Drive {d.letter} ({d.used_pct}%)
                    </span>
                    <span
                      className={`font-bold tabular-nums shrink-0 ${
                        isLight ? "text-emerald-700" : "text-emerald-400"
                      }`}
                    >
                      {d.free_gb} / {d.total_gb} GB
                    </span>
                  </div>
                  <div className="w-full h-1.5 rounded-full bg-white/[0.08] overflow-hidden">
                    <div
                      className={`h-full ${
                        d.used_pct >= 90 ? "bg-rose-400" : "bg-emerald-400"
                      }`}
                      style={{ width: `${d.used_pct}%` }}
                    />
                  </div>
                </div>
              ))}
            </div>
          )}

          <div className="flex gap-1.5">
            <button
              type="button"
              onClick={() => {
                invoke("trigger_file_explorer").catch(() => {});
                setIsOpen(false);
              }}
              className={`flex-1 min-w-0 px-2 h-7 rounded-[7px] bg-white/[0.06] hover:bg-white/[0.12] text-[11px] text-zinc-200 truncate cursor-pointer ${TRIGGER_FOCUS_RING}`}
            >
              {tx(lang, "Open Explorer", "Buka Explorer")}
            </button>
            <button
              type="button"
              onClick={() => {
                invoke("launch_target", {
                  target: "ms-settings:storagesense",
                }).catch(() => {});
                setIsOpen(false);
              }}
              className={`flex-1 min-w-0 px-2 h-7 rounded-[7px] text-[11px] font-semibold truncate cursor-pointer ${TRIGGER_FOCUS_RING} ${
                isLight
                  ? "bg-emerald-600/15 hover:bg-emerald-600/25 text-emerald-700"
                  : "bg-emerald-500/20 hover:bg-emerald-500/30 text-emerald-300"
              }`}
            >
              Storage Sense
            </button>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

import React, { useRef } from "react";
import { Grid2x2, LayoutGrid, Palette, PanelBottom, SlidersHorizontal } from "lucide-react";
import { hexToRgba } from "../../../services/navbarConfigService";

export type NavbarSettingsCluster =
  | "layout"
  | "look"
  | "icons"
  | "modules"
  | "behavior";

const CLUSTER_STORAGE_KEY = "gili_navbar_settings_cluster_v1";

const VALID_CLUSTERS = new Set<NavbarSettingsCluster>([
  "layout",
  "look",
  "icons",
  "modules",
  "behavior",
]);

export function getSavedNavbarSettingsCluster(): NavbarSettingsCluster {
  try {
    const saved = localStorage.getItem(CLUSTER_STORAGE_KEY) as NavbarSettingsCluster | null;
    if (saved && VALID_CLUSTERS.has(saved)) {
      return saved;
    }
  } catch {}
  return "layout";
}

export function saveNavbarSettingsCluster(cluster: NavbarSettingsCluster): void {
  try {
    localStorage.setItem(CLUSTER_STORAGE_KEY, cluster);
  } catch {}
}

interface NavbarClusterNavProps {
  activeCluster: NavbarSettingsCluster;
  onSelectCluster: (cluster: NavbarSettingsCluster) => void;
  accentColor: string;
  enabledModulesCount: number;
  isLightMode?: boolean;
  isId?: boolean;
}

const CLUSTERS: Array<{
  id: NavbarSettingsCluster;
  labelId: string;
  labelEn: string;
  icon: React.ReactNode;
}> = [
  {
    id: "layout",
    labelId: "Tata Letak",
    labelEn: "Layout",
    icon: <PanelBottom size={13.5} />,
  },
  {
    id: "look",
    labelId: "Warna & Gaya",
    labelEn: "Look & Color",
    icon: <Palette size={13.5} />,
  },
  {
    id: "icons",
    labelId: "Ikon",
    labelEn: "Icons",
    icon: <Grid2x2 size={13.5} />,
  },
  {
    id: "modules",
    labelId: "Modul",
    labelEn: "Modules",
    icon: <LayoutGrid size={13.5} />,
  },
  {
    id: "behavior",
    labelId: "Perilaku",
    labelEn: "Behavior",
    icon: <SlidersHorizontal size={13.5} />,
  },
];

export const NavbarClusterNav: React.FC<NavbarClusterNavProps> = ({
  activeCluster,
  onSelectCluster,
  accentColor,
  enabledModulesCount,
  isLightMode = false,
  isId = true,
}) => {
  const tabRefs = useRef<Array<HTMLButtonElement | null>>([]);

  const handleKeyDown = (idx: number, e: React.KeyboardEvent<HTMLButtonElement>) => {
    let nextIdx: number | null = null;
    if (e.key === "ArrowRight") nextIdx = (idx + 1) % CLUSTERS.length;
    else if (e.key === "ArrowLeft") nextIdx = (idx - 1 + CLUSTERS.length) % CLUSTERS.length;
    else if (e.key === "Home") nextIdx = 0;
    else if (e.key === "End") nextIdx = CLUSTERS.length - 1;

    if (nextIdx === null) return;
    e.preventDefault();
    const targetCluster = CLUSTERS[nextIdx].id;
    onSelectCluster(targetCluster);
    tabRefs.current[nextIdx]?.focus();
  };

  return (
    <div
      className={`shrink-0 px-6 py-2 border-b ${
        isLightMode
          ? "bg-[#ECEEF2] border-black/[0.08]"
          : "bg-[#111319] border-white/[0.07]"
      }`}
    >
      <div
        role="tablist"
        aria-label={isId ? "Kategori pengaturan Taskbar" : "Taskbar setting categories"}
        className="flex items-center gap-1.5 overflow-x-auto no-scrollbar"
      >
        {CLUSTERS.map((cluster, idx) => {
          const isActive = activeCluster === cluster.id;
          return (
            <button
              key={cluster.id}
              ref={(el) => {
                tabRefs.current[idx] = el;
              }}
              type="button"
              role="tab"
              aria-selected={isActive}
              tabIndex={isActive ? 0 : -1}
              onClick={() => onSelectCluster(cluster.id)}
              onKeyDown={(e) => handleKeyDown(idx, e)}
              style={
                isActive
                  ? {
                      backgroundColor: hexToRgba(accentColor, isLightMode ? 0.14 : 0.18),
                      borderColor: hexToRgba(accentColor, isLightMode ? 0.48 : 0.52),
                      color: isLightMode ? "#111827" : "#ffffff",
                    }
                  : undefined
              }
              className={`inline-flex items-center gap-1.5 px-3 py-1.5 rounded-[10px] border text-[12px] whitespace-nowrap shrink-0 transition-all cursor-pointer focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[#3B82F6] ${
                isActive
                  ? "font-semibold shadow-sm"
                  : isLightMode
                  ? "bg-white/60 border-black/[0.06] text-neutral-600 hover:text-neutral-900 hover:bg-white font-medium"
                  : "bg-white/[0.03] border-white/[0.06] text-zinc-400 hover:text-white hover:bg-white/[0.07] font-medium"
              }`}
            >
              <span
                style={{ color: isActive ? accentColor : undefined }}
                className={!isActive ? "opacity-80" : undefined}
              >
                {cluster.icon}
              </span>
              <span>{isId ? cluster.labelId : cluster.labelEn}</span>
              {cluster.id === "modules" && (
                <span
                  style={
                    isActive
                      ? {
                          backgroundColor: hexToRgba(accentColor, isLightMode ? 0.2 : 0.28),
                          color: isLightMode ? "#111827" : "#ffffff",
                        }
                      : undefined
                  }
                  className={`px-1.5 py-[1px] rounded-full text-[10px] font-semibold tabular-nums leading-tight ${
                    !isActive
                      ? isLightMode
                        ? "bg-black/[0.07] text-neutral-600"
                        : "bg-white/[0.08] text-zinc-400"
                      : ""
                  }`}
                >
                  {enabledModulesCount}
                </span>
              )}
            </button>
          );
        })}
      </div>
    </div>
  );
};

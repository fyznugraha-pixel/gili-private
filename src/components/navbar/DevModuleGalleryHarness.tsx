import React, { Component, Suspense, useEffect, useMemo } from "react";
import { NAVBAR_MODULE_CATALOG } from "../../modules/registry";
import { DEFAULT_NAVBAR_CONFIG, NavbarConfig } from "../../types/navbar";
import { setLanguage } from "../../services/languageStore";
import { applyNavbarAccentCssVars } from "../../utils/navbarAccentTokens";

interface ErrorBoundaryState {
  hasError: boolean;
  message: string;
}

class ModuleSlotBoundary extends Component<
  { moduleId: string; children: React.ReactNode },
  ErrorBoundaryState
> {
  public state: ErrorBoundaryState = { hasError: false, message: "" };

  public static getDerivedStateFromError(err: Error): ErrorBoundaryState {
    return { hasError: true, message: err?.message || "Render error" };
  }

  public render() {
    if (this.state.hasError) {
      return (
        <div className="h-10 px-2.5 rounded-[12px] border border-red-500/40 bg-red-500/15 text-red-200 text-[11px] flex items-center whitespace-nowrap">
          Error: {this.props.moduleId}
        </div>
      );
    }
    return this.props.children;
  }
}

function resolveBgStyle(bg: string): React.CSSProperties {
  if (bg === "light") {
    return {
      background:
        "linear-gradient(135deg, #f8fafc 0%, #e2e8f0 50%, #f1f5f9 100%)",
      color: "#0f172a",
    };
  }
  if (bg === "busy") {
    return {
      background:
        "repeating-linear-gradient(125deg, #0ea5e9 0px, #0ea5e9 28px, #f8fafc 28px, #f8fafc 56px, #1e293b 56px, #1e293b 84px, #f59e0b 84px, #f59e0b 112px)",
      color: "#f8fafc",
    };
  }
  return {
    background: "linear-gradient(135deg, #090d16 0%, #111827 100%)",
    color: "#f4f4f5",
  };
}

export const DevModuleGalleryHarness: React.FC = () => {
  const params = useMemo(() => new URLSearchParams(window.location.search), []);
  const theme = params.get("theme") === "liquid" ? "liquid" : "solid";
  const brightness = params.get("brightness") === "light" ? "light" : "dark";
  const accentParam = params.get("accent") || "#3882F6";
  const scaleParam = Number(params.get("scale")) || 1;
  const isLightDock = brightness === "light";
  const bg = params.get("bg") || "dark";
  const lang = params.get("lang") === "en" ? "en" : "id";
  const onlyModule = params.get("module");

  useEffect(() => {
    setLanguage(lang);
    const root = document.documentElement;
    root.classList.toggle("light", isLightDock);
    root.setAttribute("data-taskbar-light", isLightDock ? "true" : "false");
    root.setAttribute("data-taskbar-theme", theme);
    applyNavbarAccentCssVars(root, accentParam, isLightDock);
    if (scaleParam > 1) {
      root.style.fontSize = `${Math.round(16 * scaleParam)}px`;
    } else {
      root.style.fontSize = "";
    }
    return () => {
      root.style.fontSize = "";
    };
  }, [lang, theme, isLightDock, accentParam, scaleParam]);

  const dockConfig: NavbarConfig = useMemo(
    () => ({
      ...DEFAULT_NAVBAR_CONFIG,
      enabled: true,
      style: isLightDock ? "followNotch" : theme,
      background: isLightDock ? "custom" : "black",
      customColor: isLightDock ? "#ffffff" : null,
      opacity: theme === "liquid" ? 65 : 100,
      blur: theme === "liquid" ? 68 : 0,
      accent: accentParam,
    }),
    [theme, isLightDock, accentParam]
  );

  const modules = useMemo(
    () =>
      onlyModule
        ? NAVBAR_MODULE_CATALOG.filter((m) => m.id === onlyModule)
        : NAVBAR_MODULE_CATALOG,
    [onlyModule]
  );

  const dockStripStyle: React.CSSProperties =
    theme === "liquid"
      ? {
          backgroundColor: isLightDock
            ? "rgba(241, 245, 249, 0.76)"
            : "rgba(18, 22, 30, 0.56)",
          backdropFilter: "blur(26px) saturate(155%)",
          WebkitBackdropFilter: "blur(26px) saturate(155%)",
          border: isLightDock
            ? "1px solid rgba(15, 23, 42, 0.14)"
            : "1px solid rgba(255, 255, 255, 0.16)",
          boxShadow: "0 10px 28px rgba(0, 0, 0, 0.32)",
        }
      : {
          backgroundColor: isLightDock ? "#f4f5f7" : "#000000",
          border: isLightDock
            ? "1px solid rgba(15, 23, 42, 0.12)"
            : "1px solid rgba(255, 255, 255, 0.1)",
          boxShadow: "0 10px 28px rgba(0, 0, 0, 0.48)",
        };

  return (
    <div
      id="dev-module-gallery-root"
      style={resolveBgStyle(bg)}
      className="min-h-screen w-full p-6 font-sans"
    >
      <div className="max-w-[1440px] mx-auto grid grid-cols-1 md:grid-cols-2 gap-4">
        {modules.map((mod, idx) => {
          const Comp = mod.component;
          const modNum = idx + 1;
          return (
            <div
              key={mod.id}
              data-module-card={mod.id}
              data-module-index={modNum}
              className="rounded-2xl p-3 flex flex-col gap-2"
              style={{
                backgroundColor:
                  bg === "light" ? "rgba(15, 23, 42, 0.06)" : "rgba(255, 255, 255, 0.04)",
                border:
                  bg === "light"
                    ? "1px solid rgba(15, 23, 42, 0.1)"
                    : "1px solid rgba(255, 255, 255, 0.08)",
              }}
            >
              <div className="flex items-center justify-between text-[11px] font-medium opacity-80 px-1">
                <span>
                  #{modNum} {mod.name} ({mod.id})
                </span>
                <span>{mod.category}</span>
              </div>

              <div
                data-dock-strip={mod.id}
                data-taskbar-theme={theme}
                data-taskbar-light={isLightDock ? "true" : "false"}
                style={dockStripStyle}
                className="min-h-[54px] px-3 py-1.5 rounded-[16px] text-[var(--mod-text,#ffffff)] flex items-center gap-3 w-fit max-w-full overflow-visible"
              >
                <ModuleSlotBoundary moduleId={mod.id}>
                  <Suspense
                    fallback={
                      <span className="text-[11px] text-white/50">Memuat...</span>
                    }
                  >
                    {Comp ? (
                      <>
                        <div
                          data-slot-variant="compact"
                          data-module-id={mod.id}
                          className="inline-flex items-center shrink-0"
                        >
                          <Comp
                            view="compact"
                            config={dockConfig}
                            isHidden={false}
                            isPreview={false}
                          />
                        </div>
                        <div className="w-[1px] h-6 bg-white/10 shrink-0" />
                        <div
                          data-slot-variant="full"
                          data-module-id={mod.id}
                          className="inline-flex items-center shrink-0"
                        >
                          <Comp
                            view="full"
                            config={dockConfig}
                            isHidden={false}
                            isPreview={false}
                          />
                        </div>
                      </>
                    ) : (
                      <span className="text-[11px] text-amber-300">
                        Komponen tidak terdaftar
                      </span>
                    )}
                  </Suspense>
                </ModuleSlotBoundary>
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
};

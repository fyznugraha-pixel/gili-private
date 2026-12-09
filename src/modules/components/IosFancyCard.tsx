import React, { useEffect, useRef } from "react";
import { IOS_FANCY_THEMES, IosFancyModuleKey } from "./iosFancyTheme";
import { isUniformModuleSurface, useNavbarModuleAppearance } from "./navbarModuleThemeContext";
import { useStandaloneModuleFlyout } from "./moduleFlyoutHostContext";

export interface IosFancyBottomProgress {
  pct: number;
  color: string;
  trackColor?: string;
}

export interface IosFancyTriggerProps
  extends React.HTMLAttributes<HTMLElement> {
  moduleId: IosFancyModuleKey;
  variant: "compact" | "pill";
  isVertical?: boolean;
  active?: boolean;
  backdrop?: React.ReactNode;
  bottomProgress?: IosFancyBottomProgress;
  backgroundOverride?: string;
  borderOverride?: string;
  lightSurfaceOverride?: boolean;
  asDiv?: boolean;
  disabled?: boolean;
  type?: "button" | "submit" | "reset";
}

export const IosFancyTrigger = React.forwardRef<
  HTMLElement,
  IosFancyTriggerProps
>(
  (
    {
      moduleId,
      variant,
      isVertical = false,
      active = false,
      backdrop,
      bottomProgress,
      backgroundOverride,
      borderOverride,
      lightSurfaceOverride,
      asDiv = false,
      className = "",
      style,
      children,
      type = "button",
      ...rest
    },
    ref
  ) => {
    const standaloneHost = useStandaloneModuleFlyout();
    const autoOpenedRef = useRef(false);
    useEffect(() => {
      if (!standaloneHost.standalone || autoOpenedRef.current) return;
      autoOpenedRef.current = true;
      if (!active && typeof rest.onClick === "function") {
        rest.onClick({
          stopPropagation: () => {},
          preventDefault: () => {},
        } as unknown as React.MouseEvent<HTMLElement>);
      }
    }, [standaloneHost.standalone, active, rest.onClick]);

    const theme = IOS_FANCY_THEMES[moduleId];
    const appearance = useNavbarModuleAppearance();
    if (standaloneHost.standalone) {
      return null;
    }
    const followTaskbar = isUniformModuleSurface(appearance);
    const isLightSurface = followTaskbar
      ? appearance.isLightSurface
      : lightSurfaceOverride ?? Boolean(theme.lightSurface);
    const sizeCls =
      variant === "compact"
        ? `gili-mod-compact ${isVertical ? "gili-mod-vertical" : ""} justify-center p-0`
        : "gili-mod-pill";
    const surfaceCls = isLightSurface
      ? followTaskbar
        ? "gili-ios-card-light gili-ios-card-follow gili-ios-card-follow-light"
        : "gili-ios-card-light"
      : followTaskbar
      ? "navbar-preview-dark gili-ios-card-follow gili-ios-card-follow-dark"
      : "navbar-preview-dark";
    const activeCls = active ? "gili-ios-card-active" : "";

    const mergedStyle: React.CSSProperties =
      followTaskbar && appearance.frameSurface
        ? {
            background: appearance.frameSurface.background,
            borderColor: appearance.frameSurface.borderColor,
            boxShadow: appearance.frameSurface.boxShadow,
            ...(appearance.frameSurface.backdropFilter
              ? {
                  backdropFilter: appearance.frameSurface.backdropFilter,
                  WebkitBackdropFilter: appearance.frameSurface.backdropFilter,
                }
              : {}),
            ...style,
          }
        : {
            background: backgroundOverride ?? theme.background,
            borderColor: borderOverride ?? theme.borderColor,
            ...style,
          };

    const sharedClassName = [
      "gili-ios-card relative rounded-[8px] overflow-hidden shrink-0 select-none transition-all duration-200 cursor-pointer flex items-center",
      sizeCls,
      surfaceCls,
      activeCls,
      className,
    ]
      .filter(Boolean)
      .join(" ");

    const content = (
      <>
        {backdrop ? (
          <span
            aria-hidden="true"
            className="absolute inset-0 pointer-events-none overflow-hidden"
          >
            {backdrop}
          </span>
        ) : null}
        {children}
        {bottomProgress ? (
          <span
            aria-hidden="true"
            className="absolute bottom-0 left-0 right-0 h-[2.5px] pointer-events-none"
            style={{
              background:
                bottomProgress.trackColor ?? "rgba(255, 255, 255, 0.14)",
            }}
          >
            <span
              className="block h-full transition-all duration-300"
              style={{
                width: `${Math.max(0, Math.min(100, bottomProgress.pct))}%`,
                background: bottomProgress.color,
              }}
            />
          </span>
        ) : null}
      </>
    );

    if (asDiv) {
      return (
        <div
          ref={ref as React.Ref<HTMLDivElement>}
          role="group"
          className={sharedClassName}
          style={mergedStyle}
          {...(rest as React.HTMLAttributes<HTMLDivElement>)}
        >
          {content}
        </div>
      );
    }

    return (
      <button
        ref={ref as React.Ref<HTMLButtonElement>}
        type={type}
        className={sharedClassName}
        style={mergedStyle}
        {...(rest as React.ButtonHTMLAttributes<HTMLButtonElement>)}
      >
        {content}
      </button>
    );
  }
);

IosFancyTrigger.displayName = "IosFancyTrigger";

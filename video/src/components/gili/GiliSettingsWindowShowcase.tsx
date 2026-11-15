import React, { useRef } from "react";
import { SettingsWindowApp } from "../../../../src/components/settingsWindow/SettingsWindowApp";
import type { SettingsWindowSection } from "../../../../src/components/settingsWindow/SettingsSidebar";
import {
  clickButtonMatching,
  normalizeButtonLabel,
  scrollContainerTo,
  setRangeSliderValue,
  setReactInputValue,
  useGiliDomInteraction,
} from "../../shims/remotionInteractionDriver";
import { useGiliDelayRender } from "./GiliNativeHost";

export interface GiliSettingsInteractionProps {
  activeSection: Extract<
    SettingsWindowSection,
    "appearance" | "tabs" | "idle" | "general" | "shortcuts" | "navbar"
  >;
  scrollTop?: number;
  shapeMode?: "notch" | "island";
  surfacePreset?: "solid" | "liquid_glass";
  liquidBlurPx?: number;
  toggledTabSwitchOffIndex?: number;
  customGreetingName?: string;
  scale?: number;
  width?: number;
  height?: number;
}

const SECTION_LABEL_MATCHERS: Record<
  GiliSettingsInteractionProps["activeSection"],
  string
> = {
  appearance: "Tampilan & Gaya",
  tabs: "Tab & Navigasi",
  idle: "Layar Diam (Idle)",
  general: "Umum & Perilaku",
  shortcuts: "Pintasan Keyboard",
  navbar: "Taskbar",
};

function ensureShapeSelection(
  root: HTMLElement,
  targetShape: "notch" | "island",
): boolean {
  const targetLabel = targetShape === "island" ? "Melayang" : "Menempel";
  const radios = root.querySelectorAll<HTMLElement>('[role="radio"]');
  for (const radio of radios) {
    const text = (radio.textContent ?? "").trim();
    if (text.includes(targetLabel)) {
      if (radio.getAttribute("aria-checked") === "true") {
        return false;
      }
      radio.click();
      return true;
    }
  }
  return false;
}

export const GiliSettingsWindowShowcase: React.FC<GiliSettingsInteractionProps> = ({
  activeSection,
  scrollTop = 0,
  shapeMode,
  surfacePreset,
  liquidBlurPx,
  toggledTabSwitchOffIndex,
  customGreetingName,
  scale = 1,
  width = 820,
  height = 510,
}) => {
  useGiliDelayRender("SettingsWindow-Showcase", 70);
  const rootRef = useRef<HTMLDivElement>(null);

  const depsKey = [
    activeSection,
    Math.round(scrollTop),
    shapeMode ?? "",
    surfacePreset ?? "",
    liquidBlurPx ?? "",
    toggledTabSwitchOffIndex ?? "",
    customGreetingName ?? "",
  ].join("|");

  useGiliDomInteraction("settings-window", depsKey, () => {
    const root = rootRef.current;
    if (!root) return false;

    const sectionLabel = SECTION_LABEL_MATCHERS[activeSection];
    const sidebarButtons = root.querySelectorAll<HTMLButtonElement>("aside button, nav button, button");
    let activeMatches = false;
    for (const btn of sidebarButtons) {
      const label = normalizeButtonLabel(btn);
      if (!label.includes(sectionLabel)) continue;
      const hasActiveClass =
        btn.getAttribute("aria-current") === "page" ||
        btn.className.includes("bg-[#0a84ff]");
      if (!hasActiveClass) {
        btn.click();
        return false;
      }
      const nav = btn.closest("nav");
      if (nav) {
        const navRect = nav.getBoundingClientRect();
        const btnRect = btn.getBoundingClientRect();
        if (btnRect.bottom > navRect.bottom - 8 || btnRect.top < navRect.top + 8) {
          nav.scrollTop += btnRect.top + btnRect.height / 2 - (navRect.top + navRect.height / 2);
        }
      }
      activeMatches = true;
      break;
    }
    if (!activeMatches) {
      return false;
    }

    if (activeSection === "navbar") {
      const text = root.textContent ?? "";
      if (/memuat konfigurasi/i.test(text) || !text.includes("Bentuk")) {
        return false;
      }
    }

    const scroller = root.querySelector<HTMLElement>(".settings-scroll");
    if (!scroller) {
      return false;
    }

    if (activeSection === "appearance") {
      if (shapeMode && ensureShapeSelection(root, shapeMode)) {
        return false;
      }
      if (surfacePreset) {
        const presetLabel = surfacePreset === "liquid_glass" ? "Liquid Glass" : "Solid";
        const clickedPreset = clickButtonMatching(root, (btn) => {
          const text = normalizeButtonLabel(btn);
          const isSelected = btn.className.includes("font-semibold");
          return text === presetLabel && !isSelected;
        });
        if (clickedPreset) return false;
      }
      if (liquidBlurPx !== undefined) {
        const blurSlider = root.querySelector<HTMLInputElement>(
          'input[type="range"][max="100"]',
        );
        if (blurSlider && setRangeSliderValue(blurSlider, Math.round(liquidBlurPx))) {
          return false;
        }
      }
    }

    if (activeSection === "tabs" && toggledTabSwitchOffIndex !== undefined) {
      const switches = root.querySelectorAll<HTMLButtonElement>('button[role="switch"]');
      const targetSwitch = switches[toggledTabSwitchOffIndex];
      if (targetSwitch && targetSwitch.getAttribute("aria-checked") === "true") {
        targetSwitch.click();
        return false;
      }
    }

    if (activeSection === "general" && customGreetingName !== undefined) {
      const greetingInput = root.querySelector<HTMLInputElement>("input.greeting-name-input");
      if (greetingInput && setReactInputValue(greetingInput, customGreetingName)) {
        return false;
      }
    }

    if (scrollContainerTo(scroller, scrollTop)) {
      return false;
    }

    return true;
  });

  return (
    <div
      style={{
        width: Math.round(width * scale),
        height: Math.round(height * scale),
        position: "relative",
        flexShrink: 0,
      }}
    >
      <div
        ref={rootRef}
        className="gili-settings-embedded overflow-hidden rounded-[14px] border border-white/[0.14] shadow-[0_24px_70px_rgba(0,0,0,0.65)] bg-[#0c0c10]"
        style={{
          width,
          height,
          transform: `scale(${scale})`,
          transformOrigin: "top left",
        }}
      >
        <SettingsWindowApp />
      </div>
    </div>
  );
};

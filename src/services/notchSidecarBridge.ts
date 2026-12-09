import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";

export type NotchRendererMode = "webview" | "cpp";

export interface NotchBridgeConfigSnapshot {
  position: string;
  shape: "notch" | "island";
  idleStyle: string;
  themeMode: "dark" | "light" | "auto";
  surfaceMode: "solid" | "glass" | "clear";
  animSpeed: "smooth" | "normal" | "bouncy";
  idleSize: "compact" | "default" | "large";
  tabSize: "compact" | "default" | "large";
  fontSize: "small" | "default" | "large";
  earsEnabled: boolean;
  islandTopOffset: number;
  opacity: number;
  blur: number;
  customColorEnabled: boolean;
  customColor: string;
  customTextColorEnabled: boolean;
  customTextColor: string;
  leftSlot: string;
  centerSlot: string;
  rightSlot: string;
  autoCompact: boolean;
  autoCompactMaximized: boolean;
  soundFx: boolean;
  language: string;
}

export interface NotchBridgeDataSnapshot {
  weather?: {
    temp: string;
    code?: number;
    locationName?: string;
  };
  prayer?: {
    locationName?: string;
    hijriDate?: string;
    timings?: Record<string, string>;
  };
}

export interface NotchSidecarBridgeCallbacks {
  onModeChange?: (mode: NotchRendererMode) => void;
  onOpenAiChatHybrid?: (prompt?: string) => void;
  onConfigSyncedFromNative?: (cfg: Record<string, unknown>) => void;
}

export async function getNotchRendererMode(): Promise<NotchRendererMode> {
  try {
    const mode = await invoke<string>("get_notch_renderer_mode");
    return mode === "cpp" ? "cpp" : "webview";
  } catch {
    return "webview";
  }
}

export async function pushNotchSidecarConfig(
  config: NotchBridgeConfigSnapshot
): Promise<void> {
  try {
    await invoke("push_notch_sidecar_config", { config });
  } catch {}
}

export async function pushNotchSidecarData(
  data: NotchBridgeDataSnapshot
): Promise<void> {
  try {
    await invoke("push_notch_sidecar_data", { data });
  } catch {}
}

function mirrorNativeConfigToLocalStorage(cfg: Record<string, unknown>): void {
  try {
    if (typeof cfg.position === "string") {
      localStorage.setItem("island_position", cfg.position);
    }
    if (cfg.shape === "notch" || cfg.shape === "island") {
      localStorage.setItem("island_notch_shape", cfg.shape);
    }
    if (
      cfg.themeMode === "dark" ||
      cfg.themeMode === "light" ||
      cfg.themeMode === "auto"
    ) {
      localStorage.setItem("island_theme", cfg.themeMode);
    }
    if (typeof cfg.opacity === "number") {
      localStorage.setItem("island_opacity", String(cfg.opacity));
    }
    if (typeof cfg.blur === "number") {
      localStorage.setItem("island_blur", String(cfg.blur));
    }
    if (typeof cfg.islandTopOffset === "number") {
      localStorage.setItem("island_top_offset", String(cfg.islandTopOffset));
    }
    if (typeof cfg.customColorEnabled === "boolean") {
      localStorage.setItem(
        "island_idle_color_enabled",
        String(cfg.customColorEnabled)
      );
    }
    if (typeof cfg.customColor === "string") {
      localStorage.setItem("island_idle_color", cfg.customColor);
    }
    if (typeof cfg.customTextColorEnabled === "boolean") {
      localStorage.setItem(
        "island_idle_text_color_enabled",
        String(cfg.customTextColorEnabled)
      );
    }
    if (typeof cfg.customTextColor === "string") {
      localStorage.setItem("island_idle_text_color", cfg.customTextColor);
    }
  } catch {}
}

export function startNotchSidecarBridge(
  callbacks: NotchSidecarBridgeCallbacks
): () => void {
  if (typeof window === "undefined") {
    return () => {};
  }

  let disposed = false;
  const unlisteners: Array<() => void> = [];

  getNotchRendererMode().then((mode) => {
    if (!disposed) {
      callbacks.onModeChange?.(mode);
    }
  });

  listen<string>("notch-renderer-mode-changed", (event) => {
    if (disposed) return;
    const next: NotchRendererMode = event.payload === "cpp" ? "cpp" : "webview";
    callbacks.onModeChange?.(next);
  })
    .then((unlisten) => {
      if (disposed) unlisten();
      else unlisteners.push(unlisten);
    })
    .catch(() => {});

  listen<{
    action?: string;
    section?: string;
    payload?: unknown;
    prompt?: string;
  }>("notch-sidecar-action", (event) => {
    if (disposed) return;
    const msg = event.payload;
    if (!msg || typeof msg !== "object") return;

    if (msg.action === "open_ai_chat_hybrid") {
      callbacks.onOpenAiChatHybrid?.(msg.prompt);
      return;
    }

    if (msg.action === "sync_store_section" && msg.section) {
      if (
        msg.section === "notch_config" &&
        msg.payload &&
        typeof msg.payload === "object"
      ) {
        const cfg = msg.payload as Record<string, unknown>;
        mirrorNativeConfigToLocalStorage(cfg);
        callbacks.onConfigSyncedFromNative?.(cfg);
      } else if (msg.section === "todos" && Array.isArray(msg.payload)) {
        try {
          localStorage.setItem("island_todo_list", JSON.stringify(msg.payload));
        } catch {}
      } else if (msg.section === "clipboard" && Array.isArray(msg.payload)) {
        try {
          localStorage.setItem(
            "island_clipboard_history",
            JSON.stringify(msg.payload)
          );
        } catch {}
      }
    }
  })
    .then((unlisten) => {
      if (disposed) unlisten();
      else unlisteners.push(unlisten);
    })
    .catch(() => {});

  return () => {
    disposed = true;
    for (const un of unlisteners) {
      try {
        un();
      } catch {}
    }
    unlisteners.length = 0;
  };
}

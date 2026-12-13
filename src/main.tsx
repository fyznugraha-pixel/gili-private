import { Component, ErrorInfo, ReactNode, Suspense, lazy } from "react";
import ReactDOM from "react-dom/client";
import { getCurrentWindow } from "@tauri-apps/api/window";
import "@fontsource/inter/latin-400.css";
import "@fontsource/inter/latin-500.css";
import "@fontsource/inter/latin-600.css";
import "@fontsource/inter/latin-700.css";
import "./App.css";
import "./index.css";
import { getLanguage } from "./services/languageStore";
import { initStandbyDeepEcoGuard } from "./utils/standbyDeepEcoGuard";
import { runLegacyLocalStorageMigration } from "./services/legacyLocalStorageMigrator";

const isLegacyMigratorWindow =
  typeof window !== "undefined" &&
  ((window as any).__IS_LEGACY_MIGRATOR__ === true ||
    (window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label === "legacy_migrator" ||
    window.location.search.includes("window=legacy_migrator"));

const settingsWindowModulePromise =
  typeof window !== "undefined" &&
  ((window as any).__IS_SETTINGS_WINDOW__ === true ||
    (window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label === "settings" ||
    window.location.search.includes("window=settings"))
    ? import("./components/settingsWindow/SettingsWindowApp")
    : null;

const App = lazy(() => import("./App"));
const SettingsWindowApp = lazy(() =>
  (settingsWindowModulePromise ?? import("./components/settingsWindow/SettingsWindowApp")).then((m) => ({
    default: m.SettingsWindowApp,
  }))
);
const MiniPlayerApp = lazy(() =>
  import("./components/miniplayer/MiniPlayerApp").then((m) => ({
    default: m.MiniPlayerApp,
  }))
);
const LyricsShareWindowApp = lazy(() =>
  import("./components/lyricsShare/LyricsShareWindowApp").then((m) => ({
    default: m.LyricsShareWindowApp,
  }))
);
const StandbyApp = lazy(() =>
  import("./components/standby/StandbyApp").then((m) => ({
    default: m.StandbyApp,
  }))
);
const AiChatWindowApp = lazy(() =>
  import("./components/ui/aichat/AiChatWindowApp").then((m) => ({
    default: m.AiChatWindowApp,
  }))
);

const isRemovedLegacyTaskbarWindow = (() => {
  if (typeof window === "undefined") return false;
  const winLabel = String(
    (window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label || ""
  );
  if (
    (window as any).__IS_NAVBAR_WINDOW__ === true ||
    (window as any).__IS_SECONDARY_NAVBAR_WINDOW__ === true ||
    (window as any).__IS_TASKBAR_FLYOUT_WINDOW__ === true ||
    winLabel === "navbar" ||
    winLabel.startsWith("navbar_secondary_") ||
    winLabel === "taskbar_flyout"
  ) {
    return true;
  }
  try {
    const lbl = getCurrentWindow().label;
    if (lbl === "navbar" || lbl.startsWith("navbar_secondary_") || lbl === "taskbar_flyout") {
      return true;
    }
  } catch {}
  const q = new URLSearchParams(window.location.search).get("window");
  return q === "navbar" || q === "flyout";
})();

const isSettingsWindow = (() => {
  if (typeof window === "undefined") return false;
  let result = false;
  if ((window as any).__IS_SETTINGS_WINDOW__ === true) {
    result = true;
  } else if ((window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label === "settings") {
    result = true;
  } else {
    try {
      if (getCurrentWindow().label === "settings") {
        result = true;
      }
    } catch {}
    if (!result) {
      result =
        new URLSearchParams(window.location.search).get("window") === "settings" ||
        window.location.search.includes("window=settings") ||
        window.location.href.includes("window=settings");
    }
  }

  if (result) {
    document.documentElement.classList.add("settings-window");
    if (document.body) {
      document.body.classList.add("settings-window");
    } else {
      document.addEventListener("DOMContentLoaded", () => {
        document.body.classList.add("settings-window");
      });
    }
  }
  return result;
})();

const isSecondaryWindow = (() => {
  if (typeof window === "undefined") return false;
  if ((window as any).__IS_SECONDARY_NOTCH_WINDOW__ === true) {
    return true;
  }
  try {
    if (getCurrentWindow().label.startsWith("notch_secondary_")) {
      return true;
    }
  } catch {}
  const params = new URLSearchParams(window.location.search);
  return (
    params.get("window") === "secondary" ||
    window.location.search.includes("window=secondary") ||
    window.location.href.includes("window=secondary")
  );
})();

const isMiniPlayerWindow = (() => {
  if (typeof window === "undefined") return false;
  if ((window as any).__IS_MINIPLAYER_WINDOW__ === true) {
    return true;
  }
  try {
    if (getCurrentWindow().label === "miniplayer") {
      return true;
    }
  } catch {}
  const params = new URLSearchParams(window.location.search);
  return (
    params.get("window") === "miniplayer" ||
    window.location.search.includes("window=miniplayer") ||
    window.location.href.includes("window=miniplayer")
  );
})();

const isLyricsShareWindow = (() => {
  if (typeof window === "undefined") return false;
  let result = false;
  if ((window as any).__IS_LYRICS_SHARE_WINDOW__ === true) {
    result = true;
  } else if (
    (window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label === "lyrics_share"
  ) {
    result = true;
  } else {
    try {
      if (getCurrentWindow().label === "lyrics_share") {
        result = true;
      }
    } catch {}
    if (!result) {
      result =
        new URLSearchParams(window.location.search).get("window") === "lyrics_share" ||
        window.location.search.includes("window=lyrics_share") ||
        window.location.href.includes("window=lyrics_share");
    }
  }
  if (result) {
    document.documentElement.classList.add("lyrics-share-window");
    if (document.body) {
      document.body.classList.add("lyrics-share-window");
    } else {
      document.addEventListener("DOMContentLoaded", () => {
        document.body.classList.add("lyrics-share-window");
      });
    }
  }
  return result;
})();

const isStandbyWindow = (() => {
  if (typeof window === "undefined") return false;
  let result = false;
  if ((window as any).__IS_STANDBY_WINDOW__ === true) {
    result = true;
  } else if ((window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label === "standby") {
    result = true;
  } else {
    try {
      if (getCurrentWindow().label === "standby") {
        result = true;
      }
    } catch {}
    if (!result) {
      result =
        new URLSearchParams(window.location.search).get("window") === "standby" ||
        window.location.search.includes("window=standby") ||
        window.location.href.includes("window=standby");
    }
  }
  if (result) {
    document.documentElement.classList.add("standby-window");
    if (document.body) {
      document.body.classList.add("standby-window");
    } else {
      document.addEventListener("DOMContentLoaded", () => {
        document.body.classList.add("standby-window");
      });
    }
  }
  return result;
})();

const isAiChatWindow = (() => {
  if (typeof window === "undefined") return false;
  if ((window as any).__IS_AI_CHAT_WINDOW__ === true) return true;
  if ((window as any).__TAURI_INTERNALS__?.metadata?.currentWindow?.label === "ai_chat") return true;
  try {
    if (getCurrentWindow().label === "ai_chat") return true;
  } catch {}
  const params = new URLSearchParams(window.location.search);
  return (
    params.get("window") === "ai_chat" ||
    window.location.search.includes("window=ai_chat") ||
    window.location.href.includes("window=ai_chat")
  );
})();

if (isLegacyMigratorWindow) {
  runLegacyLocalStorageMigration();
} else {
  if (!isStandbyWindow) {
    initStandbyDeepEcoGuard();
  }
}

interface Props {
  children: ReactNode;
}

interface State {
  hasError: boolean;
  error?: Error;
}

class RootErrorBoundary extends Component<Props, State> {
  public state: State = { hasError: false };

  public static getDerivedStateFromError(error: Error): State {
    return { hasError: true, error };
  }

  public componentDidCatch(error: Error, errorInfo: ErrorInfo) {
    console.error("Uncaught error in Gili:", error, errorInfo);
  }

  public render() {
    if (this.state.hasError) {
      return (
        <div
          onClick={() => this.setState({ hasError: false })}
          className="fixed top-0 left-1/2 -translate-x-1/2 bg-black/90 text-white/80 text-[11px] px-3 py-1 rounded-b-lg border border-red-500/30 cursor-pointer shadow-lg select-none"
          title={getLanguage() === "id" ? "Klik untuk memulihkan" : "Click to recover"}
        >
          {getLanguage() === "id" ? "Notch Error (klik untuk memulihkan)" : "Notch Error (click to recover)"}
        </div>
      );
    }
    return this.props.children;
  }
}

if (!isLegacyMigratorWindow) {
  ReactDOM.createRoot(document.getElementById("root") as HTMLElement).render(
    <RootErrorBoundary>
      <Suspense fallback={null}>
        {isRemovedLegacyTaskbarWindow ? null : isSettingsWindow ? (
          <SettingsWindowApp />
        ) : isMiniPlayerWindow ? (
          <MiniPlayerApp />
        ) : isLyricsShareWindow ? (
          <LyricsShareWindowApp />
        ) : isStandbyWindow ? (
          <StandbyApp />
        ) : isAiChatWindow ? (
          <AiChatWindowApp />
        ) : (
          <App isSecondaryWindow={isSecondaryWindow} />
        )}
      </Suspense>
    </RootErrorBoundary>
  );
}

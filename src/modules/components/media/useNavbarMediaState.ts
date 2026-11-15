import { useState, useEffect } from "react";
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { MediaPayload } from "../../../types";

const MEDIA_STORAGE_KEY = "gili_live_media_v1";

export function formatMediaTime(seconds?: number): string {
  if (typeof seconds !== "number" || isNaN(seconds) || seconds < 0) {
    return "0:00";
  }
  const m = Math.floor(seconds / 60);
  const s = Math.floor(seconds % 60);
  return `${m}:${s.toString().padStart(2, "0")}`;
}

export function useNavbarMediaState() {
  const [media, setMedia] = useState<MediaPayload | null>(() => {
    try {
      const raw = localStorage.getItem(MEDIA_STORAGE_KEY);
      if (raw) {
        const parsed = JSON.parse(raw);
        if (parsed?.title) return { ...parsed, is_playing: false };
      }
    } catch {}
    return null;
  });

  const [progress, setProgress] = useState<{ position: number; duration: number }>({
    position: 0,
    duration: 0,
  });

  useEffect(() => {
    invoke<MediaPayload | null>("get_current_media_state")
      .then((initial) => {
        if (!initial) {
          setMedia((prev) => (prev ? { ...prev, is_playing: false } : null));
          return;
        }
        setMedia(initial);
        if (
          typeof initial.position === "number" &&
          typeof initial.duration === "number"
        ) {
          setProgress({ position: initial.position, duration: initial.duration });
        }
      })
      .catch(() => {});

    const unlistenMedia = listen<MediaPayload>("media-update", (ev) => {
      if (ev.payload?.title || ev.payload?.artist) {
        setMedia(ev.payload);
        if (
          ev.payload.position !== undefined &&
          ev.payload.duration !== undefined
        ) {
          setProgress({
            position: ev.payload.position,
            duration: ev.payload.duration,
          });
        }
        try {
          localStorage.setItem(MEDIA_STORAGE_KEY, JSON.stringify(ev.payload));
        } catch {}
      } else if (ev.payload && !ev.payload.is_playing) {
        setMedia((prev) => (prev ? { ...prev, is_playing: false } : null));
      }
    });

    const unlistenProgress = listen<{ position: number; duration: number }>(
      "media-progress",
      (ev) => {
        if (typeof ev.payload?.position === "number") {
          setProgress({
            position: ev.payload.position,
            duration: ev.payload.duration || 0,
          });
        }
      }
    );

    return () => {
      unlistenMedia.then((fn) => fn());
      unlistenProgress.then((fn) => fn());
    };
  }, []);

  const triggerAction = async (
    action: "toggle" | "next" | "prev",
    e?: React.MouseEvent
  ) => {
    e?.stopPropagation();
    const prevPlaying = media?.is_playing;
    if (action === "toggle" && media) {
      setMedia((m) => (m ? { ...m, is_playing: !prevPlaying } : null));
    }
    try {
      await invoke("smtc_action", { action });
    } catch {
      if (action === "toggle" && prevPlaying !== undefined) {
        setMedia((m) => (m ? { ...m, is_playing: prevPlaying } : null));
      }
    }
  };

  const handleSeek = async (e: React.ChangeEvent<HTMLInputElement>) => {
    const newPos = parseFloat(e.target.value);
    setProgress((p) => ({ ...p, position: newPos }));
    try {
      await invoke("smtc_seek", { positionSec: newPos });
    } catch {}
  };

  const openNotchMedia = (e?: React.MouseEvent, onAfter?: () => void) => {
    e?.stopPropagation();
    invoke("trigger_notch_action", { action: "open_tab:media_expanded" }).catch(
      () => {}
    );
    onAfter?.();
  };

  return {
    media,
    progress,
    triggerAction,
    handleSeek,
    openNotchMedia,
  };
}

import React from "react";
import { Bell, BellOff, Gamepad2, BedDouble } from "lucide-react";
import {
  DEFAULT_NAVBAR_CONFIG,
  DEFAULT_NAVBAR_MODULES,
  NavbarConfig,
  NavbarModuleConfig,
} from "../../../src/types/navbar";
import type { MediaPayload, LyricsPayload } from "../../../src/services/mediaLyricsStore";
import type { ShelfSessionInfo } from "../../../src/types/shelfTransfer";
import type { LyricsData } from "../../../src/services/lyrics/types";
import type { StashedFile } from "../../../src/components/ui/DropShelfPanel";
import type { TodoItem } from "../../../src/services/todoUtils";
import type { WaterData } from "../../../src/services/waterService";
import type { FocusModeOption } from "../../../src/components/ui/ControlCenterPanel";
import { AI_MODELS } from "../../../src/services/aiChatService";
import {
  DEMO_AI_CHAT_MESSAGES,
  DEMO_CLIPBOARD_ITEMS,
  DEMO_MINI_NOTES,
  DEMO_POMODORO_SETTINGS,
  DEMO_POMODORO_STATS,
  DEMO_PRAYER_SCHEDULE,
} from "./giliProductivityFixtures";
import { MOCK_MEDIA_STATE, NEUTRAL_PINNED_APPS } from "./tauriMockData";

export * from "./giliProductivityFixtures";

export const DEMO_FIXED_DATE = new Date(2026, 10, 15, 19, 30, 0);
export const DEMO_FIXED_TIMESTAMP = DEMO_FIXED_DATE.getTime();

export const DEMO_BATTERY = {
  is_charging: false,
  percent: 92,
};

export const DEMO_WEATHER = {
  temp: "27",
  code: 2,
  locationName: "Jakarta",
};

export const DEMO_MEDIA_PAYLOAD: MediaPayload = {
  title: MOCK_MEDIA_STATE.title,
  artist: MOCK_MEDIA_STATE.artist,
  album: "Gili Ambient Sessions",
  is_playing: true,
  thumbnail: MOCK_MEDIA_STATE.album_art,
  playback_type: 1,
  position: 42,
  duration: 185,
  is_browser: false,
  app_id: "Pemutar Audio",
  can_seek: true,
};

export const DEMO_LYRICS_DATA: LyricsData = {
  synced: true,
  provider: "lrclib",
  providerName: "Studio Lyrics",
  lines: [
    { time: 18, text: "Lampu kota redup di balik jendela" },
    { time: 30, text: "Layar menyala tanpa terasa ramai" },
    { time: 40, text: "Satu sentuhan di tepi atas layar" },
    { time: 52, text: "Semua kontrol rapi dalam sekejap" },
    { time: 65, text: "Musik mengalun pelan menemani kerja" },
  ],
};

export const DEMO_STASHED_FILES: StashedFile[] = [
  {
    id: "shelf-1",
    name: "Brief_Desain.pdf",
    path: "C:\\Studio\\Brief_Desain.pdf",
    ext: "pdf",
    sizeFormatted: "2.4 MB",
    addedAt: DEMO_FIXED_TIMESTAMP - 420_000,
    source: "local",
  },
  {
    id: "shelf-2",
    name: "Rencana_Produk.md",
    path: "C:\\Studio\\Rencana_Produk.md",
    ext: "md",
    sizeFormatted: "48 KB",
    addedAt: DEMO_FIXED_TIMESTAMP - 240_000,
    source: "phone",
    deviceName: "HP Studio",
  },
  {
    id: "shelf-3",
    name: "Palet_Gili_v3.png",
    path: "C:\\Studio\\Palet_Gili_v3.png",
    ext: "png",
    sizeFormatted: "1.3 MB",
    addedAt: DEMO_FIXED_TIMESTAMP - 90_000,
    source: "local",
    thumbnail: MOCK_MEDIA_STATE.album_art,
  },
];

export const DEMO_MINIPLAYER_MEDIA: MediaPayload = {
  ...DEMO_MEDIA_PAYLOAD,
  thumbnail: MOCK_MEDIA_STATE.album_art,
};

export const DEMO_MINIPLAYER_LYRICS: LyricsPayload = {
  artist: DEMO_MEDIA_PAYLOAD.artist,
  title: DEMO_MEDIA_PAYLOAD.title,
  state: "synced",
  synced: DEMO_LYRICS_DATA.synced,
  lines: DEMO_LYRICS_DATA.lines,
  provider: DEMO_LYRICS_DATA.provider || "lrclib",
  provider_name: DEMO_LYRICS_DATA.providerName || "Studio Lyrics",
  offset: 0,
};

export const DEMO_SHELF_SESSION: ShelfSessionInfo = {
  token: "gili-p2p-demo-4821",
  url: "http://192.168.1.24:48120/d/gili-p2p-demo-4821",
  port: 48120,
  local_ip: "192.168.1.24",
  expires_in_sec: 295,
  mode: "send",
  computer_name: "Studio-Laptop",
  files: [
    {
      name: "Brief_Desain.pdf",
      size: 2516582,
      size_formatted: "2.4 MB",
      path: "C:\\Studio\\Brief_Desain.pdf",
    },
    {
      name: "Palet_Gili_v3.png",
      size: 1363148,
      size_formatted: "1.3 MB",
      path: "C:\\Studio\\Palet_Gili_v3.png",
    },
  ],
};

export const DEMO_TODO_ITEMS: TodoItem[] = [
  {
    id: "todo-1",
    text: "Finalisasi preset Liquid Glass untuk dock",
    completed: true,
    createdAt: DEMO_FIXED_TIMESTAMP - 7_200_000,
    dueAt: DEMO_FIXED_TIMESTAMP + 3_600_000,
  },
  {
    id: "todo-2",
    text: "Review transisi File Shelf laptop ke HP",
    completed: false,
    createdAt: DEMO_FIXED_TIMESTAMP - 3_600_000,
    dueAt: DEMO_FIXED_TIMESTAMP + 7_200_000,
  },
  {
    id: "todo-3",
    text: "Rapikan susunan modul CPU dan Audio Mixer",
    completed: false,
    createdAt: DEMO_FIXED_TIMESTAMP - 1_800_000,
    dueAt: DEMO_FIXED_TIMESTAMP + 14_400_000,
  },
];

export const DEMO_WATER_DATA: WaterData = {
  records: [
    { id: "w-1", timestamp: DEMO_FIXED_TIMESTAMP - 14_400_000, amountMl: 350 },
    { id: "w-2", timestamp: DEMO_FIXED_TIMESTAMP - 10_800_000, amountMl: 450 },
    { id: "w-3", timestamp: DEMO_FIXED_TIMESTAMP - 5_400_000, amountMl: 500 },
    { id: "w-4", timestamp: DEMO_FIXED_TIMESTAMP - 1_800_000, amountMl: 350 },
  ],
  settings: {
    dailyTargetMl: 2200,
    defaultCupMl: 250,
    unit: "ml",
    dayStartHour: 4,
    reminderEnabled: true,
    reminderIntervalHours: 2,
    activeStartHour: 8,
    activeEndHour: 22,
    dndFocus: true,
    snoozeDurationMinutes: 10,
    streakThresholdPercent: 80,
    autoUseFreeze: true,
    freezeCount: 1,
  },
  snoozedUntil: null,
  bestStreakDays: 14,
  lastDrinkTimestamp: DEMO_FIXED_TIMESTAMP - 1_800_000,
  lastUndoneRecord: null,
  celebratedMilestones: [50],
  frozenDateKeys: [],
};

export function createDemoFocusModeOptions(): FocusModeOption[] {
  return [
    {
      id: "Normal",
      label: "Normal",
      desc: "Semua notifikasi aktif",
      icon: React.createElement(Bell, { size: 13, className: "text-amber-300" }),
      color: "bg-amber-500/20 text-amber-300 border border-amber-500/30",
    },
    {
      id: "DND",
      label: "Jangan Ganggu",
      desc: "Heningkan semua gangguan",
      icon: React.createElement(BellOff, { size: 13, className: "text-indigo-200" }),
      color: "bg-indigo-500/25 border border-indigo-500/35 text-indigo-200",
    },
    {
      id: "Gaming",
      label: "Gaming",
      desc: "Prioritaskan performa game",
      icon: React.createElement(Gamepad2, { size: 13, className: "text-rose-200" }),
      color: "bg-rose-500/25 border border-rose-500/35 text-rose-200",
    },
    {
      id: "Sleep",
      label: "Tidur",
      desc: "Istirahat malam tenang",
      icon: React.createElement(BedDouble, { size: 13, className: "text-teal-200" }),
      color: "bg-teal-500/25 border border-teal-500/35 text-teal-200",
    },
  ];
}

const DEMO_DOCK_MODULES: NavbarModuleConfig[] = [
  ...DEFAULT_NAVBAR_MODULES,
  { id: "pomodoro", group: 1, enabled: true, view: "compact" },
  { id: "pantau_sistem", group: 3, enabled: true, view: "compact" },
  { id: "gpu_suhu", group: 3, enabled: true, view: "compact" },
  { id: "output_audio", group: 3, enabled: true, view: "compact" },
];

export const DEMO_NAVBAR_CONFIG_SOLID_ANCHORED: NavbarConfig = {
  ...DEFAULT_NAVBAR_CONFIG,
  enabled: true,
  shape: "anchored",
  style: "solid",
  background: "black",
  accent: "#3882F6",
  opacity: 100,
  blur: 0,
  modules: DEMO_DOCK_MODULES,
};

export const DEMO_NAVBAR_CONFIG_SOLID_FLOATING: NavbarConfig = {
  ...DEMO_NAVBAR_CONFIG_SOLID_ANCHORED,
  shape: "floating",
};

export const DEMO_NAVBAR_CONFIG_LIQUID_FLOATING: NavbarConfig = {
  ...DEMO_NAVBAR_CONFIG_SOLID_FLOATING,
  style: "liquid",
  opacity: 72,
  blur: 68,
};

let storageSeeded = false;

export function seedGiliVideoStorage(): void {
  if (storageSeeded || typeof window === "undefined") return;
  storageSeeded = true;

  try {
    window.localStorage.setItem("island_language", "id");
    window.localStorage.setItem("island_theme", "dark");
    window.localStorage.setItem("gili_follow_system_text_scale", "false");
    window.localStorage.setItem("gili_system_text_scale", "1");

    const demoNotifs = [
      {
        id: "demo-n1",
        title: "Raka Pradana",
        body: "Draft layout dock Liquid sudah siap direview",
        category: "message",
        appName: "Pesan Studio",
        timestamp: DEMO_FIXED_TIMESTAMP - 480_000,
        read: false,
        icon: NEUTRAL_PINNED_APPS[4].icon_base64,
      },
      {
        id: "demo-n2",
        title: "Sinkronisasi Mobile",
        body: "Rencana_Produk.md diterima ke File Shelf",
        category: "reminder",
        appName: "Gili Shelf",
        timestamp: DEMO_FIXED_TIMESTAMP - 1_200_000,
        read: false,
        icon: NEUTRAL_PINNED_APPS[0].icon_base64,
      },
      {
        id: "demo-n3",
        title: "Catatan Studio",
        body: "Jadwal demo produk pukul 19:45 WIB",
        category: "system",
        appName: "Kalender Kerja",
        timestamp: DEMO_FIXED_TIMESTAMP - 3_600_000,
        read: true,
        icon: NEUTRAL_PINNED_APPS[6].icon_base64,
      },
    ];
    window.localStorage.setItem("island_notification_history", JSON.stringify(demoNotifs));
    window.localStorage.setItem("island_todos", JSON.stringify(DEMO_TODO_ITEMS));
    window.localStorage.setItem("gili_water_data", JSON.stringify(DEMO_WATER_DATA));
    window.localStorage.setItem("gili_prayer_reminder_configured_v1", "true");
    window.localStorage.setItem(
      "gili_prayer_settings_v1",
      JSON.stringify({ reminderEnabled: false, soundEnabled: false })
    );
    window.localStorage.setItem("gili_mini_notes_v2", JSON.stringify(DEMO_MINI_NOTES));
    window.localStorage.setItem("island_clipboard_history", JSON.stringify(DEMO_CLIPBOARD_ITEMS));
    window.localStorage.setItem("gili_pomodoro_settings", JSON.stringify(DEMO_POMODORO_SETTINGS));
    window.localStorage.setItem("gili_pomodoro_daily_stats", JSON.stringify(DEMO_POMODORO_STATS));
    window.localStorage.setItem(
      "gili_prayer_schedule_cache_v1",
      JSON.stringify(DEMO_PRAYER_SCHEDULE)
    );
    window.localStorage.setItem("island_ai_active_provider", "openai");
    window.localStorage.setItem("island_ai_active_provider_v1", "openai");
    window.localStorage.setItem(
      "island_ai_api_keys_v1",
      JSON.stringify({ openai: "sk-gili-demo-key" })
    );
    window.localStorage.setItem(
      "island_ai_registered_models_v2_openai",
      JSON.stringify(AI_MODELS.filter((m) => m.provider === "openai"))
    );
    window.localStorage.setItem("island_ai_active_model_v1_openai", "gpt-4o-mini");
    window.localStorage.setItem(
      "island_ai_conversations_v1",
      JSON.stringify([
        {
          id: "conv-demo-1",
          title: "Fokus & To-Do Harian",
          modelId: "gpt-4o-mini",
          providerId: "openai",
          messages: DEMO_AI_CHAT_MESSAGES.map((msg) => ({
            ...msg,
            provider: msg.role === "assistant" ? "openai" : undefined,
          })),
          createdAt: DEMO_FIXED_TIMESTAMP - 60_000,
          updatedAt: DEMO_FIXED_TIMESTAMP - 15_000,
          totalTokens: 320,
        },
      ])
    );
    window.localStorage.setItem("island_ai_active_conv_id_v1", "conv-demo-1");
    window.localStorage.setItem("island_show_greeting", "true");
    window.localStorage.setItem("island_greeting_name_mode", "custom");
    window.localStorage.setItem("island_custom_greeting_name", "Faiz");
    window.localStorage.setItem(
      "island_navbar_config_v1",
      JSON.stringify(DEMO_NAVBAR_CONFIG_SOLID_ANCHORED)
    );

    const win = window as unknown as Record<string, unknown>;
    if (!win.__TAURI_INTERNALS__) {
      win.__TAURI_INTERNALS__ = { metadata: { currentWindow: { label: "main" } } };
    }
  } catch {
    // Ignore storage quota issues in restricted preview environments
  }
}

if (typeof window !== "undefined") {
  seedGiliVideoStorage();
}

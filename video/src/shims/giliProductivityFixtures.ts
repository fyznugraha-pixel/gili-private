import type { ClipboardItem } from "../../../src/components/ui/ClipboardPanel";
import type {
  PomodoroDailyStats,
  PomodoroSettings,
} from "../../../src/services/pomodoroService";
import type { MiniNoteItem } from "../../../src/services/noteUtils";
import type { PrayerScheduleData } from "../../../src/services/prayerService";
import type { AiChatMessage } from "../../../src/components/ui/aichat/AiChatTypes";

const BASE_TS = new Date(2026, 10, 15, 19, 30, 0).getTime();

function resolveTodayKey(): string {
  const now = new Date();
  const y = now.getFullYear();
  const m = String(now.getMonth() + 1).padStart(2, "0");
  const d = String(now.getDate()).padStart(2, "0");
  return `${y}-${m}-${d}`;
}

export const DEMO_POMODORO_SETTINGS: PomodoroSettings = {
  focusMinutes: 25,
  shortBreakMinutes: 5,
  longBreakMinutes: 15,
  sessionsPerCycle: 4,
  autoStartNext: false,
  soundOnComplete: true,
  showIdleTimer: true,
  muteNotifsOnFocus: true,
};

export const DEMO_POMODORO_STATS: PomodoroDailyStats = {
  dateKey: resolveTodayKey(),
  completedSessions: 3,
  focusMinutesToday: 75,
};

export const DEMO_CLIPBOARD_ITEMS: ClipboardItem[] = [
  {
    id: "clip-1",
    type: "text",
    text: "Catatan Studio Gili - Finalisasi Preset Liquid Glass",
    timestamp: BASE_TS - 45_000,
    pinned: true,
  },
  {
    id: "clip-2",
    type: "text",
    text: "https://gili.app/docs/shortcuts-workflow",
    timestamp: BASE_TS - 240_000,
    pinned: false,
  },
  {
    id: "clip-3",
    type: "text",
    text: "Ctrl+Alt+T untuk Quick To-Do & Ctrl+Alt+A untuk Quick AI",
    timestamp: BASE_TS - 600_000,
    pinned: false,
  },
  {
    id: "clip-4",
    type: "text",
    text: "Palette Studio: #3882F6 Sapphire / Obsidian Blur 68px",
    timestamp: BASE_TS - 1_200_000,
    pinned: false,
  },
];

export const DEMO_MINI_NOTES: MiniNoteItem[] = [
  {
    id: "note-demo-1",
    title: "Checklist Rilis Studio",
    content: "Notch + Dock Liquid Glass, P2P QR Shelf, AI Chat Ctrl+Alt+A",
    color: "blue",
    pinned: true,
    isChecklist: true,
    checklist: [
      { id: "c1", text: "Cek smooth morphing bezel", checked: true },
      { id: "c2", text: "Atur modul Dock Auto-Fit", checked: false },
    ],
    updatedAt: BASE_TS - 180_000,
  },
  {
    id: "note-demo-2",
    title: "Shortcut Harian Gili",
    content: "To-Do: Ctrl+Alt+T | Note: Ctrl+Shift+N | AI Chat: Ctrl+Alt+A",
    color: "amber",
    pinned: false,
    updatedAt: BASE_TS - 720_000,
  },
  {
    id: "note-demo-3",
    title: "Preferensi Workspace",
    content: "Pakai mode Island blur 36px + Pomodoro 25 menit di Notch atas.",
    color: "mint",
    pinned: false,
    updatedAt: BASE_TS - 1_800_000,
  },
];

export const DEMO_PRAYER_SCHEDULE: PrayerScheduleData = {
  dateKey: resolveTodayKey(),
  locationName: "Jakarta, Indonesia",
  latitude: -6.2088,
  longitude: 106.8456,
  hijriDate: "5 Jumadil Akhir 1448 H",
  calculationMethod: 20,
  timings: {
    Imsak: "04:08",
    Fajr: "04:18",
    Sunrise: "05:35",
    Dhuhr: "11:46",
    Asr: "15:05",
    Maghrib: "17:52",
    Isha: "19:03",
  },
  source: "calculated",
};

export const DEMO_AI_CHAT_MESSAGES: AiChatMessage[] = [
  {
    id: "msg-1",
    role: "user",
    content: "Susun fokus 25 mnt & tambah todo kirim build besok 14:00",
    timestamp: BASE_TS - 25_000,
  },
  {
    id: "msg-2",
    role: "assistant",
    content:
      "Sip, timer Pomodoro fokus 25 menit udah mulai jalan dan tugas 'Kirim build' besok jam 14:00 langsung masuk daftar To-Do lo.",
    timestamp: BASE_TS - 15_000,
    modelId: "gpt-4o-mini",
    modelName: "GPT-4o Mini",
  },
];

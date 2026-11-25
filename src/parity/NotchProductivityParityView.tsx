import React from "react";
import { TodoListPanel, type TodoItem } from "../components/ui/TodoListPanel";
import { MiniNotePanel } from "../components/ui/MiniNotePanel";
import { PomodoroPanel } from "../components/ui/PomodoroPanel";
import { SystemMonitorPanel } from "../components/ui/SystemMonitorPanel";
import { WaterReminderPanel } from "../components/ui/water/WaterReminderPanel";
import { PrayerReminderPanel } from "../components/ui/prayer/PrayerReminderPanel";
import { PanelFrame } from "../components/ui/PanelNavHeader";
import { DEFAULT_POMODORO_SETTINGS } from "../services/pomodoroService";
import { MINI_NOTES_STORAGE_KEY, type MiniNoteItem } from "../services/noteUtils";
import { DEFAULT_WATER_SETTINGS, WATER_STORAGE_KEY, type WaterData } from "../services/waterService";
import { DEFAULT_PRAYER_SETTINGS, type PrayerScheduleData } from "../services/prayerService";

const FIXED_MS = new Date(2026, 10, 24, 9, 41, 0).getTime();

let dateFrozen = false;
function ensureFrozenClock() {
  if (dateFrozen || typeof window === "undefined") return;
  dateFrozen = true;
  const RealDate = window.Date;
  class ParityDate extends RealDate {
    constructor(...args: any[]) {
      if (args.length === 0) {
        super(FIXED_MS);
      } else {
        super(...(args as [any]));
      }
    }
    static now() {
      return FIXED_MS;
    }
  }
  (window as any).Date = ParityDate;
}

function seedFixtures(target: string) {
  ensureFrozenClock();
  if (typeof localStorage === "undefined") return;

  if (target === "notch-tab-note") {
    const notes: MiniNoteItem[] = [
      {
        id: "n1",
        title: "Gili Native Milestones",
        content: "StandBy, MiniPlayer, and Taskbar verified 1:1. Finishing Notch expanded tabs next.",
        color: "blue",
        pinned: true,
        updatedAt: new Date(2026, 10, 24, 9, 41, 0).getTime(),
      },
      {
        id: "n2",
        title: "Design Tokens",
        content: "Dark cards #101015, borders #1e1e25, accent #3882F6, pill radii 16px.",
        color: "amber",
        pinned: false,
        updatedAt: new Date(2026, 10, 24, 8, 15, 0).getTime(),
      },
      {
        id: "n3",
        title: "Weekend Groceries",
        content: "",
        color: "mint",
        pinned: false,
        isChecklist: true,
        checklist: [
          { id: "c1", text: "Coffee beans", checked: false },
          { id: "c2", text: "Oat milk", checked: true },
          { id: "c3", text: "Matcha powder", checked: false },
        ],
        updatedAt: new Date(2026, 10, 22, 14, 0, 0).getTime(),
      },
    ];
    localStorage.setItem(MINI_NOTES_STORAGE_KEY, JSON.stringify(notes));
  }

  if (target === "notch-tab-water") {
    const prevDays = [19, 20, 21, 22, 23].map((day, idx) => ({
      id: `prev-${idx}`,
      timestamp: new Date(2026, 10, day, 12, 0, 0).getTime(),
      amountMl: 2500,
    }));
    const todayRecords = [
      { id: "w1", timestamp: new Date(2026, 10, 24, 8, 30, 0).getTime(), amountMl: 250 },
      { id: "w2", timestamp: new Date(2026, 10, 24, 10, 15, 0).getTime(), amountMl: 600 },
      { id: "w3", timestamp: new Date(2026, 10, 24, 12, 15, 0).getTime(), amountMl: 650 },
    ];
    const data: WaterData = {
      records: [...todayRecords, ...prevDays],
      settings: {
        ...DEFAULT_WATER_SETTINGS,
        dailyTargetMl: 2500,
        defaultCupMl: 250,
        reminderEnabled: true,
        reminderIntervalHours: 2,
      },
      snoozedUntil: null,
      bestStreakDays: 5,
      lastDrinkTimestamp: new Date(2026, 10, 24, 8, 30, 0).getTime(),
      lastUndoneRecord: null,
      celebratedMilestones: [],
      frozenDateKeys: [],
    };
    localStorage.setItem("island_water_reminder_configured", "true");
    localStorage.setItem(WATER_STORAGE_KEY, JSON.stringify(data));
  }

  if (target === "notch-tab-prayer") {
    localStorage.setItem("gili_prayer_reminder_configured_v1", "true");
    localStorage.setItem(
      "gili_prayer_settings_v1",
      JSON.stringify({
        ...DEFAULT_PRAYER_SETTINGS,
        reminderEnabled: true,
        preReminderEnabled: true,
        preReminderMinutes: 10,
        alsoAtAdzan: true,
      })
    );
    localStorage.setItem(
      "gili_prayer_completed_v1",
      JSON.stringify({ "2026-11-24": ["Fajr"] })
    );
  }
}

const EXPANDED_TABS = [
  "media_expanded",
  "quick_control",
  "todo",
  "pomodoro",
  "drop_shelf",
  "sys_monitor",
  "clipboard",
  "mini_note",
];

const MOCK_TODOS: TodoItem[] = [
  {
    id: "t1",
    text: "Review Direct2D Notch parity screenshots",
    completed: false,
    createdAt: FIXED_MS - 3600_000,
    dueAt: new Date(2026, 10, 24, 10, 6, 0).getTime(),
  },
  {
    id: "t2",
    text: "Sync standup notes with design team",
    completed: false,
    createdAt: FIXED_MS - 7200_000,
    dueAt: new Date(2026, 10, 24, 14, 0, 0).getTime(),
    repeat: "daily",
  },
  {
    id: "t3",
    text: "Prepare v5.3 release checklist",
    completed: false,
    createdAt: FIXED_MS - 10800_000,
    dueAt: new Date(2026, 10, 24, 20, 0, 0).getTime(),
  },
  {
    id: "t4",
    text: "Ship native taskbar flyouts",
    completed: true,
    createdAt: FIXED_MS - 14400_000,
    lastCompletedAt: FIXED_MS - 1800_000,
  },
];

const MOCK_PRAYER_SCHEDULE: PrayerScheduleData = {
  dateKey: "2026-11-24",
  locationName: "Jakarta",
  latitude: -6.2088,
  longitude: 106.8456,
  hijriDate: "14 Jumada al-Thani 1448",
  calculationMethod: 20,
  timings: {
    Imsak: "04:01",
    Fajr: "04:11",
    Sunrise: "05:31",
    Dhuhr: "11:48",
    Asr: "15:11",
    Maghrib: "17:58",
    Isha: "19:12",
  },
  source: "calculated",
};

const TARGET_META: Record<string, { title: string; pageIndex: number; hideTitleBar?: boolean }> = {
  "notch-tab-todo": { title: "Tasks", pageIndex: 2 },
  "notch-tab-note": { title: "Mini Note", pageIndex: 7 },
  "notch-tab-pomodoro": { title: "Pomodoro", pageIndex: 3 },
  "notch-tab-sysmon": { title: "System Monitor", pageIndex: 5 },
  "notch-tab-water": { title: "Water Reminder", pageIndex: 4 },
  "notch-tab-prayer": { title: "Prayer", pageIndex: 4, hideTitleBar: true },
};

export const NotchProductivityParityView: React.FC<{ target: string }> = ({ target }) => {
  seedFixtures(target);
  const meta = TARGET_META[target] ?? { title: "Tasks", pageIndex: 2 };
  const fixedDate = new Date(FIXED_MS);

  return (
    <PanelFrame
      title={meta.title}
      hasPrev={meta.pageIndex > 0}
      hasNext={meta.pageIndex < EXPANDED_TABS.length - 1}
      onPrev={() => {}}
      onNext={() => {}}
      onToggleSettings={() => {}}
      isSettingsActive={false}
      onToggleNotifications={() => {}}
      isNotificationsActive={false}
      unreadNotificationsCount={3}
      totalPages={EXPANDED_TABS.length}
      currentPageIndex={meta.pageIndex}
      tabs={EXPANDED_TABS}
      optLanguage="en"
      hideTitleBar={meta.hideTitleBar}
      battery={{ percent: 88, is_charging: true }}
      time={fixedDate}
      weather={{ temp: "28°C", code: 0 }}
      camActive={false}
      micActive={false}
      isLightMode={false}
      themeMode="solid"
    >
      {target === "notch-tab-todo" && (
        <TodoListPanel
          items={MOCK_TODOS}
          optAccent="#3882F6"
          optLanguage="en"
          isLightMode={false}
          onAddItem={() => {}}
          onToggleItem={() => {}}
          onDeleteItem={() => {}}
        />
      )}

      {target === "notch-tab-note" && <MiniNotePanel optLanguage="en" />}

      {target === "notch-tab-pomodoro" && (
        <PomodoroPanel
          mode="focus"
          remainingSeconds={18 * 60 + 45}
          totalSeconds={25 * 60}
          isRunning={true}
          currentCycleSession={2}
          settings={DEFAULT_POMODORO_SETTINGS}
          dailyStats={{ dateKey: "2026-11-24", completedSessions: 2, focusMinutesToday: 50 }}
          todoItems={MOCK_TODOS}
          focusedTaskId="t1"
          onSelectMode={() => {}}
          onToggleRun={() => {}}
          onResetSession={() => {}}
          onSkipSession={() => {}}
          onUpdateSettings={() => {}}
          onSelectFocusedTask={() => {}}
        />
      )}

      {target === "notch-tab-sysmon" && <SystemMonitorPanel ping={16} wifiSsid="HomeFiber 5G" />}

      {target === "notch-tab-water" && <WaterReminderPanel optLanguage="en" isLightMode={false} />}

      {target === "notch-tab-prayer" && (
        <PrayerReminderPanel
          schedule={MOCK_PRAYER_SCHEDULE}
          onRefreshSchedule={async () => {}}
          onTriggerToast={() => {}}
          optLanguage="en"
          isLightMode={false}
          hasPrev={true}
          hasNext={true}
          onPrev={() => {}}
          onNext={() => {}}
          onToggleSettings={() => {}}
          onToggleNotifications={() => {}}
          unreadNotificationsCount={3}
        />
      )}
    </PanelFrame>
  );
};

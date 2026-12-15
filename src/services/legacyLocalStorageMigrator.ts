import { invoke } from "@tauri-apps/api/core";

function parseJsonSafe<T>(key: string): T | null {
  try {
    const raw = localStorage.getItem(key);
    if (!raw) return null;
    return JSON.parse(raw) as T;
  } catch {
    return null;
  }
}

function formatShortTime(tsMs: number): string {
  try {
    const d = new Date(tsMs);
    const hh = String(d.getHours()).padStart(2, "0");
    const mm = String(d.getMinutes()).padStart(2, "0");
    return `${hh}:${mm}`;
  } catch {
    return "Now";
  }
}

function formatTodoDueBadge(dueMs: number): string {
  try {
    const d = new Date(dueMs);
    const months = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    return `${d.getDate()} ${months[d.getMonth()] ?? ""}`.trim();
  } catch {
    return "";
  }
}

function mapNoteColorToIdx(color: unknown): number {
  switch (String(color || "").toLowerCase()) {
    case "mint":
    case "green":
      return 1;
    case "amber":
    case "yellow":
      return 2;
    case "coral":
    case "pink":
    case "red":
      return 3;
    default:
      return 0;
  }
}

function collectLegacyTodos(): Array<Record<string, unknown>> {
  const primary = parseJsonSafe<unknown[]>("island_todo_list");
  const fallback = parseJsonSafe<unknown[]>("gili_todos");
  const rawList = [
    ...(Array.isArray(primary) ? primary : []),
    ...(Array.isArray(fallback) ? fallback : []),
  ];
  const seen = new Set<string>();
  const out: Array<Record<string, unknown>> = [];
  let nextId = 1;

  for (const raw of rawList) {
    if (!raw || typeof raw !== "object") continue;
    const item = raw as Record<string, unknown>;
    const text = String(item.text ?? item.title ?? "").trim();
    if (!text) continue;
    const key = text.toLowerCase();
    if (seen.has(key)) continue;
    seen.add(key);

    const dueAtMs =
      typeof item.dueAt === "number" && Number.isFinite(item.dueAt) && item.dueAt > 0
        ? item.dueAt
        : typeof item.dueAtMs === "number" && Number.isFinite(item.dueAtMs) && item.dueAtMs > 0
          ? item.dueAtMs
          : 0;
    const reminders = Array.isArray(item.reminders) ? item.reminders : [];
    const repeat = String(item.repeat ?? "none");
    const repeatBadge = repeat !== "none" && repeat ? repeat : "";

    out.push({
      id: nextId++,
      text,
      completed: Boolean(item.completed),
      isUpcoming: dueAtMs > Date.now(),
      repeatBadge,
      dueBadge: dueAtMs > 0 ? formatTodoDueBadge(dueAtMs) : "",
      dueTime: dueAtMs > 0 ? formatShortTime(dueAtMs) : "",
      dueAtMs,
      remindOnTime: reminders.length === 0 ? true : reminders.includes(0),
      remind10m: reminders.includes(10),
      remind1h: reminders.includes(60),
    });
  }
  return out;
}

function collectLegacyNotes(): Array<Record<string, unknown>> {
  const primary = parseJsonSafe<unknown[]>("gili_mini_notes_v2");
  const fallback = parseJsonSafe<unknown[]>("gili_quick_notes");
  const rawList = [
    ...(Array.isArray(primary) ? primary : []),
    ...(Array.isArray(fallback) ? fallback : []),
  ];
  const out: Array<Record<string, unknown>> = [];
  let nextId = 1;

  for (const raw of rawList) {
    if (!raw || typeof raw !== "object") continue;
    const item = raw as Record<string, unknown>;
    const title = String(item.title ?? "").trim();
    const content = String(item.content ?? "");
    const rawChecklist = Array.isArray(item.checklist) ? item.checklist : [];
    if (!title && !content.trim() && rawChecklist.length === 0) continue;

    let cid = 1;
    const checklist = rawChecklist
      .filter((c): c is Record<string, unknown> => Boolean(c && typeof c === "object"))
      .map((c) => ({
        id: cid++,
        text: String(c.text ?? ""),
        checked: Boolean(c.checked),
      }));

    const updatedAt = typeof item.updatedAt === "number" ? item.updatedAt : Date.now();
    out.push({
      id: nextId++,
      title: title || "Note",
      content,
      colorIdx:
        typeof item.colorIdx === "number"
          ? Math.max(0, Math.min(3, Math.round(item.colorIdx)))
          : mapNoteColorToIdx(item.color),
      pinned: Boolean(item.pinned),
      isChecklist: Boolean(item.isChecklist) || checklist.length > 0,
      checklist,
      timeLabel: formatShortTime(updatedAt),
    });
  }
  return out;
}

function collectLegacyClipboard(): Array<Record<string, unknown>> {
  const raw = parseJsonSafe<unknown[]>("island_clipboard_history");
  if (!Array.isArray(raw)) return [];
  const out: Array<Record<string, unknown>> = [];
  let nextId = 1;
  for (const entry of raw.slice(0, 30)) {
    if (!entry || typeof entry !== "object") continue;
    const item = entry as Record<string, unknown>;
    const text = String(item.text ?? item.content ?? "").trim();
    if (!text) continue;
    const ts = typeof item.timestamp === "number" ? item.timestamp : Date.now();
    out.push({
      id: nextId++,
      type: "text",
      text,
      timeLabel: formatShortTime(ts),
      pinned: Boolean(item.pinned),
    });
  }
  return out;
}

function collectLegacyWater(): Record<string, unknown> | null {
  const raw = parseJsonSafe<Record<string, unknown>>("gili_water_data");
  if (!raw || typeof raw !== "object") return null;

  const settings = (raw.settings && typeof raw.settings === "object"
    ? raw.settings
    : {}) as Record<string, unknown>;
  const records = Array.isArray(raw.records) ? raw.records : [];
  const today = new Date();
  const todayY = today.getFullYear();
  const todayM = today.getMonth();
  const todayD = today.getDate();

  let todayMl = 0;
  let nextRecId = 1;
  const todayRecords: Array<Record<string, unknown>> = [];
  const weekMl = [0, 0, 0, 0, 0, 0, 0];
  const startOfTodayMs = new Date(todayY, todayM, todayD).getTime();

  for (const r of records) {
    if (!r || typeof r !== "object") continue;
    const rec = r as Record<string, unknown>;
    const ts = typeof rec.timestamp === "number" ? rec.timestamp : 0;
    const ml = typeof rec.amountMl === "number" ? Math.max(0, Math.round(rec.amountMl)) : 0;
    if (ts <= 0 || ml <= 0) continue;
    const d = new Date(ts);
    const dayStartMs = new Date(d.getFullYear(), d.getMonth(), d.getDate()).getTime();
    const diffDays = Math.round((startOfTodayMs - dayStartMs) / 86_400_000);
    if (diffDays >= 0 && diffDays <= 6) {
      weekMl[6 - diffDays] += ml;
    }
    if (diffDays === 0) {
      todayMl += ml;
      todayRecords.push({
        id: nextRecId++,
        hour: d.getHours(),
        minute: d.getMinutes(),
        amountMl: ml,
        isManual: Boolean(rec.isManual),
      });
    }
  }

  const intervalH = typeof settings.reminderIntervalHours === "number" ? settings.reminderIntervalHours : 2;
  const intervalIdx = intervalH <= 1 ? 0 : intervalH <= 1.5 ? 1 : intervalH <= 2 ? 2 : 3;
  const snoozeMin = typeof settings.snoozeDurationMinutes === "number" ? settings.snoozeDurationMinutes : 10;
  const snoozeIdx = snoozeMin <= 5 ? 0 : snoozeMin <= 10 ? 1 : 2;

  return {
    dailyTargetMl: typeof settings.dailyTargetMl === "number" ? settings.dailyTargetMl : 3000,
    defaultCupMl: typeof settings.defaultCupMl === "number" ? settings.defaultCupMl : 250,
    unitOz: settings.unit === "oz",
    reminderEnabled: Boolean(settings.reminderEnabled),
    intervalIdx,
    dndFocus: settings.dndFocus !== false,
    snoozeIdx,
    streakThresholdPct:
      typeof settings.streakThresholdPercent === "number" ? settings.streakThresholdPercent : 80,
    autoUseFreeze: settings.autoUseFreeze !== false,
    freezeCount: typeof settings.freezeCount === "number" ? settings.freezeCount : 1,
    currentStreak: typeof raw.currentStreak === "number" ? raw.currentStreak : 0,
    bestStreak: typeof raw.bestStreak === "number" ? raw.bestStreak : 0,
    todayMl,
    weekMl,
    todayRecords,
  };
}

function collectLegacyPrayer(): Record<string, unknown> | null {
  const settings = parseJsonSafe<Record<string, unknown>>("gili_prayer_settings_v1");
  const completedMap = parseJsonSafe<Record<string, string[]>>("gili_prayer_completed_v1");
  if (!settings && !completedMap) return null;

  const order = ["Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"];
  const now = new Date();
  const todayKey = `${now.getFullYear()}-${String(now.getMonth() + 1).padStart(2, "0")}-${String(now.getDate()).padStart(2, "0")}`;
  const todayCompleted = Array.isArray(completedMap?.[todayKey]) ? completedMap[todayKey] : [];

  const enabledObj = (settings?.enabledPrayers && typeof settings.enabledPrayers === "object"
    ? settings.enabledPrayers
    : null) as Record<string, boolean> | null;
  const prayerNotif = order.map((id) => (enabledObj ? enabledObj[id] !== false : true));
  const completed = order.map((id) => todayCompleted.includes(id));

  const methodRaw = String(settings?.calculationMethod ?? "kemenag").toLowerCase();
  const calcMethod = methodRaw.includes("mwl") ? 1 : methodRaw.includes("makkah") || methodRaw.includes("umm") ? 2 : 0;

  return {
    allRemindersEnabled: settings?.enabled !== false,
    preReminderEnabled: Boolean(settings?.preReminderEnabled),
    preReminderMinutes: typeof settings?.preReminderMinutes === "number" ? settings.preReminderMinutes : 5,
    alsoAtAdzan: settings?.alsoAtAdzan !== false,
    adzanVolume: typeof settings?.adzanVolume === "number" ? settings.adzanVolume : 70,
    calcMethod,
    prayerNotif,
    completed,
    completedDate: todayKey,
  };
}

function collectLegacyShelf(): Array<Record<string, unknown>> {
  const raw = parseJsonSafe<unknown[]>("island_drop_shelf");
  if (!Array.isArray(raw)) return [];
  const out: Array<Record<string, unknown>> = [];
  let nextId = 1;
  for (const entry of raw) {
    if (!entry || typeof entry !== "object") continue;
    const f = entry as Record<string, unknown>;
    const name = String(f.name ?? "").trim();
    const path = String(f.path ?? "").trim();
    if (!name || !path) continue;
    out.push({
      id: nextId++,
      name,
      path,
      ext: String(f.ext ?? ""),
      sizeFormatted: String(f.sizeFormatted ?? ""),
      fromPhone: Boolean(f.fromPhone),
    });
  }
  return out;
}

function collectLegacyPomodoro(): Record<string, unknown> | null {
  const settings = parseJsonSafe<Record<string, unknown>>("gili_pomodoro_settings");
  if (!settings || typeof settings !== "object") return null;
  const focusMin = typeof settings.focusMinutes === "number" ? settings.focusMinutes : 25;
  const shortMin = typeof settings.shortBreakMinutes === "number" ? settings.shortBreakMinutes : 5;
  const longMin = typeof settings.longBreakMinutes === "number" ? settings.longBreakMinutes : 15;
  return {
    focusSec: Math.round(focusMin * 60),
    shortBreakSec: Math.round(shortMin * 60),
    longBreakSec: Math.round(longMin * 60),
    sessionsPerCycle: typeof settings.sessionsPerCycle === "number" ? settings.sessionsPerCycle : 4,
    autoStartNext: Boolean(settings.autoStartNext),
    soundOnComplete: settings.soundOnComplete !== false,
    showIdleTimer: settings.showIdleTimer !== false,
    muteNotifsOnFocus: Boolean(settings.muteNotifsOnFocus),
  };
}

export async function runLegacyLocalStorageMigration(): Promise<void> {
  const payload: Record<string, unknown> = {
    todos: collectLegacyTodos(),
    notes: collectLegacyNotes(),
    clipboard: collectLegacyClipboard(),
    water: collectLegacyWater(),
    habit: parseJsonSafe<Record<string, unknown>>("gili_habit_streak_v2"),
    prayer: collectLegacyPrayer(),
    shelf: collectLegacyShelf(),
    pomodoro: collectLegacyPomodoro(),
    tabsPreferences: parseJsonSafe<Record<string, unknown>>("island_tabs_preferences_v1"),
    mutedNotifApps: parseJsonSafe<string[]>("island_muted_apps"),
  };

  try {
    await invoke("import_legacy_localstorage_stores", { payload });
  } catch {
    // Non-fatal: SettingsWindow fallback can retry if needed
  }
}

export async function runLegacyLocalStorageMigrationIfNeeded(): Promise<void> {
  try {
    const done = await invoke<boolean>("has_completed_legacy_migration");
    if (!done) {
      await runLegacyLocalStorageMigration();
    }
  } catch {
    // ignore
  }
}

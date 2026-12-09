import { emit } from "@tauri-apps/api/event";
import { addCanonicalTodo, toggleCanonicalTodo } from "./todoUtils";
import {
  getLogicalDateKey,
  loadWaterData,
  logDrink,
  saveWaterData,
} from "./waterService";
import {
  applyHabitToggleForDate,
  HABIT_STREAK_STORAGE_KEY,
  parseHabitStreakRecord,
} from "./habitHistoryService";
import {
  loadMiniNotes,
  notifyNotesUpdated,
  saveMiniNotes,
} from "./noteUtils";
import { persistShelfFiles } from "./shelfService";
import { emitCrossWindowEvent } from "../utils/crossWindowSync";
import { getLocalDateKey } from "../utils/dateTime";
import { getLanguage } from "./languageStore";

export interface SidecarModuleActionPayload {
  target?: string;
  action?: string;
  id?: string;
  extra?: string;
  value?: number;
  flag?: boolean;
}

function getYesterdayDateKey(): string {
  const d = new Date();
  d.setDate(d.getDate() - 1);
  return getLocalDateKey(d);
}

function dispatchPomodoroCommand(cmd: string): void {
  emit("gili-pomodoro-action", cmd).catch(() => {});
  emitCrossWindowEvent("gili-pomodoro-action", cmd);
}

function reduceTodayWater(amountToRemoveMl: number): void {
  const data = loadWaterData();
  const todayKey = getLogicalDateKey(Date.now(), data.settings.dayStartHour);
  let remaining = Math.max(0, Math.round(amountToRemoveMl));
  const nextRecords = [];
  for (const rec of data.records) {
    if (remaining > 0 && getLogicalDateKey(rec.timestamp, data.settings.dayStartHour) === todayKey) {
      if (rec.amountMl <= remaining) {
        remaining -= rec.amountMl;
        continue;
      }
      nextRecords.push({ ...rec, amountMl: rec.amountMl - remaining });
      remaining = 0;
    } else {
      nextRecords.push(rec);
    }
  }
  saveWaterData({
    ...data,
    records: nextRecords,
    lastDrinkTimestamp: nextRecords[0]?.timestamp ?? null,
  });
}

function resetTodayWater(): void {
  const data = loadWaterData();
  const todayKey = getLogicalDateKey(Date.now(), data.settings.dayStartHour);
  const kept = data.records.filter(
    (r) => getLogicalDateKey(r.timestamp, data.settings.dayStartHour) !== todayKey
  );
  saveWaterData({
    ...data,
    records: kept,
    lastDrinkTimestamp: kept[0]?.timestamp ?? null,
  });
}

export async function handleSidecarModuleNotchAction(
  p: SidecarModuleActionPayload
): Promise<boolean> {
  if (!p?.target || !p?.action) return false;

  switch (p.target) {
    case "module:to_do_fokus": {
      if (p.action === "toggle_todo" && p.id) {
        toggleCanonicalTodo(p.id);
        return true;
      }
      if (p.action === "add_todo") {
        addCanonicalTodo(p.extra?.trim() || (getLanguage() === "id" ? "Tugas baru" : "New task"));
        return true;
      }
      return false;
    }

    case "module:acara_berikutnya": {
      try {
        const raw = localStorage.getItem("gili_navbar_events_v1");
        const list: Array<{ id?: string; title?: string; time?: string; date?: string; done?: boolean }> = raw ? JSON.parse(raw) : [];
        if (p.action === "toggle_event" && p.id) {
          const byIdIdx = list.findIndex((item) => item?.id && item.id === p.id);
          const idx = byIdIdx >= 0 ? byIdIdx : parseInt(p.id, 10);
          if (Number.isFinite(idx) && idx >= 0 && idx < list.length) {
            list[idx].done = Boolean(p.flag);
          }
        } else if (p.action === "add_event") {
          const now = new Date();
          const hh = String((now.getHours() + 1) % 24).padStart(2, "0");
          list.push({
            id: `ev_${Date.now()}`,
            title: p.extra?.trim() || (getLanguage() === "id" ? "Agenda Baru" : "New Event"),
            time: `${hh}:00`,
            done: false,
          });
        }
        localStorage.setItem("gili_navbar_events_v1", JSON.stringify(list));
        return true;
      } catch {
        return false;
      }
    }

    case "module:pomodoro": {
      if (p.action === "toggle_run") {
        dispatchPomodoroCommand("toggle");
        return true;
      }
      if (p.action === "reset") {
        dispatchPomodoroCommand("reset");
        return true;
      }
      if (p.action === "set_mode" && p.id) {
        dispatchPomodoroCommand(`mode:${p.id}`);
        return true;
      }
      return false;
    }

    case "module:water_tracker": {
      if (p.action === "reset_water") {
        resetTodayWater();
        return true;
      }
      if (p.action === "add_water" && typeof p.value === "number" && Number.isFinite(p.value)) {
        const delta = Math.round(p.value);
        if (delta > 0) logDrink(delta, true);
        else if (delta < 0) reduceTodayWater(Math.abs(delta));
        return true;
      }
      return false;
    }

    case "module:streak_kebiasaan": {
      if (p.action === "toggle_habit" && (p.id === "primary_habit" || p.id === "h1")) {
        try {
          const raw = localStorage.getItem(HABIT_STREAK_STORAGE_KEY);
          const rec = parseHabitStreakRecord(
            raw ? JSON.parse(raw) : null,
            getLanguage() === "id" ? "Kebiasaan" : "Habit"
          );
          const todayKey = getLocalDateKey(new Date());
          const checkedToday = rec.lastCheckedDate === todayKey;
          const desiredDone = Boolean(p.flag);
          if (checkedToday !== desiredDone) {
            const next = applyHabitToggleForDate(rec, todayKey, getYesterdayDateKey());
            localStorage.setItem(HABIT_STREAK_STORAGE_KEY, JSON.stringify(next));
            emitCrossWindowEvent("gili_habit_updated", next);
          }
          return true;
        } catch {
          return false;
        }
      }
      return false;
    }

    case "module:catat_cepat": {
      const notes = loadMiniNotes();
      if (p.action === "clear_note") {
        if (notes.length > 0) {
          notes[0] = { ...notes[0], title: "", content: "", updatedAt: Date.now() };
          saveMiniNotes(notes);
          notifyNotesUpdated();
        }
        return true;
      }
      if (p.action === "update_note") {
        const text = p.extra ?? "";
        const firstLine = text.split("\n")[0]?.trim().slice(0, 64) || (getLanguage() === "id" ? "Catat cepat" : "Quick note");
        if (notes.length > 0) {
          notes[0] = {
            ...notes[0],
            title: firstLine,
            content: text,
            updatedAt: Date.now(),
          };
        } else {
          notes.unshift({
            id: `note-${Date.now()}`,
            title: firstLine,
            content: text,
            color: "blue",
            pinned: true,
            isChecklist: false,
            checklist: [],
            updatedAt: Date.now(),
          });
        }
        saveMiniNotes(notes);
        notifyNotesUpdated();
        return true;
      }
      return false;
    }

    case "module:clipboard": {
      try {
        if (p.action === "clear_clipboard") {
          localStorage.setItem("island_clipboard_history", "[]");
          emitCrossWindowEvent("gili_clipboard_updated", []);
          return true;
        }
        if (p.action === "select_clip" && p.extra) {
          const raw = localStorage.getItem("island_clipboard_history");
          const list: Array<{ id?: string; text?: string; timestamp?: number; pinned?: boolean }> = raw ? JSON.parse(raw) : [];
          const safeList = Array.isArray(list) ? list : [];
          const existing = safeList.find((it) => it?.text === p.extra);
          const filtered = safeList.filter((it) => it?.text !== p.extra);
          filtered.unshift({
            id: existing?.id || `${Date.now()}_${Math.random().toString(36).slice(2, 7)}`,
            text: p.extra,
            timestamp: Date.now(),
            pinned: existing?.pinned || false,
          });
          const trimmed = filtered.slice(0, 50);
          localStorage.setItem("island_clipboard_history", JSON.stringify(trimmed));
          emitCrossWindowEvent("gili_clipboard_updated", trimmed);
          return true;
        }
      } catch {
        return false;
      }
      return false;
    }

    case "module:drop_zone_mini": {
      if (p.action === "clear_shelf") {
        await persistShelfFiles([], true);
        emitCrossWindowEvent("gili_shelf_updated", []);
        return true;
      }
      return false;
    }

    default:
      return false;
  }
}

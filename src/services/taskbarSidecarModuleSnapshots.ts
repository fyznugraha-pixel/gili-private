import { invoke } from "@tauri-apps/api/core";
import { loadCanonicalTodos } from "./todoUtils";
import { loadMiniNotes } from "./noteUtils";
import { getLogicalDateKey, loadWaterData } from "./waterService";
import { HABIT_STREAK_STORAGE_KEY, parseHabitStreakRecord } from "./habitHistoryService";
import { getInitialShelfFiles } from "./shelfService";
import { getCachedWeather } from "./weatherService";
import { formatPomodoroTime, getModeDurationSeconds, loadPomodoroSettings } from "./pomodoroService";
import { PRAYER_SCHEDULE_CACHE_KEY } from "./prayerService";
import { getLocalDateKey } from "../utils/dateTime";
import { getLanguage } from "./languageStore";

function tr(idText: string, enText: string): string {
  return getLanguage() === "id" ? idText : enText;
}

function translateWeatherCond(cond: string): string {
  if (getLanguage() === "id") return cond;
  const map: Record<string, string> = {
    cerah: "Clear",
    "cerah berawan": "Partly Cloudy",
    berawan: "Cloudy",
    mendung: "Overcast",
    gerimis: "Drizzle",
    "hujan ringan": "Light Rain",
    hujan: "Rain",
    "hujan deras": "Heavy Rain",
    "badai petir": "Thunderstorm",
    berkabut: "Foggy",
    kabut: "Fog",
  };
  return map[cond.trim().toLowerCase()] ?? cond;
}

export interface SidecarModuleItem {
  id: string;
  title: string;
  sub?: string;
  done?: boolean;
}

export interface SidecarModuleSnapshot {
  id: string;
  primaryText?: string;
  secondaryText?: string;
  compactText?: string;
  badgeText?: string;
  progress?: number;
  active?: boolean;
  alert?: boolean;
  bars?: number[];
  activeIndex?: number;
  totalCount?: number;
  items?: SidecarModuleItem[];
}

function safeJsonParse<T>(key: string): T | null {
  try {
    const raw = localStorage.getItem(key);
    if (!raw) return null;
    return JSON.parse(raw) as T;
  } catch {
    return null;
  }
}

function buildPomodoroSnapshot(): { snap: SidecarModuleSnapshot; isRunning: boolean } {
  const settings = loadPomodoroSettings();
  const live = safeJsonParse<{
    mode?: string;
    remainingSec?: number;
    totalSec?: number;
    isRunning?: boolean;
    cycleSession?: number;
    sessionsPerCycle?: number;
  }>("gili_pomodoro_live_state");

  const mode = live?.mode === "short_break" || live?.mode === "long_break" ? live.mode : "focus";
  const total =
    typeof live?.totalSec === "number" && live.totalSec > 0
      ? live.totalSec
      : getModeDurationSeconds(mode, settings);
  const rem =
    typeof live?.remainingSec === "number" && Number.isFinite(live.remainingSec)
      ? Math.max(0, live.remainingSec)
      : total;
  const isRunning = Boolean(live?.isRunning);
  const session = live?.cycleSession ?? 1;
  const maxSess = live?.sessionsPerCycle ?? settings.sessionsPerCycle ?? 4;

  const modeIdx = mode === "short_break" ? 1 : mode === "long_break" ? 2 : 0;

  return {
    isRunning,
    snap: {
      id: "pomodoro",
      primaryText: formatPomodoroTime(rem),
      secondaryText: mode === "focus" ? `${tr("Fokus", "Focus")} ${session}/${maxSess}` : tr("Istirahat", "Break"),
      compactText: `${Math.max(1, Math.ceil(rem / 60))}m`,
      badgeText: String(session),
      progress: total > 0 ? Math.max(0.05, Math.min(1, rem / total)) : 1,
      active: isRunning,
      activeIndex: modeIdx,
      totalCount: Math.round(rem),
    },
  };
}

function buildTodoSnapshot(): SidecarModuleSnapshot {
  const todos = loadCanonicalTodos();
  const pending = todos.filter((t) => !t.completed);
  const top = pending[0];
  return {
    id: "to_do_fokus",
    primaryText: top ? top.text.slice(0, 26) : tr("Semua selesai", "All done"),
    secondaryText: pending.length > 0
      ? tr(`${pending.length} tugas tersisa`, `${pending.length} tasks left`)
      : tr("Tidak ada tugas", "No tasks"),
    compactText: String(pending.length),
    badgeText: pending.length > 0 ? String(pending.length) : "",
    progress: todos.length > 0 ? (todos.length - pending.length) / todos.length : 1,
    active: pending.length === 0 && todos.length > 0,
    totalCount: todos.length,
    items: todos.slice(0, 12).map((t) => ({
      id: t.id,
      title: t.text,
      sub: "",
      done: Boolean(t.completed),
    })),
  };
}

function buildEventsSnapshot(): SidecarModuleSnapshot {
  const list = safeJsonParse<Array<{ id?: string; title?: string; time?: string; date?: string; done?: boolean }>>("gili_navbar_events_v1");
  const allEvents = Array.isArray(list) ? list : [];
  const now = new Date();
  const todayKey = getLocalDateKey(now);
  const activeEvents = allEvents.filter((e) => !e.done);
  const next = activeEvents.find((e) => !e.date || e.date >= todayKey) ?? activeEvents[0] ?? null;
  return {
    id: "acara_berikutnya",
    primaryText: next?.title?.trim() || tr("Tidak ada acara", "No events"),
    secondaryText: next?.time?.trim() || tr("Jadwal kosong", "Clear schedule"),
    compactText: next?.time?.trim().slice(0, 5) || String(now.getDate()),
    activeIndex: now.getDate() % 12,
    active: Boolean(next),
    totalCount: allEvents.length,
    items: allEvents.slice(0, 10).map((e, i) => ({
      id: e.id || String(i),
      title: e.title?.trim() || tr("Agenda", "Event"),
      sub: e.time?.trim() || tr("Hari ini", "Today"),
      done: Boolean(e.done),
    })),
  };
}

function buildQuickNoteSnapshot(): SidecarModuleSnapshot {
  const notes = loadMiniNotes();
  const count = notes.length;
  const latest = count > 0 ? notes[0] : null;
  const snippet = (latest?.title || latest?.content || tr("Catat cepat", "Quick note")).trim().slice(0, 24);
  return {
    id: "catat_cepat",
    primaryText: snippet || tr("Catat cepat", "Quick note"),
    secondaryText: tr(`${count} catatan`, `${count} notes`),
    compactText: String(count),
    badgeText: String(count),
    items: latest
      ? [{ id: latest.id, title: latest.title || "", sub: latest.content || "" }]
      : [],
  };
}

function buildClipboardSnapshot(): SidecarModuleSnapshot {
  const items =
    safeJsonParse<Array<{ text?: string; content?: string }>>("island_clipboard_history")
    ?? safeJsonParse<Array<{ text?: string; content?: string }>>("gili_clipboard_history");
  const valid = Array.isArray(items)
    ? items
        .map((it) => String(it?.text || it?.content || "").trim())
        .filter((s) => s.length > 0)
    : [];
  const count = valid.length;
  const topText = (valid[0] || tr("Clipboard kosong", "Empty clipboard")).slice(0, 22);
  return {
    id: "clipboard",
    primaryText: topText || "Clipboard",
    secondaryText: tr(`${count} item`, `${count} items`),
    compactText: String(count),
    badgeText: String(count),
    items: valid.slice(0, 8).map((text, idx) => ({
      id: String(idx),
      title: text,
    })),
  };
}

function buildWaterSnapshot(): SidecarModuleSnapshot {
  const data = loadWaterData();
  const dayStartHour = data.settings.dayStartHour ?? 3;
  const today = getLogicalDateKey(Date.now(), dayStartHour);
  const todayRecords = data.records.filter(
    (r) => getLogicalDateKey(r.timestamp, dayStartHour) === today
  );
  const ml = todayRecords.reduce(
    (acc, r) => acc + (Number.isFinite(r.amountMl) ? r.amountMl : 0),
    0
  );
  const goal = Math.max(250, data.settings.dailyTargetMl || 3000);
  const rawRatio = Math.max(0, Math.min(1, ml / goal));
  const displayPct = Math.round(rawRatio * 100);
  return {
    id: "water_tracker",
    primaryText: `${(ml / 1000).toFixed(1)}L / ${(goal / 1000).toFixed(1)}L`,
    secondaryText: `${displayPct}% target`,
    compactText: `${displayPct}%`,
    progress: ml > 0 ? Math.max(0.05, rawRatio) : 0,
    active: ml >= goal,
    activeIndex: Math.round(ml),
    totalCount: Math.round(goal),
  };
}

function buildCalendarSnapshot(): SidecarModuleSnapshot {
  const now = new Date();
  const isId = getLanguage() === "id";
  const days = isId
    ? ["Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu"]
    : ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
  const months = isId
    ? ["Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"]
    : ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
  return {
    id: "kalender_mini",
    primaryText: days[now.getDay()],
    secondaryText: isId
      ? `${now.getDate()} ${months[now.getMonth()]} ${now.getFullYear()}`
      : `${months[now.getMonth()]} ${now.getDate()}, ${now.getFullYear()}`,
    compactText: String(now.getDate()).padStart(2, "0"),
  };
}

function buildStreakSnapshot(): SidecarModuleSnapshot {
  const rec = parseHabitStreakRecord(safeJsonParse(HABIT_STREAK_STORAGE_KEY), tr("Kebiasaan", "Habit"));
  const today = getLocalDateKey(new Date());
  const doneToday = rec.lastCheckedDate === today;
  return {
    id: "streak_kebiasaan",
    primaryText: tr(`${rec.count} Hari`, `${rec.count} Days`),
    secondaryText: rec.title,
    compactText: tr(`${rec.count}h`, `${rec.count}d`),
    activeIndex: Math.min(7, rec.count),
    active: doneToday,
    items: [
      {
        id: "primary_habit",
        title: rec.title,
        sub: String(rec.count),
        done: doneToday,
      },
    ],
  };
}

function buildCountdownSnapshot(): SidecarModuleSnapshot | null {
  const raw = safeJsonParse<Array<{ title?: string; targetDate?: string }> | { title?: string; targetDate?: string }>("gili_countdown_v1");
  const first = Array.isArray(raw) ? raw[0] : raw;
  if (!first?.targetDate) {
    // Do not overwrite native C++ sidecar Countdown when localStorage has no legacy entry
    return null;
  }
  const m = first.targetDate.match(/^(\d{4})-(\d{2})-(\d{2})$/);
  const targetMs = m
    ? new Date(Number(m[1]), Number(m[2]) - 1, Number(m[3])).getTime()
    : new Date(first.targetDate).getTime();
  if (!Number.isFinite(targetMs)) return null;
  const now = new Date();
  const todayMs = new Date(now.getFullYear(), now.getMonth(), now.getDate()).getTime();
  const diffDays = Math.round((targetMs - todayMs) / 86400000);
  const prefix = tr("H-", "D-");
  const label = diffDays > 0
    ? `${prefix}${diffDays}`
    : diffDays === 0
      ? tr("Hari H", "Today")
      : `+${Math.abs(diffDays)}${tr("h", "d")}`;
  return {
    id: "hitung_mundur",
    primaryText: label,
    secondaryText: (first.title || "Target").slice(0, 20),
    compactText: label,
    progress: diffDays <= 0 ? 1 : Math.max(0.08, Math.min(1, 1 - diffDays / 60)),
  };
}

function buildWeatherAndAqiSnapshots(): SidecarModuleSnapshot[] {
  const out: SidecarModuleSnapshot[] = [];
  const cached = safeJsonParse<{ temp?: number; tempC?: number; condition?: string; city?: string }>("gili_weather_cache_v3")
    ?? getCachedWeather();
  if (cached) {
    const tempVal = typeof (cached as any).tempC === "number"
      ? (cached as any).tempC
      : typeof (cached as any).temp === "number"
      ? (cached as any).temp
      : null;
    if (tempVal !== null) {
      const rawCond = String((cached as any).condition || (cached as any).city || tr("Cerah", "Clear"));
      const condStr = translateWeatherCond(rawCond);
      const cl = rawCond.toLowerCase();
      const iconIdx = cl.includes("hujan") || cl.includes("rain") || cl.includes("badai") || cl.includes("gerimis") || cl.includes("drizzle")
        ? 2
        : cl.includes("cerah") || cl.includes("clear") || cl.includes("sun")
        ? 0
        : 1;
      out.push({
        id: "cuaca",
        primaryText: `${Math.round(tempVal)}°`,
        secondaryText: condStr.slice(0, 18),
        compactText: `${Math.round(tempVal)}°`,
        activeIndex: iconIdx,
      });
    }
  }
  const aqi = safeJsonParse<{ aqi?: number; label?: string; category?: string }>("gili_aqi_cache_v2");
  if (aqi && typeof aqi.aqi === "number") {
    const aqiVal = Math.round(aqi.aqi);
    const lbl = aqiVal <= 50 ? tr("Baik", "Good") : aqiVal <= 100 ? tr("Sedang", "Moderate") : tr("Tidak Sehat", "Unhealthy");
    out.push({
      id: "kualitas_udara",
      primaryText: `AQI ${aqiVal} · ${lbl}`,
      secondaryText: lbl,
      compactText: String(aqiVal),
      progress: Math.max(0.05, Math.min(1, aqiVal / 200)),
    });
  }
  return out;
}

function buildPrayerSnapshot(): SidecarModuleSnapshot | null {
  const sched = safeJsonParse<{ timings?: Record<string, string> }>(PRAYER_SCHEDULE_CACHE_KEY)
    ?? safeJsonParse<{ timings?: Record<string, string> }>("gili_prayer_cache_v2");
  const timings = sched?.timings;
  if (!timings) return null;
  const isId = getLanguage() === "id";
  const order: Array<[string, string]> = isId
    ? [
        ["Fajr", "Subuh"],
        ["Dhuhr", "Dzuhur"],
        ["Asr", "Ashar"],
        ["Maghrib", "Maghrib"],
        ["Isha", "Isya"],
      ]
    : [
        ["Fajr", "Fajr"],
        ["Dhuhr", "Dhuhr"],
        ["Asr", "Asr"],
        ["Maghrib", "Maghrib"],
        ["Isha", "Isha"],
      ];
  const hrUnit = isId ? "j" : "h";
  const now = new Date();
  const nowMin = now.getHours() * 60 + now.getMinutes();
  for (const [key, label] of order) {
    const tStr = timings[key];
    if (!tStr) continue;
    const [hh, mm] = tStr.split(":").map((x) => parseInt(x, 10));
    if (!Number.isFinite(hh) || !Number.isFinite(mm)) continue;
    const targetMin = hh * 60 + mm;
    if (targetMin >= nowMin) {
      const diff = targetMin - nowMin;
      const dh = Math.floor(diff / 60);
      const dm = diff % 60;
      const cd = dh > 0 ? `${dh}${hrUnit} ${dm}m` : `${dm}m`;
      return {
        id: "waktu_sholat",
        primaryText: `${label} ${String(hh).padStart(2, "0")}:${String(mm).padStart(2, "0")}`,
        secondaryText: cd,
        compactText: `${String(hh).padStart(2, "0")}:${String(mm).padStart(2, "0")}`,
      };
    }
  }
  // Wrap after Isya to tomorrow's Fajr
  const fajr = timings["Fajr"];
  if (fajr) {
    const [hh, mm] = fajr.split(":").map((x) => parseInt(x, 10));
    if (Number.isFinite(hh) && Number.isFinite(mm)) {
      const diff = 24 * 60 - nowMin + hh * 60 + mm;
      const dh = Math.floor(diff / 60);
      const dm = diff % 60;
      return {
        id: "waktu_sholat",
        primaryText: `${isId ? "Subuh" : "Fajr"} ${String(hh).padStart(2, "0")}:${String(mm).padStart(2, "0")}`,
        secondaryText: `${dh}${hrUnit} ${dm}m`,
        compactText: `${String(hh).padStart(2, "0")}:${String(mm).padStart(2, "0")}`,
      };
    }
  }
  return null;
}

export function collectLocalStatefulSnapshots(): {
  snapshots: SidecarModuleSnapshot[];
  pomodoroRunning: boolean;
} {
  const pomo = buildPomodoroSnapshot();
  const snapshots: SidecarModuleSnapshot[] = [
    buildEventsSnapshot(),
    buildTodoSnapshot(),
    pomo.snap,
    buildQuickNoteSnapshot(),
    buildClipboardSnapshot(),
    buildWaterSnapshot(),
    buildCalendarSnapshot(),
    buildStreakSnapshot(),
    ...buildWeatherAndAqiSnapshots(),
  ];

  const countdown = buildCountdownSnapshot();
  if (countdown) snapshots.push(countdown);

  const prayer = buildPrayerSnapshot();
  if (prayer) snapshots.push(prayer);

  const launcher = safeJsonParse<unknown[]>("gili_launcher_history_v1");
  if (Array.isArray(launcher)) {
    snapshots.push({
      id: "peluncur_cepat",
      primaryText: tr("Peluncur", "Launcher"),
      secondaryText: tr(`${launcher.length} pintasan`, `${launcher.length} shortcuts`),
      compactText: String(launcher.length),
    });
  }

  const classes = safeJsonParse<Array<{ subject?: string; time?: string; room?: string }>>("gili_class_schedule_v1");
  if (Array.isArray(classes) && classes.length > 0) {
    const c = classes[0];
    snapshots.push({
      id: "jadwal_kelas",
      primaryText: (c.subject || tr("Jadwal Kelas", "Class Schedule")).slice(0, 22),
      secondaryText: [c.time, c.room].filter(Boolean).join(" · ") || tr(`${classes.length} jadwal`, `${classes.length} classes`),
      compactText: c.time?.slice(0, 5) || String(classes.length),
    });
  }

  const snippets = safeJsonParse<unknown[]>("gili_text_snippets_v1");
  if (Array.isArray(snippets)) {
    snapshots.push({
      id: "text_snippet",
      primaryText: `${snippets.length} ${tr("Snippet", "Snippets")}`,
      secondaryText: tr("Klik untuk salin", "Click to copy"),
      compactText: "</>",
    });
  }

  const shelfFiles = getInitialShelfFiles();
  snapshots.push({
    id: "drop_zone_mini",
    primaryText: "Drop Zone",
    secondaryText: tr(`${shelfFiles.length} file`, `${shelfFiles.length} files`),
    compactText: String(shelfFiles.length),
    items: shelfFiles.slice(0, 12).map((f) => ({
      id: f.id,
      title: f.name,
      sub: f.path,
    })),
  });

  const quote = safeJsonParse<{ text?: string; author?: string }>("gili_quote_daily_v1");
  if (quote?.text) {
    snapshots.push({
      id: "kutipan_harian",
      primaryText: quote.text.slice(0, 48),
      secondaryText: quote.author || "",
      compactText: "“",
    });
  }

  const ambient = safeJsonParse<{
    modeIdx?: number;
    volume?: number;
    activeSound?: string;
    playing?: boolean;
  }>("gili_ambient_prefs_v1");
  if (ambient) {
    const presetLabels: Array<[string, string]> = [
      ["Hujan", "Rain"],
      ["Kafe", "Cafe"],
      ["Ombak", "Waves"],
      ["Api Unggun", "Fireplace"],
    ];
    const presetIdx =
      typeof ambient.modeIdx === "number" &&
      ambient.modeIdx >= 0 &&
      ambient.modeIdx < presetLabels.length
        ? ambient.modeIdx
        : 0;
    const presetName = tr(presetLabels[presetIdx][0], presetLabels[presetIdx][1]);
    const volPct =
      typeof ambient.volume === "number"
        ? Math.round(Math.max(0, Math.min(1, ambient.volume)) * 100)
        : null;
    snapshots.push({
      id: "suara_ambient",
      primaryText: ambient.activeSound || presetName,
      secondaryText: ambient.playing
        ? tr("Diputar", "Playing")
        : volPct !== null
        ? `${volPct}%`
        : tr("Siap", "Ready"),
      compactText: ambient.playing ? "ON" : volPct !== null ? `${volPct}%` : "OFF",
      active: Boolean(ambient.playing),
    });
  }

  const mood = safeJsonParse<{
    date?: string;
    dateKey?: string;
    label?: string;
    mood?: number | string;
  }>("gili_mood_daily_v2");
  if (mood) {
    const moodDate = mood.date || mood.dateKey;
    const isTodayMood = !moodDate || moodDate === getLocalDateKey();
    if (isTodayMood) {
      const moodLabels: Array<[string, string]> = [
        ["Berat", "Heavy"],
        ["Kurang", "Low"],
        ["Biasa", "Okay"],
        ["Baik", "Good"],
        ["Hebat", "Great"],
      ];
      let resolvedLabel = mood.label || "";
      if (!resolvedLabel && typeof mood.mood === "number" && mood.mood >= 0 && mood.mood < moodLabels.length) {
        resolvedLabel = tr(moodLabels[mood.mood][0], moodLabels[mood.mood][1]);
      } else if (!resolvedLabel && typeof mood.mood === "string" && mood.mood.trim()) {
        resolvedLabel = mood.mood.trim();
      }
      if (resolvedLabel) {
        snapshots.push({
          id: "check_in_mood",
          primaryText: resolvedLabel,
          secondaryText: tr("Mood hari ini", "Today's mood"),
          compactText: resolvedLabel,
          active: true,
        });
      }
    }
  }

  const eye = safeJsonParse<{
    mode?: "work" | "break";
    secondsLeft?: number;
    totalSeconds?: number;
    isRunning?: boolean;
    endAtMs?: number | null;
    remainingSec?: number;
    intervalMin?: number;
    running?: boolean;
  }>("gili_eye_rest_v2");
  if (eye) {
    const running = Boolean(eye.isRunning ?? eye.running);
    const rawRemSec =
      running && typeof eye.endAtMs === "number"
        ? Math.max(0, Math.ceil((eye.endAtMs - Date.now()) / 1000))
        : typeof eye.secondsLeft === "number"
        ? eye.secondsLeft
        : typeof eye.remainingSec === "number"
        ? eye.remainingSec
        : null;
    if (rawRemSec !== null) {
      const total = Math.max(20, eye.totalSeconds || (eye.intervalMin || 20) * 60);
      const isBreak = eye.mode === "break";
      const remMin = Math.max(1, Math.ceil(rawRemSec / 60));
      snapshots.push({
        id: "istirahat_mata",
        primaryText: isBreak
          ? tr(`Istirahat ${rawRemSec}d`, `Break ${rawRemSec}s`)
          : tr(`${remMin}m lagi`, `${remMin}m left`),
        secondaryText: "20-20-20",
        compactText: isBreak ? `${rawRemSec}s` : `${remMin}m`,
        progress: Math.max(0.05, Math.min(1, rawRemSec / total)),
        active: running,
      });
    }
  }

  return { snapshots, pomodoroRunning: pomo.isRunning };
}

export async function collectAsyncOsModuleSnapshots(
  enabledIds: Set<string>
): Promise<SidecarModuleSnapshot[]> {
  const out: SidecarModuleSnapshot[] = [];

  if (enabledIds.has("desktop_virtual")) {
    try {
      const info = await invoke<{ count?: number; current?: number; names?: string[] }>("get_virtual_desktop_state");
      if (info && typeof info.count === "number") {
        const count = Math.max(1, info.count);
        const idx = Math.max(0, Math.min(count - 1, (info.current ?? 1) - 1));
        const deskName = info.names?.[idx] || `Desktop ${idx + 1}`;
        out.push({
          id: "desktop_virtual",
          primaryText: deskName,
          secondaryText: `${idx + 1} / ${count}`,
          compactText: String(idx + 1),
          activeIndex: idx,
          totalCount: count,
        });
      }
    } catch {}
  }

  if (enabledIds.has("mixer_suara")) {
    try {
      const [masterRaw, sessions] = await Promise.all([
        invoke<number>("get_master_volume").catch(() => 0.72),
        invoke<Array<{ volume?: number; muted?: boolean; name?: string }>>("get_audio_sessions"),
      ]);
      if (Array.isArray(sessions)) {
        const masterVol = Math.max(0, Math.min(1, Number.isFinite(masterRaw) ? masterRaw : 0.72));
        const isSys = (name?: string) => {
          const low = (name ?? "").toLowerCase();
          return !low || low.includes("audiosrv") || low.includes("system sounds") || low === "system";
        };
        const sorted = [...sessions].sort((a, b) => Number(isSys(a.name)) - Number(isSys(b.name)));
        const appLevels = sorted.map((s) => (s.muted ? 0 : Math.max(0, Math.min(1, s.volume ?? 0.5))));
        const appBars = appLevels.slice(0, 4);
        if (appLevels.length > 4) {
          const extraReduced = appLevels.slice(4).filter((v) => v < 0.99);
          let exIdx = 0;
          for (let slot = appBars.length - 1; slot >= 0 && exIdx < extraReduced.length; slot--) {
            if (appBars[slot] >= 0.99) {
              appBars[slot] = extraReduced[exIdx++];
            }
          }
        }
        const bars = [masterVol, ...appBars];
        out.push({
          id: "mixer_suara",
          primaryText: "Mixer",
          secondaryText: tr(`${sessions.length} aplikasi`, `${sessions.length} apps`),
          compactText: String(sessions.length),
          progress: masterVol,
          active: masterVol > 0.005,
          bars,
        });
      }
    } catch {}
  }

  if (enabledIds.has("baterai_perangkat")) {
    try {
      const bt = await invoke<{ devices?: Array<{ name?: string; battery?: number; connected?: boolean }> }>("get_bluetooth_status");
      const withBat = (bt?.devices ?? []).filter((d) => typeof d.battery === "number" && d.battery >= 0);
      if (withBat.length > 0) {
        out.push({
          id: "baterai_perangkat",
          primaryText: withBat[0].name || "Bluetooth",
          secondaryText: tr(`${withBat.length} perangkat`, `${withBat.length} devices`),
          compactText: `${Math.round(withBat[0].battery!)}%`,
          progress: Math.max(0.05, Math.min(1, withBat[0].battery! / 100)),
          bars: withBat.slice(0, 3).map((d) => Math.max(0.05, Math.min(1, d.battery! / 100))),
          totalCount: withBat.length,
          active: true,
          items: withBat.slice(0, 4).map((d, idx) => ({
            id: String(idx),
            title: d.name || tr(`Perangkat Bluetooth #${idx + 1}`, `Bluetooth Device #${idx + 1}`),
            sub: `${Math.round(d.battery!)}%`,
          })),
        });
      } else {
        out.push({
          id: "baterai_perangkat",
          primaryText: "Bluetooth",
          secondaryText: tr("Tidak terhubung", "Disconnected"),
          compactText: "--",
          progress: 0,
          bars: [],
          totalCount: 0,
          active: false,
          items: [],
        });
      }
    } catch {
      out.push({
        id: "baterai_perangkat",
        primaryText: "Bluetooth",
        secondaryText: tr("Tidak terhubung", "Disconnected"),
        compactText: "--",
        progress: 0,
        bars: [],
        totalCount: 0,
        active: false,
        items: [],
      });
    }
  }

  if (enabledIds.has("hotspot_vpn")) {
    try {
      const hs = await invoke<boolean>("get_hotspot_status");
      out.push({
        id: "hotspot_vpn",
        primaryText: hs ? "Hotspot" : "VPN",
        secondaryText: hs ? tr("Aktif", "Active") : tr("Siaga", "Standby"),
        compactText: hs ? "ON" : "VPN",
        active: Boolean(hs),
      });
    } catch {}
  }

  return out;
}

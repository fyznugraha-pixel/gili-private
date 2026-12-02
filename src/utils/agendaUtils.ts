export interface LocalAgendaEvent {
  id: string;
  title: string;
  time: string;
  date?: string | null;
}

export interface SyncedIcalEvent {
  id: string;
  title: string;
  time: string;
  date_key?: string | null;
}

export interface UnifiedAgendaEvent {
  id: string;
  title: string;
  time: string;
  dateKey: string | null;
  source: "local" | "ical";
}

export function formatLocalDateKey(now: Date): string {
  const y = now.getFullYear();
  const m = String(now.getMonth() + 1).padStart(2, "0");
  const d = String(now.getDate()).padStart(2, "0");
  return `${y}-${m}-${d}`;
}

function parseDateKey(dateKey?: string | null): Date | null {
  if (!dateKey || typeof dateKey !== "string") return null;
  const parts = dateKey.trim().split("-").map(Number);
  if (
    parts.length !== 3 ||
    parts.some((n) => !Number.isFinite(n)) ||
    parts[1] < 1 ||
    parts[1] > 12 ||
    parts[2] < 1 ||
    parts[2] > 31
  ) {
    return null;
  }
  return new Date(parts[0], parts[1] - 1, parts[2], 0, 0, 0, 0);
}

export function getAgendaEventMinutesDiff(
  ev: Pick<UnifiedAgendaEvent, "time" | "dateKey" | "source">,
  now: Date
): number {
  const todayKey = formatLocalDateKey(now);

  if (ev.time === "all_day") {
    const targetDay = parseDateKey(ev.dateKey) ?? parseDateKey(todayKey)!;
    const todayMidnight = parseDateKey(todayKey)!;
    const dayDiff = Math.round(
      (targetDay.getTime() - todayMidnight.getTime()) / 86_400_000
    );
    if (dayDiff < 0) return -99999;
    if (dayDiff === 0) {
      // Timed events remaining today sort before same-day all-day events,
      // while today's all-day event still precedes any tomorrow event.
      const endOfToday = new Date(
        todayMidnight.getFullYear(),
        todayMidnight.getMonth(),
        todayMidnight.getDate(),
        23,
        59,
        0,
        0
      );
      return Math.max(0, Math.round((endOfToday.getTime() - now.getTime()) / 60_000));
    }
    const targetMidnight = new Date(
      targetDay.getFullYear(),
      targetDay.getMonth(),
      targetDay.getDate(),
      0,
      0,
      0,
      0
    );
    return Math.round((targetMidnight.getTime() - now.getTime()) / 60_000);
  }

  const timeParts = ev.time.split(":").map(Number);
  if (
    timeParts.length !== 2 ||
    !Number.isFinite(timeParts[0]) ||
    !Number.isFinite(timeParts[1])
  ) {
    return 99999;
  }

  const parsedDate = parseDateKey(ev.dateKey);
  if (parsedDate) {
    parsedDate.setHours(timeParts[0], timeParts[1], 0, 0);
    return Math.round((parsedDate.getTime() - now.getTime()) / 60_000);
  }

  const target = new Date(now);
  target.setHours(timeParts[0], timeParts[1], 0, 0);
  let diffMin = Math.round((target.getTime() - now.getTime()) / 60_000);
  if (ev.source === "local" && diffMin < -30) {
    diffMin += 24 * 60;
  }
  return diffMin;
}

export function mergeUpcomingAgendaEvents(
  localEvents: LocalAgendaEvent[],
  icalEvents: SyncedIcalEvent[],
  now: Date,
  options: { hasStoredLocal: boolean; icalConfigured?: boolean }
): UnifiedAgendaEvent[] {
  const todayKey = formatLocalDateKey(now);
  const filteredLocal =
    !options.hasStoredLocal && (options.icalConfigured || icalEvents.length > 0)
      ? localEvents.filter((ev) => ev.id !== "ev_1" && ev.id !== "ev_2")
      : localEvents;

  const unified: UnifiedAgendaEvent[] = [];

  for (const ev of filteredLocal) {
    const item: UnifiedAgendaEvent = {
      id: ev.id,
      title: ev.title,
      time: ev.time,
      dateKey: typeof ev.date === "string" && ev.date.trim() ? ev.date : null,
      source: "local",
    };
    if (item.dateKey && item.dateKey < todayKey) continue;
    if (item.dateKey && getAgendaEventMinutesDiff(item, now) < -30) continue;
    unified.push(item);
  }

  for (const ev of icalEvents) {
    const dk = typeof ev.date_key === "string" && ev.date_key.trim() ? ev.date_key : null;
    if (dk && dk < todayKey) continue;
    const item: UnifiedAgendaEvent = {
      id: ev.id,
      title: ev.title,
      time: ev.time,
      dateKey: dk,
      source: "ical",
    };
    if (getAgendaEventMinutesDiff(item, now) < -30) continue;
    unified.push(item);
  }

  return unified.sort(
    (a, b) => getAgendaEventMinutesDiff(a, now) - getAgendaEventMinutesDiff(b, now)
  );
}

export function formatAgendaCountdown(
  ev: Pick<UnifiedAgendaEvent, "time" | "dateKey" | "source"> | null,
  now: Date,
  lang: "id" | "en"
): { short: string; full: string; badgeTime: string } {
  const isEn = lang === "en";
  if (!ev || ev.time === "--:--") {
    return {
      short: "--",
      full: isEn ? "Empty" : "Kosong",
      badgeTime: "--:--",
    };
  }

  const todayKey = formatLocalDateKey(now);
  const targetDay = parseDateKey(ev.dateKey);
  const todayMidnight = parseDateKey(todayKey)!;
  const dayDiff = targetDay
    ? Math.round((targetDay.getTime() - todayMidnight.getTime()) / 86_400_000)
    : 0;

  if (ev.time === "all_day") {
    if (dayDiff <= 0) {
      return {
        short: isEn ? "All" : "1hr",
        full: isEn ? "Today · All day" : "Hari ini · Seharian",
        badgeTime: isEn ? "All day" : "Seharian",
      };
    }
    if (dayDiff === 1) {
      return {
        short: isEn ? "1d" : "1h",
        full: isEn ? "Tomorrow · All day" : "Besok · Seharian",
        badgeTime: isEn ? "Tmrw" : "Besok",
      };
    }
    const shortDate = targetDay!.toLocaleDateString(isEn ? "en-US" : "id-ID", {
      day: "numeric",
      month: "short",
    });
    return {
      short: isEn ? `${dayDiff}d` : `${dayDiff}h`,
      full: `${shortDate} · ${isEn ? "All day" : "Seharian"}`,
      badgeTime: shortDate,
    };
  }

  if (dayDiff >= 2 && targetDay) {
    const shortDate = targetDay.toLocaleDateString(isEn ? "en-US" : "id-ID", {
      day: "numeric",
      month: "short",
    });
    return {
      short: isEn ? `${dayDiff}d` : `${dayDiff}h`,
      full: `${shortDate} · ${ev.time}`,
      badgeTime: `${shortDate} ${ev.time}`,
    };
  }

  if (dayDiff === 1) {
    return {
      short: isEn ? "1d" : "1h",
      full: `${isEn ? "Tomorrow" : "Besok"} · ${ev.time}`,
      badgeTime: `${isEn ? "Tmrw" : "Besok"} ${ev.time}`,
    };
  }

  const diffMin = getAgendaEventMinutesDiff(ev, now);
  if (!Number.isFinite(diffMin) || diffMin >= 99999 || diffMin < -30) {
    return {
      short: "--",
      full: ev.time,
      badgeTime: ev.time,
    };
  }
  if (diffMin <= 0 && diffMin >= -30) {
    return {
      short: isEn ? "Now" : "Skrg",
      full: `${ev.time} · ${isEn ? "Ongoing" : "Berlangsung"}`,
      badgeTime: ev.time,
    };
  }

  if (diffMin < 60) {
    return {
      short: `${diffMin}m`,
      full: `${ev.time} · ${diffMin} ${isEn ? "min" : "mnt"}`,
      badgeTime: ev.time,
    };
  }

  const h = Math.floor(diffMin / 60);
  const m = diffMin % 60;
  const hUnit = isEn ? "h" : "j";
  return {
    short: `${h}${hUnit}`,
    full: `${ev.time} · ${h}${hUnit} ${m > 0 ? `${m}m` : ""}`.trim(),
    badgeTime: ev.time,
  };
}

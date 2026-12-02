import React, { useState, useRef, useEffect } from "react";
import { Plus, Check } from "lucide-react";
import { listen } from "@tauri-apps/api/event";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { useMinuteTick } from "../../utils/dateTime";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import {
  getWidgetIcalSnapshot,
  syncFrontendWidgetMirror,
  WidgetIcalSnapshot,
} from "../../services/desktopWidgetsService";
import {
  formatAgendaCountdown,
  LocalAgendaEvent,
  mergeUpcomingAgendaEvents,
} from "../../utils/agendaUtils";
import { Tooltip } from "../../components/ui/Tooltip";
import { IosFancyTrigger } from "./IosFancyCard";
import { IosCalendarDotMatrix } from "./iosFancyVisuals";
import { EventIcalSyncBar } from "./EventIcalSyncBar";

const STORAGE_KEY = "gili_navbar_events_v1";
const EMPTY_ICAL_SNAPSHOT: WidgetIcalSnapshot = {
  configured: false,
  events: [],
  synced_count: 0,
  updated_label: "",
  error: null,
};

export const EventNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const now = useMinuteTick(30000);
  const hasStoredLocalRef = useRef<boolean>(false);

  const [events, setEvents] = useState<LocalAgendaEvent[]>(() => {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (raw !== null) {
        hasStoredLocalRef.current = true;
        const parsed = JSON.parse(raw);
        if (Array.isArray(parsed)) return parsed;
      }
    } catch {}
    return [
      { id: "ev_1", title: tx(lang, "Team sync", "Rapat tim"), time: "14:00" },
      { id: "ev_2", title: tx(lang, "Sprint review", "Review sprint"), time: "16:30" },
    ];
  });

  const [icalSnap, setIcalSnap] = useState<WidgetIcalSnapshot>(EMPTY_ICAL_SNAPSHOT);
  const [newTitle, setNewTitle] = useState("");
  const [newTime, setNewTime] = useState("15:00");

  useEffect(() => {
    let disposed = false;

    const loadInitial = async () => {
      try {
        const snap = await getWidgetIcalSnapshot(false);
        if (!disposed && snap) setIcalSnap(snap);
      } catch {}
    };
    void loadInitial();

    let unsub: (() => void) | null = null;
    listen<WidgetIcalSnapshot>("widget-ical-updated", (ev) => {
      if (!disposed && ev.payload) {
        setIcalSnap(ev.payload);
      }
    })
      .then((fn) => {
        if (disposed) fn();
        else unsub = fn;
      })
      .catch(() => {});

    const refreshInterval = window.setInterval(() => {
      getWidgetIcalSnapshot(true)
        .then((snap) => {
          if (!disposed && snap) setIcalSnap(snap);
        })
        .catch(() => {});
    }, 600_000);

    return () => {
      disposed = true;
      window.clearInterval(refreshInterval);
      if (unsub) unsub();
    };
  }, []);

  const saveEvents = (next: LocalAgendaEvent[]) => {
    hasStoredLocalRef.current = true;
    setEvents(next);
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(next));
    } catch {}
    syncFrontendWidgetMirror().catch(() => {});
  };

  const sortedByUpcoming = mergeUpcomingAgendaEvents(
    events,
    icalSnap.events || [],
    now,
    {
      hasStoredLocal: hasStoredLocalRef.current,
      icalConfigured: icalSnap.configured,
    }
  );
  const activeEvent = sortedByUpcoming[0] ?? {
    id: "none",
    title: tx(lang, "No events", "Tidak ada acara"),
    time: "--:--",
    dateKey: null,
    source: "local" as const,
  };

  const cd = formatAgendaCountdown(sortedByUpcoming[0] ?? null, now, lang);

  const handleAddEvent = (e: React.FormEvent) => {
    e.preventDefault();
    const trimmed = newTitle.trim();
    if (!trimmed) return;
    const baseLocal =
      !hasStoredLocalRef.current && (icalSnap.configured || icalSnap.events.length > 0)
        ? []
        : events;
    const next = [
      ...baseLocal,
      { id: `ev_${Date.now()}`, title: trimmed, time: newTime || "14:00" },
    ].sort((a, b) => a.time.localeCompare(b.time));
    saveEvents(next);
    setNewTitle("");
  };

  const handleRemoveEvent = (id: string) => {
    saveEvents(events.filter((ev) => ev.id !== id));
  };

  const handleToggle = () => {
    if (!isOpen) {
      getWidgetIcalSnapshot(false)
        .then((snap) => {
          if (snap) setIcalSnap(snap);
        })
        .catch(() => {});
    }
    setIsOpen((v) => !v);
  };

  return (
    <>
      <Tooltip
        content={`${activeEvent.title} (${cd.full})`}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="acara_berikutnya"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={tx(
            lang,
            `Next event: ${activeEvent.title} (${cd.full})`,
            `Acara berikutnya: ${activeEvent.title} (${cd.full})`
          )}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
          backdrop={
            isCompact ? (
              <span className="absolute inset-0 flex items-center justify-center opacity-35">
                <IosCalendarDotMatrix activeIndex={5} />
              </span>
            ) : null
          }
        >
          {isCompact ? (
            <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
              <span className="text-[10.5px] font-bold text-white tabular-nums">
                {sortedByUpcoming.length > 0 ? cd.short : "--"}
              </span>
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2.5 min-w-0">
              <span className="w-[3.5px] h-[22px] rounded-full bg-[#38bdf8] shrink-0" />
              <span className="flex flex-col leading-[1.15] min-w-0 max-w-[115px] text-left">
                <span className="text-[11.5px] font-bold text-white truncate">
                  {activeEvent.title}
                </span>
                <span className="text-[9.5px] font-medium text-sky-100/85 truncate tabular-nums">
                  {cd.full}
                </span>
              </span>
              <IosCalendarDotMatrix activeIndex={5} />
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Next Event", "Acara Berikutnya")}
        moduleId="acara_berikutnya"
        currentView={view}
        config={config}
        width={296}
        needsKeyboardFocus={true}
      >
        <div className="flex flex-col gap-2.5">
          <EventIcalSyncBar
            lang={lang}
            isLight={isLight}
            icalSnap={icalSnap}
            onSnapshotChange={setIcalSnap}
          />

          <div className="flex flex-col gap-1.5 max-h-[160px] overflow-y-auto pr-0.5">
            {sortedByUpcoming.length === 0 ? (
              <div className="text-[11px] text-zinc-400 py-3 text-center">
                {tx(lang, "No upcoming events.", "Belum ada jadwal acara terdekat.")}
              </div>
            ) : (
              sortedByUpcoming.map((ev) => {
                const rowTiming = formatAgendaCountdown(ev, now, lang);
                return (
                  <div
                    key={`${ev.source}:${ev.id}`}
                    className={`w-full min-w-0 flex items-center justify-between gap-2 px-2.5 py-1.5 rounded-[9px] border ${
                      ev.id === activeEvent.id && ev.source === activeEvent.source
                        ? "bg-[#3882F6]/15 border-[#3882F6]/30"
                        : "bg-white/[0.04] border-white/[0.08]"
                    }`}
                  >
                    <div className="flex items-center gap-2 min-w-0 flex-1">
                      <span className="text-[10.5px] font-mono font-bold text-[#60a5fa] shrink-0">
                        {rowTiming.badgeTime}
                      </span>
                      <span className="text-[11.5px] text-zinc-100 truncate">
                        {ev.title}
                      </span>
                    </div>
                    {ev.source === "ical" ? (
                      <span className="px-1.5 py-0.5 rounded text-[9px] font-semibold bg-emerald-500/15 border border-emerald-400/25 text-emerald-300 shrink-0">
                        GCal
                      </span>
                    ) : (
                      <Tooltip content={tx(lang, "Done / Remove", "Selesai / Hapus")} side="top" isLightMode={isLight}>
                        <button
                          type="button"
                          onClick={() => handleRemoveEvent(ev.id)}
                          aria-label={tx(lang, `Remove ${ev.title}`, `Hapus ${ev.title}`)}
                          className={`text-zinc-300 hover:text-emerald-400 transition-colors cursor-pointer shrink-0 rounded ${TRIGGER_FOCUS_RING}`}
                        >
                          <Check size={13} />
                        </button>
                      </Tooltip>
                    )}
                  </div>
                );
              })
            )}
          </div>

          <form
            onSubmit={handleAddEvent}
            className="flex items-center gap-1.5 pt-1 border-t border-white/[0.08]"
          >
            <input
              type="time"
              aria-label={tx(lang, "Event time", "Waktu acara")}
              value={newTime}
              onChange={(e) => setNewTime(e.target.value)}
              className={`w-[88px] shrink-0 h-7 px-1.5 rounded-[7px] bg-white/[0.06] border border-white/[0.12] text-[11px] text-white ${
                isLight ? "[color-scheme:light]" : "[color-scheme:dark]"
              } ${TRIGGER_FOCUS_RING}`}
            />
            <input
              type="text"
              value={newTitle}
              onChange={(e) => setNewTitle(e.target.value)}
              placeholder={tx(lang, "Add event...", "Tambah acara...")}
              className={`flex-1 min-w-0 h-7 px-2 rounded-[7px] bg-white/[0.06] border border-white/[0.12] text-[11px] text-white placeholder-zinc-400 ${TRIGGER_FOCUS_RING}`}
            />
            <Tooltip content={tx(lang, "Add event", "Tambah acara")} side="top" isLightMode={isLight}>
              <button
                type="submit"
                aria-label={tx(lang, "Add event", "Tambah acara")}
                className={`w-7 h-7 rounded-[7px] bg-[#3882F6] hover:bg-[#2563eb] text-[#ffffff] flex items-center justify-center transition-colors cursor-pointer shrink-0 ${TRIGGER_FOCUS_RING}`}
              >
                <Plus size={13} />
              </button>
            </Tooltip>
          </form>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

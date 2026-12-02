import React, { useState } from "react";
import { Calendar, Link2, Pencil, RefreshCw, ShieldCheck, Unlink } from "lucide-react";
import { Tooltip } from "../../components/ui/Tooltip";
import { Language } from "../../services/i18n";
import {
  clearWidgetIcalUrl,
  getWidgetIcalSnapshot,
  saveWidgetIcalUrl,
  WidgetIcalSnapshot,
} from "../../services/desktopWidgetsService";
import { tx } from "../../services/taskbarI18n";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";

interface EventIcalSyncBarProps {
  lang: Language;
  isLight: boolean;
  icalSnap: WidgetIcalSnapshot;
  onSnapshotChange: (next: WidgetIcalSnapshot) => void;
}

export const EventIcalSyncBar: React.FC<EventIcalSyncBarProps> = ({
  lang,
  isLight,
  icalSnap,
  onSnapshotChange,
}) => {
  const [editingUrl, setEditingUrl] = useState(false);
  const [urlInput, setUrlInput] = useState("");
  const [busy, setBusy] = useState(false);
  const [localError, setLocalError] = useState<string | null>(null);

  const showForm = !icalSnap.configured || editingUrl;

  const handleRefresh = async () => {
    if (busy) return;
    setBusy(true);
    setLocalError(null);
    try {
      const fresh = await getWidgetIcalSnapshot(true);
      onSnapshotChange(fresh);
    } catch (err) {
      setLocalError(String(err));
    } finally {
      setBusy(false);
    }
  };

  const handleSave = async (e: React.FormEvent) => {
    e.preventDefault();
    const trimmed = urlInput.trim();
    if (!trimmed || busy) return;
    setBusy(true);
    setLocalError(null);
    try {
      await saveWidgetIcalUrl(trimmed);
      const fresh = await getWidgetIcalSnapshot(false);
      onSnapshotChange(fresh);
      setUrlInput("");
      setEditingUrl(false);
    } catch (err) {
      setLocalError(String(err));
    } finally {
      setBusy(false);
    }
  };

  const handleDisconnect = async () => {
    if (busy) return;
    setBusy(true);
    setLocalError(null);
    try {
      await clearWidgetIcalUrl();
      setEditingUrl(false);
      onSnapshotChange({
        configured: false,
        events: [],
        synced_count: 0,
        updated_label: "",
        error: null,
      });
    } catch (err) {
      setLocalError(String(err));
    } finally {
      setBusy(false);
    }
  };

  const activeError = localError || icalSnap.error;

  return (
    <div className="flex flex-col gap-1.5 pb-2 border-b border-white/[0.08]">
      <div className="flex items-center justify-between gap-2">
        <div className="flex items-center gap-1.5 min-w-0">
          <Calendar
            size={12}
            className={`shrink-0 ${icalSnap.configured ? "text-emerald-400" : "text-sky-400"}`}
          />
          <span className="text-[10.5px] font-semibold text-zinc-200 truncate">
            {icalSnap.configured
              ? tx(
                  lang,
                  `Google Calendar · ${icalSnap.synced_count} synced`,
                  `Google Calendar · ${icalSnap.synced_count} jadwal`
                )
              : tx(lang, "Sync Google Calendar (.ics)", "Sinkron Google Calendar (.ics)")}
          </span>
        </div>

        {icalSnap.configured && (
          <div className="flex items-center gap-1 shrink-0">
            <Tooltip
              content={
                editingUrl
                  ? tx(lang, "Close URL form", "Tutup form URL")
                  : tx(lang, "Change iCal URL", "Ganti URL iCal")
              }
              side="top"
              isLightMode={isLight}
            >
              <button
                type="button"
                onClick={() => {
                  setLocalError(null);
                  setEditingUrl((v) => !v);
                }}
                aria-label={tx(lang, "Change iCal URL", "Ganti URL iCal")}
                className={`p-1 rounded-[6px] transition-colors cursor-pointer ${TRIGGER_FOCUS_RING} ${
                  editingUrl
                    ? "bg-[#3882F6]/25 text-[#93c5fd]"
                    : "bg-white/[0.06] hover:bg-white/[0.12] text-zinc-200"
                }`}
              >
                <Pencil size={11} />
              </button>
            </Tooltip>
            <Tooltip content={tx(lang, "Sync now", "Sinkron sekarang")} side="top" isLightMode={isLight}>
              <button
                type="button"
                onClick={handleRefresh}
                disabled={busy}
                aria-label={tx(lang, "Sync Google Calendar", "Sinkron Google Calendar")}
                className={`p-1 rounded-[6px] bg-white/[0.06] hover:bg-white/[0.12] text-zinc-200 transition-colors cursor-pointer disabled:opacity-50 ${TRIGGER_FOCUS_RING}`}
              >
                <RefreshCw size={11} className={busy ? "animate-spin" : ""} />
              </button>
            </Tooltip>
            <Tooltip content={tx(lang, "Disconnect", "Putuskan")} side="top" isLightMode={isLight}>
              <button
                type="button"
                onClick={handleDisconnect}
                disabled={busy}
                aria-label={tx(lang, "Disconnect Google Calendar", "Putuskan Google Calendar")}
                className={`p-1 rounded-[6px] bg-white/[0.06] hover:bg-rose-500/20 text-zinc-300 hover:text-rose-300 transition-colors cursor-pointer disabled:opacity-50 ${TRIGGER_FOCUS_RING}`}
              >
                <Unlink size={11} />
              </button>
            </Tooltip>
          </div>
        )}
      </div>

      {showForm && (
        <form
          onSubmit={handleSave}
          className="flex flex-col gap-1.5 p-2 rounded-[9px] bg-white/[0.04] border border-white/[0.08]"
        >
          <div className="flex items-center gap-1.5">
            <Link2 size={11} className="text-sky-400 shrink-0" />
            <span className="text-[10px] font-medium text-zinc-300 truncate">
              {icalSnap.configured
                ? tx(lang, "Replace Secret iCal URL", "Ganti URL Rahasia iCal")
                : tx(lang, "Paste Secret iCal URL (.ics)", "Tempel URL Rahasia iCal (.ics)")}
            </span>
          </div>
          <div className="flex items-center gap-1.5">
            <input
              type="password"
              value={urlInput}
              onChange={(e) => setUrlInput(e.target.value)}
              placeholder="https://calendar.google.com/calendar/ical/.../basic.ics"
              aria-label={tx(lang, "Secret iCal URL", "URL rahasia iCal")}
              className={`flex-1 min-w-0 h-7 px-2 rounded-[7px] border text-[10.5px] ${TRIGGER_FOCUS_RING} ${
                isLight
                  ? "bg-black/[0.05] border-black/15 text-zinc-900 placeholder-zinc-500"
                  : "bg-black/25 border-white/[0.12] text-white placeholder-zinc-400"
              }`}
            />
            <button
              type="submit"
              disabled={busy || !urlInput.trim()}
              className={`h-7 px-2.5 rounded-[7px] bg-[#3882F6] hover:bg-[#2563eb] disabled:opacity-50 text-[#ffffff] light-preserve-white text-[10.5px] font-semibold cursor-pointer shrink-0 ${TRIGGER_FOCUS_RING}`}
            >
              {busy ? "..." : tx(lang, "Save & Sync", "Simpan")}
            </button>
          </div>
          <span className="text-[9px] text-zinc-400 leading-tight">
            Google Calendar &gt; Settings &gt; [Calendar] &gt; Secret address in iCal format
          </span>
          <span
            className={`flex items-center gap-1 text-[9px] leading-tight ${
              isLight ? "text-emerald-700" : "text-emerald-300/80"
            }`}
          >
            <ShieldCheck size={10} className="shrink-0" />
            {tx(
              lang,
              "Stored encrypted & shared with Desktop Calendar widget",
              "Terenkripsi & otomatis sinkron dengan Widget Kalender Desktop"
            )}
          </span>
        </form>
      )}

      {activeError && (
        <div className="text-[10px] text-amber-300 leading-tight break-words">
          {activeError}
        </div>
      )}
    </div>
  );
};

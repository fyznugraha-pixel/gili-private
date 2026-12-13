import React, { useEffect, useState } from "react";
import { listen } from "@tauri-apps/api/event";
import { ShieldCheck } from "lucide-react";
import {
  clearWidgetFootballApiKey,
  getWidgetFootballStatus,
  saveWidgetFootballConfig,
  WidgetFootballStatus,
} from "../../../../services/desktopWidgetsService";
import { IosSelect } from "../../../ios/IosSelect";

interface FootballProviderPanelProps {
  isLightMode: boolean;
  isId: boolean;
  onFlash: (msg: string) => void;
}

const FOOTBALL_LEAGUES = [
  { value: "eng.1", label: "Premier League" },
  { value: "uefa.champions", label: "UEFA Champions League" },
  { value: "esp.1", label: "La Liga" },
  { value: "ita.1", label: "Serie A" },
  { value: "ger.1", label: "Bundesliga" },
  { value: "fra.1", label: "Ligue 1" },
  { value: "idn.1", label: "Liga 1 Indonesia" },
  { value: "all", label: "Top Leagues (EPL · UCL · La Liga)" },
];

export const FootballProviderPanel: React.FC<FootballProviderPanelProps> = ({
  isLightMode,
  isId,
  onFlash,
}) => {
  const [provider, setProvider] = useState("espn");
  const [league, setLeague] = useState("eng.1");
  const [favoriteTeam, setFavoriteTeam] = useState("");
  const [apiKey, setApiKey] = useState("");
  const [status, setStatus] = useState<WidgetFootballStatus | null>(null);
  const [saving, setSaving] = useState(false);

  useEffect(() => {
    let disposed = false;
    getWidgetFootballStatus()
      .then((s) => {
        if (disposed) return;
        setStatus(s);
        setProvider(s.provider || "espn");
        setLeague(s.league || "eng.1");
        setFavoriteTeam(s.favorite_team || "");
      })
      .catch(() => {});

    let unsub: (() => void) | null = null;
    listen<WidgetFootballStatus>("widget-football-updated", (ev) => {
      if (disposed || !ev.payload) return;
      setStatus(ev.payload);
    })
      .then((fn) => {
        if (disposed) fn();
        else unsub = fn;
      })
      .catch(() => {});

    return () => {
      disposed = true;
      if (unsub) unsub();
    };
  }, []);

  const needsApiKey = provider !== "espn";
  const providerOptions = [
    {
      value: "espn",
      label: isId ? "ESPN Publik (Gratis, Tanpa Key)" : "ESPN Public (Free, No Key)",
    },
    { value: "football_data", label: "football-data.org (BYOK)" },
    { value: "api_football", label: "API-Football (BYOK)" },
  ];

  const labelCls = `text-[11px] font-medium ${isLightMode ? "text-neutral-600" : "text-zinc-400"}`;
  const inputCls = `w-full px-2.5 py-1.5 rounded-[10px] text-[12px] outline-none border transition-colors ${
    isLightMode
      ? "bg-black/[0.03] border-black/[0.08] text-neutral-900 placeholder:text-neutral-400 focus:border-[#0a84ff]/50"
      : "bg-white/[0.04] border-white/[0.08] text-zinc-100 placeholder:text-zinc-500 focus:border-[#0a84ff]/60"
  }`;
  const primaryBtn =
    "px-3 py-1.5 rounded-[10px] text-[12px] font-semibold bg-[#0a84ff] text-white hover:bg-[#0070e0] disabled:opacity-50 transition-colors cursor-pointer shrink-0";
  const secondaryBtn = `px-2.5 py-1.5 rounded-[10px] text-[11.5px] font-medium border transition-colors cursor-pointer shrink-0 ${
    isLightMode
      ? "border-black/[0.1] text-neutral-700 hover:bg-black/[0.05]"
      : "border-white/[0.1] text-zinc-300 hover:bg-white/[0.06]"
  }`;
  const hintCls = `text-[11px] flex items-center gap-1.5 ${
    isLightMode ? "text-neutral-500" : "text-zinc-400"
  }`;

  const handleSave = async () => {
    if (saving) return;
    if (needsApiKey && !apiKey.trim() && !status?.has_api_key) {
      onFlash(
        isId
          ? "Masukkan API key terlebih dahulu untuk penyedia BYOK."
          : "Please enter an API key first for the BYOK provider."
      );
      return;
    }
    setSaving(true);
    try {
      const updated = await saveWidgetFootballConfig(
        provider,
        league,
        favoriteTeam.trim(),
        apiKey.trim() ? apiKey.trim() : null
      );
      setStatus(updated);
      setApiKey("");
      onFlash(
        isId
          ? `Papan skor tersimpan (${updated.match_count} pertandingan dimuat).`
          : `Football scores saved (${updated.match_count} matches loaded).`
      );
    } catch (e) {
      onFlash(String(e));
    } finally {
      setSaving(false);
    }
  };

  return (
    <div className="flex flex-col gap-2.5">
      <div className="grid grid-cols-1 sm:grid-cols-2 gap-2.5">
        <div className="flex flex-col gap-1">
          <span className={labelCls}>{isId ? "Sumber Data" : "Data Provider"}</span>
          <IosSelect
            value={provider}
            options={providerOptions}
            onChange={(v) => setProvider(v)}
            isLightMode={isLightMode}
            ariaLabel={isId ? "Sumber data skor bola" : "Football data provider"}
            minWidthClass="w-full"
          />
        </div>
        <div className="flex flex-col gap-1">
          <span className={labelCls}>{isId ? "Liga" : "League"}</span>
          <IosSelect
            value={league}
            options={
              provider === "football_data"
                ? FOOTBALL_LEAGUES.filter((l) => l.value !== "idn.1" && l.value !== "all")
                : FOOTBALL_LEAGUES
            }
            onChange={(v) => setLeague(v)}
            isLightMode={isLightMode}
            ariaLabel={isId ? "Liga sepak bola" : "Football league"}
            minWidthClass="w-full"
          />
        </div>
      </div>

      <div className={`grid grid-cols-1 ${needsApiKey ? "sm:grid-cols-2" : ""} gap-2.5`}>
        <label className="flex flex-col gap-1">
          <span className={labelCls}>
            {isId ? "Tim Favorit (opsional, disematkan di atas)" : "Favorite Team (optional, pinned to top)"}
          </span>
          <input
            type="text"
            value={favoriteTeam}
            onChange={(e) => setFavoriteTeam(e.target.value)}
            placeholder={isId ? "Contoh: Arsenal, Real Madrid, Persib" : "Example: Arsenal, Real Madrid"}
            className={inputCls}
          />
        </label>

        {needsApiKey && (
          <label className="flex flex-col gap-1">
            <span className={labelCls}>
              {provider === "football_data" ? "football-data.org API Key" : "API-Football Key"}
              {status?.has_api_key ? (isId ? " (tersimpan)" : " (saved)") : ""}
            </span>
            <input
              type="password"
              value={apiKey}
              onChange={(e) => setApiKey(e.target.value)}
              placeholder={
                status?.has_api_key
                  ? isId
                    ? "Biarkan kosong untuk pakai key tersimpan"
                    : "Leave blank to keep saved key"
                  : isId
                    ? "Tempel API key di sini..."
                    : "Paste your API key here..."
              }
              className={inputCls}
            />
          </label>
        )}
      </div>

      {status?.error && (
        <div className="text-[11px] text-red-400 bg-red-500/10 border border-red-500/20 rounded-[9px] px-2.5 py-1.5">
          {status.error}
        </div>
      )}

      <div className="flex items-center justify-between gap-2 flex-wrap">
        <span className={hintCls}>
          <ShieldCheck size={13} className="text-[#34c759] shrink-0" />
          {status?.configured
            ? isId
              ? `${status.match_count} pertandingan aktif · ${status.updated_label || provider.toUpperCase()}`
              : `${status.match_count} active matches · ${status.updated_label || provider.toUpperCase()}`
            : isId
              ? "API key disimpan aman di Windows Credential Manager"
              : "API keys are stored securely in Windows Credential Manager"}
        </span>
        <div className="flex items-center gap-2">
          {status?.has_api_key && (
            <button
              type="button"
              onClick={async () => {
                try {
                  const next = await clearWidgetFootballApiKey();
                  setStatus(next);
                  onFlash(isId ? "API key bola dihapus." : "Football API key cleared.");
                } catch (e) {
                  onFlash(String(e));
                }
              }}
              className={secondaryBtn}
            >
              {isId ? "Hapus Key" : "Clear Key"}
            </button>
          )}
          <button
            type="button"
            disabled={saving}
            onClick={handleSave}
            className={primaryBtn}
          >
            {saving
              ? isId
                ? "Menyimpan..."
                : "Saving..."
              : isId
                ? "Simpan & Muat Skor"
                : "Save & Sync Scores"}
          </button>
        </div>
      </div>
    </div>
  );
};

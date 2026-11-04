import React, { useEffect, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import {
  MessageSquare,
  ArrowUp,
  ArrowDown,
  RotateCcw,
  Plus,
  Pencil,
  Trash2,
  Check,
  X,
  Info,
  AlertTriangle,
  Bug,
  Activity,
  Copy,
  RefreshCw,
  ChevronDown,
  ChevronRight,
} from "lucide-react";
import { IosSwitch } from "../../ios/IosSwitch";
import {
  ChatAdapterMeta,
  ChatClickSettingsPayload,
  ChatContactEntry,
  ClickStrategy,
  ClickTimingReport,
  DumpToastTreeResult,
  clearChatClickDebugTimings,
  deleteChatContact,
  dumpToastTree,
  getChatClickDebugTimings,
  getChatClickSettings,
  saveChatClickSettings,
  upsertChatContact,
} from "../../../services/chatClickService";

const STRATEGY_LABELS: Record<
  ClickStrategy,
  { title: string; desc: string }
> = {
  active_toast: {
    title: "Toast Aktif (Pre-Cache UI Automation < 300 ms)",
    desc: "Pre-cache elemen toast & InvokePattern saat notifikasi masuk, lalu langsung Invoke saat diklik",
  },
  notification_center: {
    title: "Notification Center (Win+N < 1,5 dtk)",
    desc: "Buka Win+N, tunggu event WindowOpened/StructureChanged (<=30 ms), cari dengan FindFirst + CacheRequest, lalu Invoke",
  },
  in_app_search: {
    title: "Pencarian Nama di Aplikasi",
    desc: "Bawa jendela ke depan, kirim shortcut pencarian (Ctrl+F / Ctrl+K), ketik nama, pilih hasil pertama (timeout 3 dtk)",
  },
  activate_app: {
    title: "Buka / Aktifkan Aplikasi",
    desc: "Fallback terakhir: buka atau aktifkan jendela aplikasinya saja",
  },
  deep_link: {
    title: "Deep Link Kontak (Opsional)",
    desc: "Buka chat lewat skema URI jika kontak sudah tersimpan di tabel opsional",
  },
};

const DEFAULT_ORDER: ClickStrategy[] = [
  "active_toast",
  "notification_center",
  "in_app_search",
  "activate_app",
];

export const ChatClickSettingsCard: React.FC<{ isLightMode?: boolean }> = ({
  isLightMode = false,
}) => {
  const [settings, setSettings] = useState<ChatClickSettingsPayload | null>(
    null
  );
  const [bannersHidden, setBannersHidden] = useState(false);
  const [showDebugPanel, setShowDebugPanel] = useState<boolean>(
    Boolean(import.meta.env.DEV)
  );
  const [timings, setTimings] = useState<ClickTimingReport[]>([]);
  const [dumpResult, setDumpResult] = useState<DumpToastTreeResult | null>(
    null
  );
  const [dumpStatus, setDumpStatus] = useState<string | null>(null);
  const [isDumping, setIsDumping] = useState(false);
  const [copiedDump, setCopiedDump] = useState(false);

  const [showOptionalContacts, setShowOptionalContacts] = useState(false);
  const [selectedContactApp, setSelectedContactApp] =
    useState<string>("whatsapp");
  const [newName, setNewName] = useState("");
  const [newHandle, setNewHandle] = useState("");
  const [editingKey, setEditingKey] = useState<string | null>(null);
  const [editName, setEditName] = useState("");
  const [editHandle, setEditHandle] = useState("");
  const [formError, setFormError] = useState<string | null>(null);

  const loadData = async () => {
    try {
      const [data, hidden, debugTimings] = await Promise.all([
        getChatClickSettings(),
        invoke<boolean>("get_windows_banners_hidden").catch(() => false),
        getChatClickDebugTimings().catch(() => []),
      ]);
      setSettings(data);
      setBannersHidden(hidden);
      setTimings(debugTimings);
    } catch (e) {
      console.error("Failed to load chat click settings:", e);
    }
  };

  useEffect(() => {
    loadData();
    const onUpdated = () => loadData();
    const onBannerChanged = (ev: Event) => {
      const custom = ev as CustomEvent<{ hidden?: boolean }>;
      if (typeof custom.detail?.hidden === "boolean") {
        setBannersHidden(custom.detail.hidden);
      } else {
        invoke<boolean>("get_windows_banners_hidden")
          .then(setBannersHidden)
          .catch(() => {});
      }
    };
    window.addEventListener("chat-contacts-updated", onUpdated);
    window.addEventListener("windows-banners-hidden-changed", onBannerChanged);
    return () => {
      window.removeEventListener("chat-contacts-updated", onUpdated);
      window.removeEventListener(
        "windows-banners-hidden-changed",
        onBannerChanged
      );
    };
  }, []);

  if (!settings) return null;

  const handleToggleAdapter = async (adapter: ChatAdapterMeta) => {
    const map: Record<string, boolean> = {};
    for (const a of settings.adapters) {
      map[a.id] = a.id === adapter.id ? !a.enabled : a.enabled;
    }
    try {
      const next = await saveChatClickSettings({
        adaptersEnabled: map,
        strategyOrder: settings.strategyOrder,
      });
      setSettings(next);
    } catch (e) {
      console.error("Failed to toggle adapter:", e);
    }
  };

  const handleMoveStrategy = async (index: number, dir: -1 | 1) => {
    const nextIdx = index + dir;
    if (nextIdx < 0 || nextIdx >= settings.strategyOrder.length) return;
    const order = [...settings.strategyOrder];
    const [removed] = order.splice(index, 1);
    order.splice(nextIdx, 0, removed);

    const map: Record<string, boolean> = {};
    for (const a of settings.adapters) map[a.id] = a.enabled;

    try {
      const next = await saveChatClickSettings({
        adaptersEnabled: map,
        strategyOrder: order,
      });
      setSettings(next);
    } catch (e) {
      console.error("Failed to reorder strategy:", e);
    }
  };

  const handleResetStrategyOrder = async () => {
    const map: Record<string, boolean> = {};
    for (const a of settings.adapters) map[a.id] = a.enabled;
    try {
      const next = await saveChatClickSettings({
        adaptersEnabled: map,
        strategyOrder: DEFAULT_ORDER,
      });
      setSettings(next);
    } catch (e) {
      console.error("Failed to reset strategy order:", e);
    }
  };

  const handleRunDump = async (
    openNotificationCenter: boolean,
    delayMs: number
  ) => {
    setIsDumping(true);
    setDumpStatus(
      delayMs > 0
        ? `Menunggu ${delayMs / 1000} detik... Silakan picu notifikasi toast sekarang!`
        : "Memindai pohon UI Automation ShellExperienceHost..."
    );
    try {
      const res = await dumpToastTree({ openNotificationCenter, delayMs });
      setDumpResult(res);
      setDumpStatus(
        `Berhasil menyimpan ke: ${res.filePath} (${res.windowsFound} jendela, ${res.elementsDumped} elemen)`
      );
    } catch (err) {
      setDumpStatus(
        typeof err === "string" ? err : "Gagal menjalankan dump_toast_tree"
      );
    } finally {
      setIsDumping(false);
    }
  };

  const handleCopyDumpPreview = async () => {
    if (!dumpResult) return;
    try {
      await navigator.clipboard.writeText(
        `File: ${dumpResult.filePath}\nWindows: ${dumpResult.windowsFound}, Elements: ${dumpResult.elementsDumped}\n\n${dumpResult.preview}`
      );
      setCopiedDump(true);
      setTimeout(() => setCopiedDump(false), 2000);
    } catch {
      // ignore
    }
  };

  const handleRefreshTimings = async () => {
    try {
      const list = await getChatClickDebugTimings();
      setTimings(list);
    } catch {
      // ignore
    }
  };

  const handleClearTimings = async () => {
    try {
      await clearChatClickDebugTimings();
      setTimings([]);
    } catch {
      // ignore
    }
  };

  const handleAddContact = async (e: React.FormEvent) => {
    e.preventDefault();
    setFormError(null);
    if (!newName.trim() || !newHandle.trim()) {
      setFormError("Nama dan nomor/username wajib diisi");
      return;
    }
    try {
      const next = await upsertChatContact({
        appId: selectedContactApp,
        displayName: newName.trim(),
        handle: newHandle.trim(),
      });
      setSettings(next);
      setNewName("");
      setNewHandle("");
    } catch (err) {
      setFormError(typeof err === "string" ? err : "Gagal menyimpan kontak");
    }
  };

  const startEditing = (entry: ChatContactEntry) => {
    setEditingKey(`${entry.appId}:${entry.normalizedName}`);
    setEditName(entry.displayName);
    setEditHandle(entry.handle);
    setFormError(null);
  };

  const handleSaveEdit = async (entry: ChatContactEntry) => {
    setFormError(null);
    try {
      if (entry.normalizedName !== editName.trim().toLowerCase()) {
        await deleteChatContact({
          appId: entry.appId,
          normalizedName: entry.normalizedName,
        });
      }
      const next = await upsertChatContact({
        appId: entry.appId,
        displayName: editName.trim(),
        handle: editHandle.trim(),
      });
      setSettings(next);
      setEditingKey(null);
    } catch (err) {
      setFormError(typeof err === "string" ? err : "Gagal mengubah kontak");
    }
  };

  const handleDelete = async (entry: ChatContactEntry) => {
    try {
      const next = await deleteChatContact({
        appId: entry.appId,
        normalizedName: entry.normalizedName,
      });
      setSettings(next);
    } catch (e) {
      console.error("Failed to delete contact:", e);
    }
  };

  const filteredContacts = settings.contacts.filter(
    (c) => c.appId === selectedContactApp
  );

  const selectedAdapterMeta = settings.adapters.find(
    (a) => a.id === selectedContactApp
  );
  const handlePlaceholder =
    selectedAdapterMeta?.handleType === "phone"
      ? "Nomor (mis. 08123456789)"
      : "Username (@user) atau Nomor";

  return (
    <div
      className={`w-full rounded-[22px] p-4 flex flex-col gap-4 ${
        isLightMode
          ? "bg-white/85 border border-black/10 shadow-sm text-neutral-900"
          : "bg-[#111114] border border-white/[0.06] shadow-[0_8px_30px_rgba(0,0,0,0.5)] text-white"
      }`}
    >
      {/* Header */}
      <div className="flex items-center gap-3">
        <div className="w-9 h-9 rounded-[11px] bg-emerald-500/15 text-emerald-400 flex items-center justify-center shrink-0">
          <MessageSquare size={18} />
        </div>
        <div className="flex flex-col">
          <h3 className="text-[14px] font-bold tracking-tight">
            Aksi Klik Notifikasi Chat (Tanpa Input)
          </h3>
          <p
            className={`text-[11.5px] ${
              isLightMode ? "text-neutral-500" : "text-zinc-400"
            }`}
          >
            Klik notifikasi di notch langsung membuka ruang chat pengirim tanpa perlu input nomor atau username
          </p>
        </div>
      </div>

      {/* Part A Warning Banner when "Sembunyikan Banner Windows" is active */}
      {bannersHidden && (
        <div className="flex items-start gap-2.5 px-3 py-2.5 rounded-[12px] bg-amber-500/15 border border-amber-500/35 text-amber-300 text-[11.5px] leading-snug">
          <AlertTriangle size={15} className="shrink-0 mt-0.5 text-amber-400" />
          <span>
            <strong>Peringatan:</strong> Opsi &ldquo;Sembunyikan Banner Windows&rdquo; sedang aktif (<code>ShowBanner=0</code>). Klik notifikasi chat menjadi lebih lambat karena <strong>Strategi 1 (Toast Aktif &lt; 300 ms)</strong> tidak bisa dipakai dan harus turun ke Strategi 2 (Win+N).
          </span>
        </div>
      )}

      {/* 1. Adapter List with per-app Toggles */}
      <div className="flex flex-col gap-1.5">
        <span
          className={`text-[11px] font-semibold uppercase tracking-wider ${
            isLightMode ? "text-neutral-500" : "text-zinc-400"
          }`}
        >
          Adapter Aplikasi Chat
        </span>
        <div className="grid grid-cols-1 sm:grid-cols-2 gap-2">
          {settings.adapters.map((adapter) => (
            <div
              key={adapter.id}
              className={`flex items-center justify-between px-3 py-2.5 rounded-[13px] border ${
                isLightMode
                  ? "bg-black/[0.02] border-black/[0.07]"
                  : "bg-white/[0.03] border-white/[0.06]"
              }`}
            >
              <div className="flex flex-col min-w-0 pr-2">
                <div className="flex items-center gap-1.5">
                  <span className="text-[12.5px] font-semibold truncate">
                    {adapter.displayName}
                  </span>
                  {adapter.quickSwitcherLabel && (
                    <span className="text-[10px] px-1.5 py-0.5 rounded bg-white/10 text-zinc-300 font-mono">
                      {adapter.quickSwitcherLabel}
                    </span>
                  )}
                </div>
                <span
                  className={`text-[10.5px] truncate ${
                    isLightMode ? "text-neutral-500" : "text-zinc-400"
                  }`}
                >
                  Toast Cache · Win+N · Pencarian ({adapter.quickSwitcherLabel || "Auto"})
                </span>
              </div>
              <IosSwitch
                checked={adapter.enabled}
                onChange={() => handleToggleAdapter(adapter)}
                activeColor="green"
              />
            </div>
          ))}
        </div>
      </div>

      {/* 2. Strategy Order Configuration */}
      <div className="flex flex-col gap-2">
        <div className="flex items-center justify-between">
          <span
            className={`text-[11px] font-semibold uppercase tracking-wider ${
              isLightMode ? "text-neutral-500" : "text-zinc-400"
            }`}
          >
            Urutan Strategi Klik
          </span>
          <button
            type="button"
            onClick={handleResetStrategyOrder}
            className="flex items-center gap-1 text-[11px] text-blue-400 hover:text-blue-300 cursor-pointer"
          >
            <RotateCcw size={11} />
            Reset Default
          </button>
        </div>

        <div className="flex flex-col gap-1.5">
          {settings.strategyOrder.map((strat, idx) => {
            const meta = STRATEGY_LABELS[strat];
            if (!meta) return null;
            return (
              <div
                key={strat}
                className={`flex items-center justify-between gap-2 px-3 py-2 rounded-[12px] border ${
                  isLightMode
                    ? "bg-black/[0.02] border-black/[0.07]"
                    : "bg-white/[0.025] border-white/[0.06]"
                }`}
              >
                <div className="flex items-center gap-2.5 min-w-0">
                  <span className="w-5 h-5 rounded-full bg-blue-500/20 text-blue-400 text-[11px] font-bold flex items-center justify-center shrink-0">
                    {idx + 1}
                  </span>
                  <div className="flex flex-col min-w-0">
                    <span className="text-[12px] font-semibold truncate">
                      {meta.title}
                    </span>
                    <span
                      className={`text-[10.5px] truncate ${
                        isLightMode ? "text-neutral-500" : "text-zinc-400"
                      }`}
                    >
                      {meta.desc}
                    </span>
                  </div>
                </div>
                <div className="flex items-center gap-1 shrink-0">
                  <button
                    type="button"
                    disabled={idx === 0}
                    onClick={() => handleMoveStrategy(idx, -1)}
                    className="p-1 rounded hover:bg-white/10 disabled:opacity-30 cursor-pointer"
                  >
                    <ArrowUp size={13} />
                  </button>
                  <button
                    type="button"
                    disabled={idx === settings.strategyOrder.length - 1}
                    onClick={() => handleMoveStrategy(idx, 1)}
                    className="p-1 rounded hover:bg-white/10 disabled:opacity-30 cursor-pointer"
                  >
                    <ArrowDown size={13} />
                  </button>
                </div>
              </div>
            );
          })}
        </div>

        <div className="flex items-start gap-2 px-3 py-2 rounded-[11px] bg-amber-500/10 border border-amber-500/20 text-amber-300 text-[11px] leading-snug">
          <Info size={14} className="shrink-0 mt-0.5" />
          <span>
            Catatan: Strategi 1 (Toast Aktif) membutuhkan banner notifikasi
            aplikasi tersebut menyala di pengaturan Windows. Jika toast sudah
            hilang, Gili otomatis memakai Strategi 2 (Notification Center Win+N)
            atau Strategi 3 (Pencarian di Aplikasi).
          </span>
        </div>
      </div>

      {/* 3. Debug Mode: UIA Tree Dumper (Part B) & Stage Duration Telemetry (Part C) */}
      <div className="flex flex-col gap-2 pt-1 border-t border-white/[0.05]">
        <button
          type="button"
          onClick={() => {
            const next = !showDebugPanel;
            setShowDebugPanel(next);
            if (next) handleRefreshTimings();
          }}
          className={`flex items-center justify-between text-[11px] font-medium cursor-pointer ${
            isLightMode
              ? "text-neutral-600 hover:text-neutral-900"
              : "text-zinc-400 hover:text-zinc-200"
          }`}
        >
          <span className="flex items-center gap-1.5">
            <Bug size={13} className="text-emerald-400" />
            Mode Debug UIA &amp; Pengukuran Durasi Tahap (Dev)
          </span>
          {showDebugPanel ? (
            <ChevronDown size={13} />
          ) : (
            <ChevronRight size={13} />
          )}
        </button>

        {showDebugPanel && (
          <div className="flex flex-col gap-3 p-3 rounded-[13px] bg-black/30 border border-white/[0.07]">
            {/* Part B: dump_toast_tree controls */}
            <div className="flex flex-col gap-1.5">
              <span className="text-[11px] font-semibold text-emerald-400">
                Verifikasi Pohon UI Automation (dump_toast_tree)
              </span>
              <p className="text-[10.5px] text-zinc-400 leading-snug">
                Memindai jendela <code>ShellExperienceHost</code> (Banner Toast &amp; Notification Center) dan menyimpan struktur elemen ke AppData. Teks non-standar otomatis disensor menjadi <code>&lt;redacted:len=N&gt;</code>.
              </p>
              <div className="flex flex-wrap items-center gap-1.5 pt-1">
                <button
                  type="button"
                  disabled={isDumping}
                  onClick={() => handleRunDump(false, 0)}
                  className="px-2.5 py-1.5 rounded-[8px] bg-white/10 hover:bg-white/15 disabled:opacity-40 text-[11px] font-semibold text-white cursor-pointer"
                >
                  Dump Sekarang (Toast Aktif)
                </button>
                <button
                  type="button"
                  disabled={isDumping}
                  onClick={() => handleRunDump(false, 4000)}
                  className="px-2.5 py-1.5 rounded-[8px] bg-emerald-500/20 hover:bg-emerald-500/30 border border-emerald-500/30 disabled:opacity-40 text-[11px] font-semibold text-emerald-300 cursor-pointer"
                >
                  Delay 4 dtk lalu Dump (Tangkap Toast Live)
                </button>
                <button
                  type="button"
                  disabled={isDumping}
                  onClick={() => handleRunDump(true, 0)}
                  className="px-2.5 py-1.5 rounded-[8px] bg-blue-500/20 hover:bg-blue-500/30 border border-blue-500/30 disabled:opacity-40 text-[11px] font-semibold text-blue-300 cursor-pointer"
                >
                  Dump + Buka Win+N Otomatis
                </button>
              </div>
              {dumpStatus && (
                <div className="text-[10.5px] text-zinc-300 font-mono bg-black/40 px-2.5 py-1.5 rounded border border-white/10 break-all">
                  {dumpStatus}
                </div>
              )}
              {dumpResult && (
                <div className="flex flex-col gap-1">
                  <div className="flex items-center justify-between">
                    <span className="text-[10px] text-zinc-400">
                      Pratinjau Hasil Dump ({dumpResult.windowsFound} window, {dumpResult.elementsDumped} elemen):
                    </span>
                    <button
                      type="button"
                      onClick={handleCopyDumpPreview}
                      className="flex items-center gap-1 text-[10.5px] text-emerald-400 hover:text-emerald-300 cursor-pointer"
                    >
                      <Copy size={11} />
                      {copiedDump ? "Tersalin!" : "Salin Ringkasan"}
                    </button>
                  </div>
                  <pre className="max-h-[150px] overflow-auto p-2 rounded bg-black/60 border border-white/10 text-[10px] text-zinc-300 font-mono whitespace-pre">
                    {dumpResult.preview}
                  </pre>
                </div>
              )}
            </div>

            {/* Part C: Stage Timing Telemetry */}
            <div className="flex flex-col gap-1.5 pt-2 border-t border-white/[0.06]">
              <div className="flex items-center justify-between">
                <span className="flex items-center gap-1.5 text-[11px] font-semibold text-blue-400">
                  <Activity size={12} />
                  Durasi Tiap Tahap Klik (Tanpa Isi Pesan)
                </span>
                <div className="flex items-center gap-2">
                  <button
                    type="button"
                    onClick={handleRefreshTimings}
                    className="flex items-center gap-1 text-[10.5px] text-zinc-300 hover:text-white cursor-pointer"
                  >
                    <RefreshCw size={11} />
                    Segarkan
                  </button>
                  {timings.length > 0 && (
                    <button
                      type="button"
                      onClick={handleClearTimings}
                      className="text-[10.5px] text-rose-400 hover:text-rose-300 cursor-pointer"
                    >
                      Bersihkan
                    </button>
                  )}
                </div>
              </div>

              {timings.length === 0 ? (
                <div className="text-[10.5px] text-zinc-500 py-1.5">
                  Belum ada riwayat klik pada sesi ini. Klik notifikasi chat di notch untuk melihat durasi tiap tahap.
                </div>
              ) : (
                <div className="flex flex-col gap-1.5 max-h-[160px] overflow-y-auto pr-1">
                  {timings.map((item, idx) => (
                    <div
                      key={`${item.timestampMs}-${idx}`}
                      className="flex flex-col gap-1 px-2.5 py-1.5 rounded-[8px] bg-white/[0.03] border border-white/[0.06] text-[10.5px]"
                    >
                      <div className="flex items-center justify-between">
                        <span className="font-semibold text-white">
                          {item.appId.toUpperCase()} ·{" "}
                          <span className="text-emerald-400">
                            {item.strategyUsed || "fallback"}
                          </span>
                          {item.cacheHit && (
                            <span className="ml-1.5 px-1.5 py-0.5 rounded bg-emerald-500/20 text-emerald-300 text-[9.5px] font-mono">
                              CACHE HIT
                            </span>
                          )}
                        </span>
                        <span className="font-mono font-bold text-amber-300">
                          Total: {item.totalMs} ms
                        </span>
                      </div>
                      <div className="flex flex-wrap items-center gap-1.5 text-[10px] text-zinc-400 font-mono">
                        {item.stages.map((st, sIdx) => (
                          <span
                            key={sIdx}
                            className={`px-1.5 py-0.5 rounded ${
                              st.success
                                ? "bg-emerald-500/15 text-emerald-300"
                                : "bg-white/5 text-zinc-400"
                            }`}
                          >
                            {st.stage}: {st.durationMs}ms
                            {st.detail ? ` (${st.detail})` : ""}
                          </span>
                        ))}
                      </div>
                    </div>
                  ))}
                </div>
              )}
            </div>
          </div>
        )}
      </div>

      {/* 4. Hidden Optional Contact Table (not used by default) */}
      <div className="flex flex-col gap-2 pt-1 border-t border-white/[0.05]">
        <button
          type="button"
          onClick={() => setShowOptionalContacts((prev) => !prev)}
          className={`flex items-center justify-between text-[11px] font-medium cursor-pointer ${
            isLightMode
              ? "text-neutral-500 hover:text-neutral-800"
              : "text-zinc-500 hover:text-zinc-300"
          }`}
        >
          <span>
            Tabel Kontak Opsional ({settings.contacts.length} tersimpan · tidak dipakai default)
          </span>
          {showOptionalContacts ? (
            <ChevronDown size={13} />
          ) : (
            <ChevronRight size={13} />
          )}
        </button>

        {showOptionalContacts && (
          <div className="flex flex-col gap-2 pt-1">
            <div className="flex items-center justify-between">
              <span className="text-[10.5px] text-zinc-400">
                Opsional: pemetaan manual nama ke nomor/username
              </span>
              <div className="flex items-center gap-1 bg-white/[0.05] p-0.5 rounded-[9px]">
                {settings.adapters
                  .filter((a) => a.handleType !== "none")
                  .map((a) => (
                    <button
                      key={a.id}
                      type="button"
                      onClick={() => {
                        setSelectedContactApp(a.id);
                        setFormError(null);
                      }}
                      className={`px-2.5 py-1 rounded-[7px] text-[11px] font-semibold transition-colors cursor-pointer ${
                        selectedContactApp === a.id
                          ? "bg-emerald-500 text-black"
                          : "text-zinc-400 hover:text-white"
                      }`}
                    >
                      {a.displayName}
                    </button>
                  ))}
              </div>
            </div>

            <form onSubmit={handleAddContact} className="flex items-center gap-2">
              <input
                type="text"
                value={newName}
                onChange={(e) => setNewName(e.target.value)}
                placeholder="Nama pengirim (mis. Dimas)"
                className="flex-1 min-w-0 h-8 px-2.5 rounded-[9px] bg-black/30 border border-white/10 text-[12px] text-white outline-none focus:border-emerald-500/60"
              />
              <input
                type="text"
                value={newHandle}
                onChange={(e) => setNewHandle(e.target.value)}
                placeholder={handlePlaceholder}
                className="flex-1 min-w-0 h-8 px-2.5 rounded-[9px] bg-black/30 border border-white/10 text-[12px] text-white outline-none focus:border-emerald-500/60"
              />
              <button
                type="submit"
                className="h-8 px-3 rounded-[9px] bg-emerald-500 hover:bg-emerald-400 text-black text-[11.5px] font-bold flex items-center gap-1 cursor-pointer shrink-0"
              >
                <Plus size={13} />
                Tambah
              </button>
            </form>

            {formError && (
              <span className="text-[11px] text-rose-400">{formError}</span>
            )}

            <div className="flex flex-col gap-1 max-h-[150px] overflow-y-auto pr-1">
              {filteredContacts.length === 0 ? (
                <div className="text-[11.5px] text-zinc-500 py-2 text-center">
                  Belum ada kontak opsional untuk{" "}
                  {selectedAdapterMeta?.displayName || selectedContactApp}.
                </div>
              ) : (
                filteredContacts.map((entry) => {
                  const key = `${entry.appId}:${entry.normalizedName}`;
                  const isEditing = editingKey === key;
                  return (
                    <div
                      key={key}
                      className="flex items-center justify-between gap-2 px-3 py-1.5 rounded-[10px] bg-white/[0.03] border border-white/[0.05]"
                    >
                      {isEditing ? (
                        <>
                          <input
                            type="text"
                            value={editName}
                            onChange={(e) => setEditName(e.target.value)}
                            className="flex-1 min-w-0 h-7 px-2 rounded bg-black/40 border border-white/15 text-[11.5px] text-white"
                          />
                          <input
                            type="text"
                            value={editHandle}
                            onChange={(e) => setEditHandle(e.target.value)}
                            className="flex-1 min-w-0 h-7 px-2 rounded bg-black/40 border border-white/15 text-[11.5px] text-white font-mono"
                          />
                          <div className="flex items-center gap-1">
                            <button
                              type="button"
                              onClick={() => handleSaveEdit(entry)}
                              className="p-1 text-emerald-400 hover:bg-white/10 rounded cursor-pointer"
                            >
                              <Check size={13} />
                            </button>
                            <button
                              type="button"
                              onClick={() => setEditingKey(null)}
                              className="p-1 text-zinc-400 hover:bg-white/10 rounded cursor-pointer"
                            >
                              <X size={13} />
                            </button>
                          </div>
                        </>
                      ) : (
                        <>
                          <div className="flex items-center gap-2 min-w-0">
                            <span className="text-[12px] font-semibold truncate">
                              {entry.displayName}
                            </span>
                            <span className="text-[11px] text-zinc-400 font-mono truncate">
                              {entry.handle}
                            </span>
                          </div>
                          <div className="flex items-center gap-1 shrink-0">
                            <button
                              type="button"
                              onClick={() => startEditing(entry)}
                              className="p-1 text-zinc-400 hover:text-white hover:bg-white/10 rounded cursor-pointer"
                            >
                              <Pencil size={12} />
                            </button>
                            <button
                              type="button"
                              onClick={() => handleDelete(entry)}
                              className="p-1 text-rose-400 hover:bg-rose-500/15 rounded cursor-pointer"
                            >
                              <Trash2 size={12} />
                            </button>
                          </div>
                        </>
                      )}
                    </div>
                  );
                })
              )}
            </div>
          </div>
        )}
      </div>
    </div>
  );
};

const makeSvgIcon = (bg: string, innerSvg: string): string =>
  `data:image/svg+xml;utf8,${encodeURIComponent(
    `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 40 40" width="40" height="40"><rect width="40" height="40" rx="11" fill="${bg}"/>${innerSvg}</svg>`,
  )}`;

export const NEUTRAL_PINNED_APPS = [
  {
    id: "explorer",
    name: "Berkas",
    target_path: "explorer.exe",
    arguments: "",
    icon_type: "folder",
    icon_base64: makeSvgIcon(
      "#1d4ed8",
      '<path d="M9 13c0-1.66 1.34-3 3-3h5.5l2.5 2.5H28c1.66 0 3 1.34 3 3V27c0 1.66-1.34 3-3 3H12c-1.66 0-3-1.34-3-3V13z" fill="#60a5fa"/><rect x="10" y="16" width="20" height="13" rx="2" fill="#eff6ff" fill-opacity="0.92"/>',
    ),
    lnk_path: "",
  },
  {
    id: "browser-demo",
    name: "Peramban Web",
    target_path: "browser.exe",
    arguments: "",
    icon_type: null,
    icon_base64: makeSvgIcon(
      "#0f172a",
      '<circle cx="20" cy="20" r="10" fill="none" stroke="#38bdf8" stroke-width="2.2"/><ellipse cx="20" cy="20" rx="4.5" ry="10" fill="none" stroke="#38bdf8" stroke-width="1.8"/><line x1="10" y1="20" x2="30" y2="20" stroke="#38bdf8" stroke-width="1.8"/>',
    ),
    lnk_path: "",
  },
  {
    id: "editor-demo",
    name: "Editor Kode",
    target_path: "editor.exe",
    arguments: "",
    icon_type: "code",
    icon_base64: makeSvgIcon(
      "#1e1b4b",
      '<path d="M16 14l-6 6 6 6M24 14l6 6-6 6" fill="none" stroke="#818cf8" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/>',
    ),
    lnk_path: "",
  },
  {
    id: "terminal",
    name: "Terminal",
    target_path: "wt.exe",
    arguments: "",
    icon_type: "terminal",
    icon_base64: makeSvgIcon(
      "#18181b",
      '<path d="M11 15l6 5-6 5" fill="none" stroke="#34d399" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/><line x1="20" y1="25" x2="29" y2="25" stroke="#f4f4f5" stroke-width="2.6" stroke-linecap="round"/>',
    ),
    lnk_path: "",
  },
  {
    id: "notes-demo",
    name: "Catatan Studio",
    target_path: "notes.exe",
    arguments: "",
    icon_type: null,
    icon_base64: makeSvgIcon(
      "#78350f",
      '<rect x="12" y="10" width="16" height="20" rx="3" fill="#fbbf24"/><line x1="15" y1="16" x2="25" y2="16" stroke="#78350f" stroke-width="2" stroke-linecap="round"/><line x1="15" y1="21" x2="23" y2="21" stroke="#78350f" stroke-width="2" stroke-linecap="round"/>',
    ),
    lnk_path: "",
  },
  {
    id: "music-demo",
    name: "Pemutar Audio",
    target_path: "audio.exe",
    arguments: "",
    icon_type: null,
    icon_base64: makeSvgIcon(
      "#064e3b",
      '<circle cx="16" cy="25" r="3.2" fill="#34d399"/><circle cx="25" cy="23" r="3.2" fill="#34d399"/><path d="M19.2 25V13.5l9-2V23" fill="none" stroke="#34d399" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>',
    ),
    lnk_path: "",
  },
  {
    id: "settings",
    name: "Pengaturan",
    target_path: "settings.exe",
    arguments: "",
    icon_type: "settings",
    icon_base64: makeSvgIcon(
      "#1e293b",
      '<circle cx="20" cy="20" r="6" fill="none" stroke="#93c5fd" stroke-width="3"/><circle cx="20" cy="20" r="2.2" fill="#93c5fd"/>',
    ),
    lnk_path: "",
  },
];

export const MOCK_SYSTEM_METRICS = {
  cpu_usage: 28,
  cpu_speed_ghz: 3.4,
  cpu_temp_c: 53,
  cpu_cores: [24, 38, 19, 34, 21, 29, 26, 20],
  process_count: 142,
  top_process: "StudioPreview",
  top_process_cpu: 6,
  gpu_usage: 21,
  gpu_temp_c: 48,
  gpu_vram_gb: 2.1,
  mem_used_gb: 8.6,
  mem_total_gb: 16.0,
  mem_usage: 54,
  wifi_down_mbps: 14.2,
  wifi_up_mbps: 3.1,
  wifi_usage: 18,
};

export const MOCK_GPU_TELEMETRY = {
  name: "NVIDIA RTX Series",
  usage_pct: 21,
  temp_c: 48,
  vram_used_gb: 2.1,
  vram_total_gb: 8.0,
  fan_pct: 34,
  source: "nvml",
};

export const MOCK_RECENT_FILES = [
  {
    id: "rf-1",
    name: "Brief_Desain.pdf",
    path: "C:\\Studio\\Brief_Desain.pdf",
    lnk_path: "",
    folder: "Dokumen",
    modified_ts: 1763200000,
    kind: "doc",
  },
  {
    id: "rf-2",
    name: "Rencana_Produk.md",
    path: "C:\\Studio\\Rencana_Produk.md",
    lnk_path: "",
    folder: "Proyek",
    modified_ts: 1763195000,
    kind: "code",
  },
  {
    id: "rf-3",
    name: "Palet_Warna_Gili.png",
    path: "C:\\Studio\\Palet_Warna_Gili.png",
    lnk_path: "",
    folder: "Aset",
    modified_ts: 1763188000,
    kind: "image",
  },
];

export const MOCK_TRAY_APPS = [
  {
    pid: 1042,
    name: "Gili Notch",
    process_name: "gili.exe",
    exe_path: "",
    hwnd: null,
    is_minimized: false,
    is_background_tray: true,
    icon_base64: NEUTRAL_PINNED_APPS[6].icon_base64,
  },
  {
    pid: 2048,
    name: "Sinkronisasi Berkas",
    process_name: "sync.exe",
    exe_path: "",
    hwnd: null,
    is_minimized: true,
    is_background_tray: true,
    icon_base64: NEUTRAL_PINNED_APPS[0].icon_base64,
  },
  {
    pid: 3120,
    name: "Audio Studio",
    process_name: "audio.exe",
    exe_path: "",
    hwnd: null,
    is_minimized: true,
    is_background_tray: true,
    icon_base64: NEUTRAL_PINNED_APPS[5].icon_base64,
  },
  {
    pid: 4010,
    name: "Keamanan Windows",
    process_name: "security.exe",
    exe_path: "",
    hwnd: null,
    is_minimized: true,
    is_background_tray: true,
    icon_base64: NEUTRAL_PINNED_APPS[3].icon_base64,
  },
];

export const MOCK_AUDIO_ENDPOINTS = [
  {
    id: "ep-headset",
    name: "Studio Headphones (DAC USB)",
    desc: "Spatial Ready",
    is_default: true,
    device_type: "headphones",
  },
  {
    id: "ep-speaker",
    name: "Desk Monitor Speakers",
    desc: "Realtek Audio",
    is_default: false,
    device_type: "speaker",
  },
  {
    id: "ep-bt",
    name: "Earbuds Nirkabel",
    desc: "Bluetooth LE",
    is_default: false,
    device_type: "bluetooth",
  },
];

export const MOCK_AUDIO_SESSIONS = [
  {
    pid: 5101,
    name: "Pemutar Audio",
    volume: 0.78,
    muted: false,
    icon: NEUTRAL_PINNED_APPS[5].icon_base64,
  },
  {
    pid: 5102,
    name: "Peramban Web",
    volume: 0.62,
    muted: false,
    icon: NEUTRAL_PINNED_APPS[1].icon_base64,
  },
];

export const MOCK_MEDIA_STATE = {
  title: "Layar Tenang",
  artist: "Studio Gili",
  app: "Pemutar Audio",
  album_art: makeSvgIcon(
    "#1e3a8a",
    '<defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#3882f6"/><stop offset="1" stop-color="#6366f1"/></linearGradient></defs><rect width="40" height="40" rx="10" fill="url(#g)"/><circle cx="20" cy="20" r="8" fill="#ffffff" fill-opacity="0.2"/><circle cx="20" cy="20" r="3" fill="#ffffff"/>',
  ),
  is_playing: true,
  position: 42,
  duration: 185,
};

import type { SfxCue } from "../../audio/SoundtrackLayer";
import { GILI_ACCENTS } from "../../theme/tokens";
import type { CursorKeyframe } from "../../components/base/AnimatedCursor";

export type CutdownVariant = "30s" | "15s";

export interface CutdownCopyBeat {
  id: string;
  startFrame: number;
  badge: string;
  lines: string[];
  subtitle: string;
  accentWord: string;
  accentColor: string;
  fontSize9x16?: number;
}

export interface CutdownPresetConfig {
  variant: CutdownVariant;
  durationInFrames: number;
  copyBeats: readonly CutdownCopyBeat[];
  sfxCues: readonly SfxCue[];
  cursorKeyframes: readonly CursorKeyframe[];
}

export const CUTDOWN_30S_CONFIG: CutdownPresetConfig = {
  variant: "30s",
  durationInFrames: 1800,
  copyBeats: [
    {
      id: "30-hook-before",
      startFrame: 0,
      badge: "WINDOWS SETUP CHECK",
      lines: ["Desktop Windows lo", "masih berantakan gini?"],
      subtitle: "Window numpuk dan taskbar kaku bikin kerjaan gampang penuh.",
      accentWord: "berantakan",
      accentColor: GILI_ACCENTS.amber,
      fontSize9x16: 60,
    },
    {
      id: "30-hook-clean",
      startFrame: 68,
      badge: "GILI FOR WINDOWS",
      lines: ["Bikin jadi clean", "pake Gili."],
      subtitle: "Notch hidup di atas plus Dock rapi di bawah dalam satu setup.",
      accentWord: "Gili.",
      accentColor: GILI_ACCENTS.cyan,
      fontSize9x16: 66,
    },
    {
      id: "30-notch",
      startFrame: 144,
      badge: "NOTCH ATAS LAYAR // CONTROL CENTER",
      lines: ["Hover dikit, langsung", "kebuka semua kontrol."],
      subtitle: "Wi-Fi, DND, hotspot, sama audio langsung dijangkau dari bezel atas.",
      accentWord: "kebuka",
      accentColor: GILI_ACCENTS.cyan,
    },
    {
      id: "30-media",
      startFrame: 360,
      badge: "MEDIA, LIRIK & MINI PLAYER",
      lines: ["Lirik jalan bareng lagunya.", "Atau shrink ke Mini Player."],
      subtitle: "Karaoke lyrics sinkron di Notch atau melayang fokus pas lo ngerjain tugas.",
      accentWord: "Mini",
      accentColor: GILI_ACCENTS.sapphire,
    },
    {
      id: "30-shelf",
      startFrame: 612,
      badge: "FILE SHELF // SCAN QR LAN",
      lines: ["Tarik file ke Notch,", "kirim ke HP tinggal scan QR."],
      subtitle: "Satu jaringan Wi-Fi lokal, file langsung pindah tanpa kabel atau cloud.",
      accentWord: "scan",
      accentColor: GILI_ACCENTS.lavender,
    },
    {
      id: "30-prod",
      startFrame: 864,
      badge: "TO-DO & AI CHAT // CTRL+ALT+A",
      lines: ["Checklist kilat sampai AI,", "lalu meluncur ke Dock."],
      subtitle: "Shortcut keyboard instan buat tugas & AI sebelum geser ke bezel bawah.",
      accentWord: "AI,",
      accentColor: GILI_ACCENTS.teal,
    },
    {
      id: "30-dock",
      startFrame: 1080,
      badge: "TASKBAR DOCK // 40+ MODUL AKTIF",
      lines: ["Floating, auto-width,", "40+ modul siap pasang."],
      subtitle: "Pasang kapsul Pomodoro, monitor CPU, suhu GPU, sampai audio switcher.",
      accentWord: "40+",
      accentColor: GILI_ACCENTS.emerald,
    },
    {
      id: "30-flyout",
      startFrame: 1296,
      badge: "JENDELA SISTEM // FLYOUT SENADA",
      lines: ["Start, Quick Settings,", "Kalender semuanya nyatu."],
      subtitle: "Flyout sistem Windows pakai satu bahasa desain gelap & bening yang rapi.",
      accentWord: "nyatu.",
      accentColor: GILI_ACCENTS.cyan,
    },
    {
      id: "30-compare",
      startFrame: 1512,
      badge: "2 TEMA TAMPILAN // SOLID VS LIQUID",
      lines: ["Solid pekat yang clean,", "atau Liquid Glass nge-blur."],
      subtitle: "Pilih vibe Notch & Dock terpisah, atau ikutin wallpaper otomatis.",
      accentWord: "Liquid",
      accentColor: GILI_ACCENTS.lavender,
      fontSize9x16: 54,
    },
  ],
  sfxCues: [
    { id: "c30-hook-drop", file: "audio/sfx-bass-drop.wav", frame: 68, volume: 0.8 },
    { id: "c30-notch-pop", file: "audio/sfx-spring-pop.wav", frame: 76, volume: 0.56 },
    { id: "c30-hover", file: "audio/sfx-hover-tick.wav", frame: 156, volume: 0.72 },
    { id: "c30-expand", file: "audio/sfx-spring-pop.wav", frame: 180, volume: 0.78 },
    { id: "c30-dnd", file: "audio/sfx-tile-click.wav", frame: 252, volume: 0.72 },
    { id: "c30-hotspot", file: "audio/sfx-tile-click.wav", frame: 288, volume: 0.72 },
    { id: "c30-media", file: "audio/sfx-tile-click.wav", frame: 360, volume: 0.76 },
    { id: "c30-mini", file: "audio/sfx-spring-pop.wav", frame: 468, volume: 0.78 },
    { id: "c30-shelf-drop", file: "audio/sfx-dock-snap.wav", frame: 684, volume: 0.82 },
    { id: "c30-qr-pop", file: "audio/sfx-spring-pop.wav", frame: 756, volume: 0.78 },
    { id: "c30-todo", file: "audio/sfx-spring-pop.wav", frame: 864, volume: 0.74 },
    { id: "c30-todo-check", file: "audio/sfx-tile-click.wav", frame: 908, volume: 0.72 },
    { id: "c30-ai", file: "audio/sfx-spring-pop.wav", frame: 942, volume: 0.76 },
    { id: "c30-sweep", file: "audio/sfx-sweep-whoosh.wav", frame: 1020, volume: 0.72 },
    { id: "c30-dock-float", file: "audio/sfx-dock-snap.wav", frame: 1128, volume: 0.82 },
    { id: "c30-galeri", file: "audio/sfx-spring-pop.wav", frame: 1200, volume: 0.74 },
    { id: "c30-flyout-1", file: "audio/sfx-tile-click.wav", frame: 1298, volume: 0.72 },
    { id: "c30-flyout-2", file: "audio/sfx-hover-tick.wav", frame: 1370, volume: 0.72 },
    { id: "c30-flyout-3", file: "audio/sfx-tile-click.wav", frame: 1442, volume: 0.74 },
    { id: "c30-compare", file: "audio/sfx-tile-click.wav", frame: 1514, volume: 0.76 },
    { id: "c30-finale", file: "audio/sfx-spring-pop.wav", frame: 1632, volume: 0.82 },
  ],
  cursorKeyframes: [
    { frame: 0, x: 760, y: 310 },
    { frame: 144, x: 640, y: 180 },
    { frame: 162, x: 540, y: 16 },
    { frame: 180, x: 540, y: 22, clickAtFrame: 180 },
    { frame: 252, x: 590, y: 108, clickAtFrame: 252 },
    { frame: 288, x: 590, y: 158, clickAtFrame: 288 },
    { frame: 360, x: 816, y: 54, clickAtFrame: 360 },
    { frame: 468, x: 816, y: 54, clickAtFrame: 468 },
    { frame: 612, x: 720, y: 310, clickAtFrame: 614 },
    { frame: 684, x: 540, y: 48 },
    { frame: 756, x: 780, y: 245, clickAtFrame: 756 },
    { frame: 864, x: 540, y: 118 },
    { frame: 908, x: 312, y: 128, clickAtFrame: 908 },
    { frame: 942, x: 540, y: 82 },
    { frame: 1080, x: 540, y: 560 },
    { frame: 1128, x: 520, y: 590, clickAtFrame: 1128 },
    { frame: 1200, x: 540, y: 360, clickAtFrame: 1200 },
    { frame: 1296, x: 142, y: 594, clickAtFrame: 1298 },
    { frame: 1368, x: 656, y: 594, clickAtFrame: 1370 },
    { frame: 1440, x: 820, y: 594, clickAtFrame: 1442 },
  ],
};

export const CUTDOWN_15S_CONFIG: CutdownPresetConfig = {
  variant: "15s",
  durationInFrames: 900,
  copyBeats: [
    {
      id: "15-hook-before",
      startFrame: 0,
      badge: "WINDOWS SETUP CHECK",
      lines: ["Desktop Windows lo", "masih berantakan gini?"],
      subtitle: "Window numpuk dan taskbar kaku bikin kerja gampang sempit.",
      accentWord: "berantakan",
      accentColor: GILI_ACCENTS.amber,
      fontSize9x16: 60,
    },
    {
      id: "15-hook-clean",
      startFrame: 68,
      badge: "GILI FOR WINDOWS",
      lines: ["Bikin jadi clean", "pake Gili."],
      subtitle: "Notch hidup di atas plus Taskbar Dock rapi di bawah.",
      accentWord: "Gili.",
      accentColor: GILI_ACCENTS.cyan,
      fontSize9x16: 66,
    },
    {
      id: "15-notch",
      startFrame: 144,
      badge: "NOTCH ATAS LAYAR // CONTROL CENTER",
      lines: ["Hover dikit langsung", "kebuka Control Center."],
      subtitle: "Atur fokus, hotspot, Wi-Fi, dan musik dari bezel atas.",
      accentWord: "kebuka",
      accentColor: GILI_ACCENTS.cyan,
    },
    {
      id: "15-media-qr",
      startFrame: 288,
      badge: "LIRIK SINKRON & FILE SHELF QR",
      lines: ["Lirik jalan, pindah file", "tinggal scan QR LAN."],
      subtitle: "Tanpa kabel, satu Wi-Fi langsung pindah antara HP dan laptop.",
      accentWord: "scan",
      accentColor: GILI_ACCENTS.lavender,
    },
    {
      id: "15-dock",
      startFrame: 450,
      badge: "TASKBAR DOCK // 40+ MODUL & FLYOUT",
      lines: ["Dock auto-width,", "40+ modul & flyout nyatu."],
      subtitle: "Pomodoro, CPU/GPU, sampai Quick Settings seragam rapi.",
      accentWord: "40+",
      accentColor: GILI_ACCENTS.emerald,
    },
    {
      id: "15-compare",
      startFrame: 648,
      badge: "SOLID VS LIQUID GLASS",
      lines: ["Tim Solid pekat,", "atau Liquid Glass bening?"],
      subtitle: "Atur tema bebas atau sinkron otomatis ke wallpaper desktop.",
      accentWord: "Liquid",
      accentColor: GILI_ACCENTS.lavender,
      fontSize9x16: 54,
    },
  ],
  sfxCues: [
    { id: "c15-hook-drop", file: "audio/sfx-bass-drop.wav", frame: 68, volume: 0.8 },
    { id: "c15-hover", file: "audio/sfx-hover-tick.wav", frame: 152, volume: 0.72 },
    { id: "c15-expand", file: "audio/sfx-spring-pop.wav", frame: 172, volume: 0.78 },
    { id: "c15-dnd", file: "audio/sfx-tile-click.wav", frame: 228, volume: 0.74 },
    { id: "c15-media", file: "audio/sfx-tile-click.wav", frame: 288, volume: 0.76 },
    { id: "c15-qr", file: "audio/sfx-spring-pop.wav", frame: 356, volume: 0.8 },
    { id: "c15-sweep", file: "audio/sfx-sweep-whoosh.wav", frame: 432, volume: 0.72 },
    { id: "c15-dock", file: "audio/sfx-dock-snap.wav", frame: 486, volume: 0.82 },
    { id: "c15-flyout", file: "audio/sfx-tile-click.wav", frame: 530, volume: 0.76 },
    { id: "c15-compare", file: "audio/sfx-tile-click.wav", frame: 650, volume: 0.76 },
    { id: "c15-finale", file: "audio/sfx-spring-pop.wav", frame: 756, volume: 0.82 },
  ],
  cursorKeyframes: [
    { frame: 0, x: 760, y: 310 },
    { frame: 144, x: 640, y: 180 },
    { frame: 156, x: 540, y: 16 },
    { frame: 172, x: 540, y: 22, clickAtFrame: 172 },
    { frame: 228, x: 590, y: 108, clickAtFrame: 228 },
    { frame: 288, x: 816, y: 54, clickAtFrame: 288 },
    { frame: 356, x: 780, y: 245, clickAtFrame: 356 },
    { frame: 432, x: 540, y: 420 },
    { frame: 486, x: 520, y: 590, clickAtFrame: 486 },
    { frame: 528, x: 656, y: 594, clickAtFrame: 530 },
  ],
};

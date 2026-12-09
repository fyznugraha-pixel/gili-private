import type { Language } from "../../services/i18n";
import type { IosFancyModuleKey } from "./iosFancyTheme";

export interface IosFancyPreviewCopy {
  titleId: string;
  titleEn: string;
  subId: string;
  subEn: string;
  compactVal: string;
}

export const IOS_FANCY_PREVIEW_SPECS: Record<
  IosFancyModuleKey,
  IosFancyPreviewCopy
> = {
  acara_berikutnya: {
    titleId: "Rapat Tim",
    titleEn: "Team Sync",
    subId: "14:00 · 25m",
    subEn: "14:00 · 25m",
    compactVal: "25m",
  },
  to_do_fokus: {
    titleId: "Tubes SIA",
    titleEn: "Ship UI",
    subId: "3 tugas",
    subEn: "3 tasks",
    compactVal: "3",
  },
  pomodoro: {
    titleId: "17:40",
    titleEn: "17:40",
    subId: "65%",
    subEn: "65%",
    compactVal: "18m",
  },
  catat_cepat: {
    titleId: "Catat ide...",
    titleEn: "Jot an idea...",
    subId: "3 catatan",
    subEn: "3 notes",
    compactVal: "3",
  },
  clipboard: {
    titleId: "INV-2026",
    titleEn: "INV-2026",
    subId: "+4",
    subEn: "+4",
    compactVal: "4",
  },
  water_tracker: {
    titleId: "1,2 / 2 L",
    titleEn: "1.2 / 2 L",
    subId: "60%",
    subEn: "60%",
    compactVal: "60%",
  },
  kalender_mini: {
    titleId: "Selasa",
    titleEn: "Tuesday",
    subId: "2 Des",
    subEn: "Dec 2",
    compactVal: "02",
  },
  streak_kebiasaan: {
    titleId: "14h",
    titleEn: "14d",
    subId: "Fokus",
    subEn: "Focus",
    compactVal: "14d",
  },
  tangkap_layar: {
    titleId: "Snip",
    titleEn: "Snip",
    subId: "Area · Layar",
    subEn: "Area · Screen",
    compactVal: "Shot",
  },
  peluncur_cepat: {
    titleId: "Quick",
    titleEn: "Quick",
    subId: "Run",
    subEn: "Run",
    compactVal: "Run",
  },
  hitung_mundur: {
    titleId: "H-12",
    titleEn: "12d",
    subId: "UAS Akhir",
    subEn: "Launch Day",
    compactVal: "H-12",
  },
  kalkulator_konverter: {
    titleId: "1,250",
    titleEn: "1,250",
    subId: "=",
    subEn: "=",
    compactVal: "=",
  },
  waktu_layar: {
    titleId: "3j 12m",
    titleEn: "3h 12m",
    subId: "Aktif",
    subEn: "Active",
    compactVal: "3h",
  },
  jadwal_kelas: {
    titleId: "Algoritma",
    titleEn: "Algorithms",
    subId: "10:00 · R.302",
    subEn: "10:00 · Rm 302",
    compactVal: "10:00",
  },
  text_snippet: {
    titleId: ";tq",
    titleEn: ";tq",
    subId: "Template",
    subEn: "Snippet",
    compactVal: "</>",
  },
  drop_zone_mini: {
    titleId: "Drop Zone",
    titleEn: "Drop Zone",
    subId: "3 file",
    subEn: "3 files",
    compactVal: "3",
  },
  pantau_sistem: {
    titleId: "CPU 34%",
    titleEn: "CPU 34%",
    subId: "RAM 61%",
    subEn: "RAM 61%",
    compactVal: "34%",
  },
  jaringan: {
    titleId: "↓ 48 Mb/s",
    titleEn: "↓ 48 Mbps",
    subId: "24 ms",
    subEn: "24 ms",
    compactVal: "↓48",
  },
  baterai_daya: {
    titleId: "87%",
    titleEn: "87%",
    subId: "3j 40m",
    subEn: "3h 40m",
    compactVal: "87%",
  },
  output_audio: {
    titleId: "AirPods Pro",
    titleEn: "AirPods Pro",
    subId: "Vol 74%",
    subEn: "Vol 74%",
    compactVal: "74%",
  },
  desktop_virtual: {
    titleId: "Desktop 2",
    titleEn: "Desktop 2",
    subId: "2/3",
    subEn: "2/3",
    compactVal: "2",
  },
  mode_fokus: {
    titleId: "Fokus",
    titleEn: "Focus",
    subId: "Aktif",
    subEn: "On",
    compactVal: "On",
  },
  gpu_suhu: {
    titleId: "62°C",
    titleEn: "62°C",
    subId: "GPU 45%",
    subEn: "GPU 45%",
    compactVal: "62°",
  },
  penyimpanan: {
    titleId: "142 GB Bebas",
    titleEn: "142 GB Free",
    subId: "C:",
    subEn: "C:",
    compactVal: "142G",
  },
  privasi_kamera_mic: {
    titleId: "Kam",
    titleEn: "Cam",
    subId: "Mic",
    subEn: "Mic",
    compactVal: "Ok",
  },
  mixer_suara: {
    titleId: "Mixer",
    titleEn: "Mixer",
    subId: "4 app",
    subEn: "4 apps",
    compactVal: "80%",
  },
  baterai_perangkat: {
    titleId: "Headset",
    titleEn: "Headset",
    subId: "92%",
    subEn: "92%",
    compactVal: "92%",
  },
  hotspot_vpn: {
    titleId: "VPN ON",
    titleEn: "VPN ON",
    subId: "SG-01",
    subEn: "SG-01",
    compactVal: "ON",
  },
  sedang_diputar: {
    titleId: "Like I Want You",
    titleEn: "Like I Want You",
    subId: "GIVEON",
    subEn: "GIVEON",
    compactVal: "Play",
  },
  cuaca: {
    titleId: "29°C",
    titleEn: "29°C",
    subId: "Cerah",
    subEn: "Clear",
    compactVal: "29°",
  },
  jam_dunia: {
    titleId: "11:42",
    titleEn: "11:42",
    subId: "Tokyo · JKT",
    subEn: "Tokyo · JKT",
    compactVal: "11:42",
  },
  visualizer: {
    titleId: "Spektrum",
    titleEn: "Spectrum",
    subId: "Aktif",
    subEn: "Live",
    compactVal: "EQ",
  },
  kontrol_media: {
    titleId: "Kontrol",
    titleEn: "Controls",
    subId: "Media",
    subEn: "Media",
    compactVal: "Play",
  },
  kutipan_harian: {
    titleId: "Fokus pada progres...",
    titleEn: "Focus on progress...",
    subId: "Gili",
    subEn: "Gili",
    compactVal: "“",
  },
  suara_ambient: {
    titleId: "Hujan · 45%",
    titleEn: "Rain · 45%",
    subId: "Ambient",
    subEn: "Ambient",
    compactVal: "45%",
  },
  progres_hari: {
    titleId: "64%",
    titleEn: "64%",
    subId: "Sisa 8j",
    subEn: "8h left",
    compactVal: "64%",
  },
  waktu_sholat: {
    titleId: "Dzuhur 11:54",
    titleEn: "Dhuhr 11:54",
    subId: "-18m",
    subEn: "-18m",
    compactVal: "11:54",
  },
  kualitas_udara: {
    titleId: "AQI 38 · Baik",
    titleEn: "AQI 38 · Good",
    subId: "Bandung",
    subEn: "Bandung",
    compactVal: "38",
  },
  check_in_mood: {
    titleId: "Tenang",
    titleEn: "Calm",
    subId: "Mood",
    subEn: "Mood",
    compactVal: "Ok",
  },
  istirahat_mata: {
    titleId: "14m lagi",
    titleEn: "14m left",
    subId: "20-20-20",
    subEn: "20-20-20",
    compactVal: "14m",
  },
  kuota_ai: {
    titleId: "AI 84%",
    titleEn: "AI 84%",
    subId: "CL 78 · AG 92 · CX 82",
    subEn: "CL 78 · AG 92 · CX 82",
    compactVal: "84%",
  },
};

export function pickPreviewCopy(
  spec: IosFancyPreviewCopy,
  lang: Language
): { title: string; sub: string; compactVal: string } {
  return {
    title: lang === "en" ? spec.titleEn : spec.titleId,
    sub: lang === "en" ? spec.subEn : spec.subId,
    compactVal: spec.compactVal,
  };
}

export type IosFancyModuleKey =
  | "acara_berikutnya"
  | "to_do_fokus"
  | "pomodoro"
  | "catat_cepat"
  | "clipboard"
  | "water_tracker"
  | "kalender_mini"
  | "streak_kebiasaan"
  | "tangkap_layar"
  | "peluncur_cepat"
  | "hitung_mundur"
  | "kalkulator_konverter"
  | "waktu_layar"
  | "jadwal_kelas"
  | "text_snippet"
  | "drop_zone_mini"
  | "pantau_sistem"
  | "jaringan"
  | "baterai_daya"
  | "output_audio"
  | "desktop_virtual"
  | "mode_fokus"
  | "gpu_suhu"
  | "penyimpanan"
  | "privasi_kamera_mic"
  | "mixer_suara"
  | "baterai_perangkat"
  | "hotspot_vpn"
  | "sedang_diputar"
  | "cuaca"
  | "jam_dunia"
  | "visualizer"
  | "kontrol_media"
  | "kutipan_harian"
  | "suara_ambient"
  | "progres_hari"
  | "waktu_sholat"
  | "kualitas_udara"
  | "check_in_mood"
  | "istirahat_mata"
  | "kuota_ai";

export interface IosFancyThemeSpec {
  background: string;
  borderColor: string;
  accent: string;
  lightSurface?: boolean;
}

const DARK_GLASS_BORDER = "rgba(255, 255, 255, 0.14)";
const LIGHT_GLASS_BORDER = "rgba(255, 255, 255, 0.36)";

export const IOS_FANCY_THEMES: Record<IosFancyModuleKey, IosFancyThemeSpec> = {
  acara_berikutnya: {
    background: "linear-gradient(135deg, #1d4ed8 0%, #1e40af 55%, #172554 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
  to_do_fokus: {
    background: "linear-gradient(135deg, #6b1d30 0%, #881d38 55%, #4a1222 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#ff5a5f",
  },
  pomodoro: {
    background: "linear-gradient(135deg, #7c2d12 0%, #b4472a 52%, #5c1c14 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fb7185",
  },
  catat_cepat: {
    background: "linear-gradient(180deg, #2d2719 0%, #201c14 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#facc15",
  },
  clipboard: {
    background: "linear-gradient(135deg, #3b3773 0%, #4c468f 55%, #2d295c 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#818cf8",
  },
  water_tracker: {
    background: "linear-gradient(180deg, #1b6b83 0%, #16546b 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
  kalender_mini: {
    background: "linear-gradient(135deg, #202024 0%, #18181b 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#ef4444",
  },
  streak_kebiasaan: {
    background: "linear-gradient(135deg, #6b3410 0%, #9a4a16 55%, #4a2109 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fb923c",
  },
  tangkap_layar: {
    background: "linear-gradient(135deg, #4b5563 0%, #374151 55%, #1f2937 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#e2e8f0",
  },
  peluncur_cepat: {
    background: "linear-gradient(135deg, #27272a 0%, #3f3f46 55%, #18181b 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#c084fc",
  },
  hitung_mundur: {
    background: "linear-gradient(135deg, #1e1b6e 0%, #312e81 55%, #171554 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#a5b4fc",
  },
  kalkulator_konverter: {
    background: "linear-gradient(135deg, #242428 0%, #1c1c1e 60%, #141416 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#ff9500",
  },
  waktu_layar: {
    background: "linear-gradient(135deg, #162938 0%, #1e3a4c 55%, #111e2a 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
  jadwal_kelas: {
    background: "linear-gradient(135deg, #172554 0%, #1e3a8a 55%, #0f1b3d 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
  text_snippet: {
    background: "linear-gradient(135deg, #182a2c 0%, #1f3a3c 55%, #122022 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#34d399",
  },
  drop_zone_mini: {
    background: "linear-gradient(135deg, #1e3a8a 0%, #2563eb 55%, #1d4ed8 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#93c5fd",
  },
  pantau_sistem: {
    background: "linear-gradient(180deg, #0b241d 0%, #071411 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#34d399",
  },
  jaringan: {
    background: "linear-gradient(180deg, #0b2942 0%, #071626 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
  baterai_daya: {
    background: "linear-gradient(135deg, #092c1d 0%, #14532d 55%, #071d14 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#22c55e",
  },
  output_audio: {
    background: "linear-gradient(135deg, #9ca3af 0%, #cbd5e1 52%, #64748b 100%)",
    borderColor: LIGHT_GLASS_BORDER,
    accent: "#0f172a",
    lightSurface: true,
  },
  desktop_virtual: {
    background: "linear-gradient(135deg, #27446b 0%, #3b638f 55%, #1d3454 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#60a5fa",
  },
  mode_fokus: {
    background: "linear-gradient(135deg, #281959 0%, #3c2485 55%, #1c1240 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#6d4aff",
  },
  gpu_suhu: {
    background: "linear-gradient(135deg, #5c2c0e 0%, #7c3f16 45%, #2b1307 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fb923c",
  },
  penyimpanan: {
    background: "linear-gradient(135deg, #1b2230 0%, #273044 55%, #131822 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
  privasi_kamera_mic: {
    background: "linear-gradient(135deg, #24272c 0%, #2f333a 55%, #1a1d22 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#4ade80",
  },
  mixer_suara: {
    background: "linear-gradient(180deg, #272a34 0%, #1c1e26 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#a78bfa",
  },
  baterai_perangkat: {
    background: "linear-gradient(135deg, #102620 0%, #15352c 55%, #0c1b18 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#34d399",
  },
  hotspot_vpn: {
    background: "linear-gradient(135deg, #0d2e3d 0%, #114357 55%, #091f2a 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#34d399",
  },
  sedang_diputar: {
    background: "linear-gradient(135deg, #4c1122 0%, #70192f 52%, #290b16 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#f472b6",
  },
  cuaca: {
    background: "linear-gradient(155deg, #2b64b8 0%, #5b89c9 54%, #9e8d84 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fbbf24",
  },
  jam_dunia: {
    background: "linear-gradient(135deg, #0f172a 0%, #1e293b 52%, #475569 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fb923c",
  },
  visualizer: {
    background: "linear-gradient(135deg, #2b103f 0%, #6b1d6d 55%, #171b3d 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#e879f9",
  },
  kontrol_media: {
    background: "linear-gradient(135deg, #252834 0%, #34394a 55%, #191c25 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#e2e8f0",
  },
  kutipan_harian: {
    background: "linear-gradient(135deg, #4b3f35 0%, #5c4d41 55%, #342b24 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fbbf24",
  },
  suara_ambient: {
    background: "linear-gradient(135deg, #1b2847 0%, #2a3d66 55%, #141e38 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#7dd3fc",
  },
  progres_hari: {
    background: "linear-gradient(145deg, #3c65a6 0%, #7d86a8 48%, #c79a82 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#fbbf24",
  },
  waktu_sholat: {
    background: "linear-gradient(135deg, #164e4d 0%, #1e3a5f 55%, #2b3563 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#5eead4",
  },
  kualitas_udara: {
    background: "linear-gradient(135deg, #0d5c46 0%, #157a5d 55%, #0a4031 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#34d399",
  },
  check_in_mood: {
    background: "linear-gradient(135deg, #fde6c4 0%, #f5d0dc 50%, #c8b6f0 100%)",
    borderColor: LIGHT_GLASS_BORDER,
    accent: "#ec4899",
    lightSurface: true,
  },
  istirahat_mata: {
    background: "linear-gradient(135deg, #5e8f81 0%, #7aa899 55%, #4d7c70 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#d1fae5",
  },
  kuota_ai: {
    background: "linear-gradient(135deg, #16203a 0%, #1e3252 55%, #0f172a 100%)",
    borderColor: DARK_GLASS_BORDER,
    accent: "#38bdf8",
  },
};

import { emit } from "./tauriEvent";
import {
  MOCK_AUDIO_ENDPOINTS,
  MOCK_AUDIO_SESSIONS,
  MOCK_GPU_TELEMETRY,
  MOCK_MEDIA_STATE,
  MOCK_RECENT_FILES,
  MOCK_SYSTEM_METRICS,
  MOCK_TRAY_APPS,
  NEUTRAL_PINNED_APPS,
} from "./tauriMockData";

const COMMAND_RESPONSES: Record<string, () => unknown> = {
  get_username: () => "Studio Gili",
  get_windows_pinned_apps: () => NEUTRAL_PINNED_APPS,
  get_start_menu_apps: () => NEUTRAL_PINNED_APPS,
  get_running_windows: () => [],
  get_recent_files: () => MOCK_RECENT_FILES,
  get_tray_background_apps: () => MOCK_TRAY_APPS,
  get_audio_endpoints: () => MOCK_AUDIO_ENDPOINTS,
  get_audio_sessions: () => MOCK_AUDIO_SESSIONS,
  get_master_volume: () => 0.72,
  get_master_mute: () => false,
  get_spatial_audio_status: () => ({
    format_name: "Windows Sonic",
    is_enabled: true,
    supported: true,
  }),
  get_brightness: () => 78,
  get_quick_toggles_state: () => ({
    airplane_mode: false,
    battery_saver: false,
    night_light: false,
    hotspot_enabled: false,
    dnd_enabled: false,
  }),
  get_accessibility_state: () => ({
    magnifier: false,
    colorFilter: false,
    narrator: false,
    monoAudio: false,
    liveCaptions: false,
  }),
  get_wifi_status: () => ({
    enabled: true,
    connected_ssid: "WiFi-Studio-5G",
    networks: [
      {
        ssid: "WiFi-Studio-5G",
        signal: 92,
        is_connected: true,
        is_secure: true,
        is_saved: true,
      },
      {
        ssid: "Workspace-Guest",
        signal: 64,
        is_connected: false,
        is_secure: true,
        is_saved: false,
      },
    ],
  }),
  get_bluetooth_status: () => ({
    enabled: true,
    connected_name: "Studio Buds",
    devices: [
      { name: "Studio Buds", is_connected: true, battery: 88 },
      { name: "Keyboard Nirkabel", is_connected: false, battery: 75 },
    ],
  }),
  get_system_power_info: () => ({
    is_charging: false,
    percent: 92,
    seconds_remaining: null,
  }),
  get_battery_status: () => [false, 92],
  get_gpu_telemetry: () => MOCK_GPU_TELEMETRY,
  get_current_media_state: () => MOCK_MEDIA_STATE,
  get_lyrics_offset: () => 0,
  get_windows_dnd: () => false,
  get_hotspot_status: () => false,
  get_vpn_status: () => ({ connected: false, name: "" }),
  read_clipboard_text: () => "Catatan Studio Gili - Revisi Final",
  get_desktop_luminance: () => 0.14,
  get_available_monitors: () => [
    {
      id: "mon-1",
      name: "Monitor Utama",
      width: 1920,
      height: 1080,
      is_primary: true,
    },
    {
      id: "mon-2",
      name: "Monitor Kedua",
      width: 2560,
      height: 1440,
      is_primary: false,
    },
  ],
  get_taskbar_pro_status: () => ({
    isPackagedMsix: false,
    hasPro: true,
    isLocked: false,
    source: "nsis_free",
    offerToken: "gili_taskbar_pro",
    storeId: null,
    productTitle: null,
    formattedPrice: null,
    checking: false,
    lastError: null,
  }),
  get_secure_ai_key: () => "sk-gili-demo-key",
  save_secure_ai_key: () => null,
  save_navbar_config: () => null,
  subscribe_system_metrics: () => {
    void emit("gili-system-metrics", MOCK_SYSTEM_METRICS);
    return null;
  },
};

interface ActiveAiStream {
  streamId: string;
  sentLength: number;
  doneSent: boolean;
}

let currentAiStream: ActiveAiStream | null = null;
let targetAiText = "";
let targetAiComplete = false;

export function syncVideoAiStreamState(text: string, complete: boolean): void {
  targetAiText = text;
  targetAiComplete = complete;
  flushAiStream();
}

export function resetVideoAiStreamState(): void {
  currentAiStream = null;
  targetAiText = "";
  targetAiComplete = false;
}

function flushAiStream(): void {
  const stream = currentAiStream;
  if (!stream) return;

  if (targetAiText.length > stream.sentLength) {
    const delta = targetAiText.slice(stream.sentLength);
    stream.sentLength = targetAiText.length;
    const ssePayload = `data: ${JSON.stringify({
      choices: [{ delta: { content: delta } }],
    })}\n\n`;
    void emit(`ai-stream-chunk:${stream.streamId}`, ssePayload);
  }

  if (targetAiComplete && !stream.doneSent) {
    stream.doneSent = true;
    void emit(`ai-stream-chunk:${stream.streamId}`, "data: [DONE]\n\n");
    void emit(`ai-stream-done:${stream.streamId}`);
  }
}

export async function invoke<T>(
  cmd: string,
  args?: Record<string, unknown>,
): Promise<T> {
  if (cmd === "ai_http_stream") {
    const streamId = String(args?.streamId ?? args?.stream_id ?? "");
    if (streamId) {
      currentAiStream = { streamId, sentLength: 0, doneSent: false };
      queueMicrotask(() => flushAiStream());
    }
    return null as T;
  }

  if (cmd === "cancel_ai_http_stream") {
    const streamId = String(args?.streamId ?? args?.stream_id ?? "");
    if (!streamId || currentAiStream?.streamId === streamId) {
      currentAiStream = null;
    }
    return null as T;
  }

  const resolver = COMMAND_RESPONSES[cmd];
  return (resolver ? resolver() : null) as T;
}

export function convertFileSrc(filePath: string): string {
  if (filePath.startsWith("data:") || filePath.startsWith("http")) {
    return filePath;
  }
  return NEUTRAL_PINNED_APPS[4].icon_base64;
}

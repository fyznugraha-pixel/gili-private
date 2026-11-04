import { invoke } from "@tauri-apps/api/core";

export type HandleType = "phone" | "username" | "id" | "email" | "none";

export type ClickStrategy =
  | "active_toast"
  | "notification_center"
  | "in_app_search"
  | "activate_app"
  | "deep_link";

export interface ChatContactEntry {
  appId: string;
  normalizedName: string;
  displayName: string;
  handle: string;
  updatedAt: number;
}

export interface ChatAdapterMeta {
  id: string;
  displayName: string;
  handleType: HandleType;
  enabled: boolean;
  aumidPatterns: string[];
  processPatterns: string[];
  protocolScheme?: string | null;
  protocolRegistered: boolean;
  supportsQuickSwitcher: boolean;
  quickSwitcherLabel?: string | null;
}

export interface ChatClickSettingsPayload {
  adapters: ChatAdapterMeta[];
  strategyOrder: ClickStrategy[];
  contacts: ChatContactEntry[];
}

export interface StageTimingRecord {
  stage: string;
  durationMs: number;
  success: boolean;
  detail?: string | null;
}

export interface ClickTimingReport {
  timestampMs: number;
  appId: string;
  strategyUsed?: ClickStrategy | null;
  cacheHit: boolean;
  bannerEnabled: boolean;
  totalMs: number;
  stages: StageTimingRecord[];
}

export interface DumpToastTreeResult {
  filePath: string;
  windowsFound: number;
  elementsDumped: number;
  preview: string;
}

export interface ChatClickResponse {
  status: "opened" | "failed";
  strategyUsed?: ClickStrategy | null;
  appId?: string | null;
  appDisplayName?: string | null;
  sender?: string | null;
  normalizedSender?: string | null;
  handleType?: HandleType | null;
  isGroup: boolean;
  message?: string | null;
  timings?: ClickTimingReport | null;
}

export interface PendingHandlePrompt {
  appId: string;
  appDisplayName: string;
  sender: string;
  normalizedSender: string;
  handleType: HandleType;
  aumid?: string;
  rawTitle: string;
}

export async function handleChatNotificationClick(params: {
  appName: string;
  aumid?: string;
  title: string;
  body?: string;
  skipHandlePrompt?: boolean;
}): Promise<ChatClickResponse> {
  return invoke<ChatClickResponse>("handle_chat_notification_click", {
    appName: params.appName,
    aumid: params.aumid ?? null,
    title: params.title,
    body: params.body ?? null,
    skipHandlePrompt: true,
  });
}

export async function saveChatContactAndOpen(params: {
  appId: string;
  sender: string;
  handle: string;
  aumid?: string;
}): Promise<ChatClickResponse> {
  return invoke<ChatClickResponse>("save_chat_contact_and_open", {
    appId: params.appId,
    sender: params.sender,
    handle: params.handle,
    aumid: params.aumid ?? null,
  });
}

export async function getChatClickSettings(): Promise<ChatClickSettingsPayload> {
  return invoke<ChatClickSettingsPayload>("get_chat_click_settings");
}

export async function saveChatClickSettings(params: {
  adaptersEnabled: Record<string, boolean>;
  strategyOrder: ClickStrategy[];
}): Promise<ChatClickSettingsPayload> {
  return invoke<ChatClickSettingsPayload>("save_chat_click_settings", {
    adaptersEnabled: params.adaptersEnabled,
    strategyOrder: params.strategyOrder,
  });
}

export async function upsertChatContact(params: {
  appId: string;
  displayName: string;
  handle: string;
}): Promise<ChatClickSettingsPayload> {
  return invoke<ChatClickSettingsPayload>("upsert_chat_contact", {
    appId: params.appId,
    displayName: params.displayName,
    handle: params.handle,
  });
}

export async function deleteChatContact(params: {
  appId: string;
  normalizedName: string;
}): Promise<ChatClickSettingsPayload> {
  return invoke<ChatClickSettingsPayload>("delete_chat_contact", {
    appId: params.appId,
    normalizedName: params.normalizedName,
  });
}

export async function dumpToastTree(params?: {
  openNotificationCenter?: boolean;
  delayMs?: number;
}): Promise<DumpToastTreeResult> {
  return invoke<DumpToastTreeResult>("dump_toast_tree", {
    openNotificationCenter: params?.openNotificationCenter ?? false,
    delayMs: params?.delayMs ?? 0,
  });
}

export async function getChatClickDebugTimings(): Promise<ClickTimingReport[]> {
  return invoke<ClickTimingReport[]>("get_chat_click_debug_timings");
}

export async function clearChatClickDebugTimings(): Promise<void> {
  return invoke<void>("clear_chat_click_debug_timings");
}

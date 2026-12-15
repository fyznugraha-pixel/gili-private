import { invoke } from "@tauri-apps/api/core";
import type {
  AiChatMessage,
  AiConversation,
  AiProviderId,
} from "../components/ui/aichat/AiChatTypes";
import {
  AI_MODELS,
  loadActiveProvider,
  loadSavedBaseUrls,
  recordTokenUsage,
  saveActiveProvider,
} from "./aiChatService";
import {
  getActiveConversationId,
  getConversations,
  mergeExternalConversations,
} from "./aiConversationService";
import {
  getRegisteredModels,
  getSavedCustomModels,
  loadActiveModel,
  saveActiveModel,
} from "./aiModelRegistry";
import { loadRouterConfig } from "./aiRouterService";
import { getGiliFreeEndpoint, getInstallId } from "./giliFreeService";

const ALL_PROVIDERS: AiProviderId[] = [
  "openai",
  "claude",
  "gemini",
  "deepseek",
  "openrouter",
  "grok",
  "custom",
];

function isTauriRuntime(): boolean {
  return (
    typeof window !== "undefined" &&
    Boolean((window as unknown as Record<string, unknown>).__TAURI_INTERNALS__)
  );
}

function toValidProvider(raw: string): AiProviderId {
  if ((ALL_PROVIDERS as string[]).includes(raw)) return raw as AiProviderId;
  return "openai";
}

export function syncAiChatConfigToNative(overrides?: {
  activeProvider?: string;
  activeModelId?: string;
  activeModelName?: string;
}): void {
  if (!isTauriRuntime()) return;

  const routerCfg = loadRouterConfig();
  const useGiliFree = routerCfg.selectedMode === "gili-free";
  const provider = overrides?.activeProvider ?? (useGiliFree ? "gili_free" : loadActiveProvider());
  const activeModel =
    provider === "gili_free"
      ? { id: "gili-free", name: "Gemini Flash-Lite (Free)" }
      : loadActiveModel(provider as AiProviderId);

  const registeredModels: Record<string, Array<{ id: string; name: string }>> = {};
  const customModels: Record<string, Array<{ id: string; name: string }>> = {};
  for (const prov of ALL_PROVIDERS) {
    const reg = getRegisteredModels(prov);
    if (reg.length > 0) {
      registeredModels[prov] = reg.slice(0, 8).map((m) => ({ id: m.id, name: m.name }));
    }
    const cust = getSavedCustomModels(prov);
    if (cust.length > 0) {
      customModels[prov] = cust.slice(0, 8).map((m) => ({ id: m.id, name: m.name }));
    }
  }

  const payload = {
    activeProvider: provider,
    activeModelId: overrides?.activeModelId ?? activeModel.id,
    activeModelName: overrides?.activeModelName ?? activeModel.name,
    baseUrls: loadSavedBaseUrls(),
    registeredModels,
    customModels,
    giliFreeUrl: getGiliFreeEndpoint(),
    giliClientToken: (import.meta.env.VITE_GILI_CLIENT_TOKEN ?? "").trim(),
    installId: getInstallId(),
  };

  invoke("sync_native_unified_store_section", {
    section: "ai_chat_config",
    payload,
  }).catch(() => {});
}

interface NativeSyncBundle {
  activeConversationId?: string;
  activeProvider?: string;
  activeModelId?: string;
  activeModelLabel?: string;
  conversations?: Array<{
    id: string;
    title: string;
    provider?: string;
    modelId?: string;
    updatedAtMs?: number;
    messages?: Array<{
      id: string;
      role: string;
      content: string;
      modelName?: string;
      isError?: boolean;
      actions?: Array<{
        actionType: string;
        success: boolean;
        message: string;
        tabTarget?: string;
      }>;
    }>;
  }>;
}

interface NativeUsageEvent {
  provider?: string;
  modelId?: string;
  modelName?: string;
  inputTokens?: number;
  outputTokens?: number;
}

export async function consumeNativeUsageIntoWebview(): Promise<boolean> {
  if (!isTauriRuntime()) return false;
  try {
    const queued = await invoke<NativeUsageEvent[]>("consume_native_ai_usage_queue");
    if (!Array.isArray(queued) || queued.length === 0) return false;
    for (const item of queued) {
      const inTok = Number(item.inputTokens) || 0;
      const outTok = Number(item.outputTokens) || 0;
      if (inTok <= 0 && outTok <= 0) continue;
      const prov = toValidProvider(item.provider || "openai");
      const mid = item.modelId || "gpt-4o-mini";
      const known =
        getRegisteredModels(prov).find((m) => m.id === mid) ||
        AI_MODELS.find((m) => m.id === mid) || {
          id: mid,
          name: item.modelName || mid,
          provider: prov,
          description: "",
          tier: "Fast" as const,
          inputCostPer1M: 0.25,
          outputCostPer1M: 1.0,
        };
      recordTokenUsage(known, inTok, outTok);
    }
    return true;
  } catch {
    return false;
  }
}

export async function pullNativeAiSyncIntoWebview(): Promise<{
  conversationsChanged: boolean;
  usageChanged: boolean;
  activeConversationId: string | null;
}> {
  if (!isTauriRuntime()) {
    return { conversationsChanged: false, usageChanged: false, activeConversationId: null };
  }

  const usageChanged = await consumeNativeUsageIntoWebview();
  try {
    const bundle = await invoke<NativeSyncBundle>("get_native_ai_chat_sync_bundle");
    const rawConvs = Array.isArray(bundle?.conversations) ? bundle.conversations : [];
    const mapped: AiConversation[] = rawConvs
      .filter((c) => c && c.id && Array.isArray(c.messages) && c.messages.length > 0)
      .map((c) => {
        const prov = toValidProvider(c.provider || "openai");
        const modelId = c.modelId || "gpt-4o-mini";
        const ts = Number(c.updatedAtMs) || Date.now();
        const msgs: AiChatMessage[] = (c.messages || []).map((m) => ({
          id: m.id,
          role: m.role === "user" ? "user" : "assistant",
          content: m.content || "",
          timestamp: ts,
          provider: m.role === "assistant" ? prov : undefined,
          modelId: m.role === "assistant" ? modelId : undefined,
          modelName: m.modelName || undefined,
          error: m.isError ? m.content || "Error" : undefined,
          notchActions: Array.isArray(m.actions) && m.actions.length > 0
            ? m.actions.map((a) => ({
                type: a.actionType,
                success: a.success,
                message: a.message,
                tabTarget: a.tabTarget || undefined,
              }))
            : undefined,
        }));
        return {
          id: c.id,
          title: c.title || "AI Chat",
          providerId: prov,
          modelId,
          messages: msgs,
          createdAt: ts,
          updatedAt: ts,
          totalTokens: 0,
        };
      });

    const conversationsChanged = mergeExternalConversations(
      mapped,
      bundle?.activeConversationId || null
    );
    return {
      conversationsChanged,
      usageChanged,
      activeConversationId: bundle?.activeConversationId || null,
    };
  } catch {
    return { conversationsChanged: false, usageChanged, activeConversationId: null };
  }
}

export function pushWebviewConversationsToNative(): void {
  if (!isTauriRuntime()) return;
  const convs = getConversations()
    .filter((c) => c.messages.length > 0)
    .slice(0, 20)
    .map((c) => ({
      id: c.id,
      title: c.title,
      provider: c.providerId,
      modelId: c.modelId,
      updatedAtMs: c.updatedAt || Date.now(),
      messages: c.messages.slice(-32).map((m) => ({
        id: m.id,
        role: m.role === "user" ? "user" : "assistant",
        content: m.content || "",
        modelName: m.modelName || "",
        isError: Boolean(m.error),
        isStreaming: false,
        actions: (m.notchActions || []).map((a) => ({
          actionType: a.type,
          success: a.success,
          message: a.message,
          tabTarget: a.tabTarget || "",
        })),
      })),
    }));

  invoke("sync_webview_ai_conversations", {
    conversations: convs,
    activeId: getActiveConversationId(),
  }).catch(() => {});
}

export function applyNativeModelChangeToWebview(
  providerRaw: string,
  modelId: string
): { provider: AiProviderId; modelId: string } | null {
  if (!providerRaw || !modelId || providerRaw === "gili_free") return null;
  const prov = toValidProvider(providerRaw);
  saveActiveProvider(prov);
  saveActiveModel(prov, modelId);
  return { provider: prov, modelId };
}

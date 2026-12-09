import React, { useEffect, useState } from "react";
import { listen } from "@tauri-apps/api/event";
import { load } from "@tauri-apps/plugin-store";
import { AiChatPanel, type AiChatHandoffPayload } from "./AiChatPanel";
import { getLanguage, setLanguage, type Language } from "../../../services/languageStore";

export const AiChatWindowApp: React.FC = () => {
  const [optLanguage, setOptLanguage] = useState<Language>(() => getLanguage());
  const [handoff, setHandoff] = useState<AiChatHandoffPayload | null>(() => {
    const raw = (window as any).__AI_CHAT_INITIAL_PROMPT__;
    if (typeof raw === "string" && raw.trim().length > 0) {
      return { initialPrompt: raw.trim(), nonce: Date.now() };
    }
    return null;
  });

  useEffect(() => {
    let active = true;
    load("settings.json", { autoSave: false })
      .then(async (store) => {
        const lang = await store.get<string>("opt_language");
        if (active && (lang === "id" || lang === "en")) {
          setLanguage(lang);
          setOptLanguage(lang);
        }
      })
      .catch(() => {});

    const unlistenPrompt = listen<string>("ai-chat-prompt", (event) => {
      const prompt = typeof event.payload === "string" ? event.payload.trim() : "";
      if (prompt) {
        setHandoff({ initialPrompt: prompt, nonce: Date.now() });
      }
    });

    const unlistenSync = listen<{ type?: string; key?: string; value?: unknown }>(
      "gili-settings-sync",
      (event) => {
        const payload = event.payload;
        if (payload?.type === "setting_key" && payload.key === "opt_language") {
          const next = payload.value === "id" ? "id" : "en";
          setLanguage(next);
          setOptLanguage(next);
        }
      }
    );

    return () => {
      active = false;
      unlistenPrompt.then((fn) => fn());
      unlistenSync.then((fn) => fn());
    };
  }, []);

  return (
    <div className="h-screen w-screen overflow-hidden bg-[#0c0e14] text-white flex flex-col">
      <div className="flex-1 min-h-0 flex flex-col p-2">
        <AiChatPanel
          optLanguage={optLanguage}
          handoff={handoff}
          onConsumeHandoff={() => setHandoff(null)}
        />
      </div>
    </div>
  );
};

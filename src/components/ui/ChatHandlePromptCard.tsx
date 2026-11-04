import React, { useEffect, useRef, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import {
  PendingHandlePrompt,
  handleChatNotificationClick,
  saveChatContactAndOpen,
} from "../../services/chatClickService";

interface ChatHandlePromptCardProps {
  prompt: PendingHandlePrompt;
  onComplete: () => void;
}

export const ChatHandlePromptCard: React.FC<ChatHandlePromptCardProps> = ({
  prompt,
  onComplete,
}) => {
  const [value, setValue] = useState("");
  const [error, setError] = useState<string | null>(null);
  const [submitting, setSubmitting] = useState(false);
  const inputRef = useRef<HTMLInputElement | null>(null);

  useEffect(() => {
    invoke("set_interactive_mode", { interactive: true }).catch(() => {});
    invoke("focus_notch_window").catch(() => {});
    const timer = window.setTimeout(() => {
      inputRef.current?.focus();
    }, 60);
    return () => {
      window.clearTimeout(timer);
      invoke("set_interactive_mode", { interactive: false }).catch(() => {});
    };
  }, []);

  const promptQuestion =
    prompt.handleType === "phone"
      ? `Nomor ${prompt.sender} di ${prompt.appDisplayName}?`
      : prompt.handleType === "username"
      ? `Username ${prompt.sender} di ${prompt.appDisplayName}?`
      : `Handle ${prompt.sender} di ${prompt.appDisplayName}?`;

  const placeholderText =
    prompt.handleType === "phone"
      ? "0812xxxx / 62812xxxx"
      : prompt.handleType === "username"
      ? "@username atau 0812xxxx"
      : "Masukkan ID / handle";

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    e.stopPropagation();
    const trimmed = value.trim();
    if (!trimmed) {
      setError("Masukkan nomor atau username terlebih dahulu");
      return;
    }
    setSubmitting(true);
    setError(null);
    try {
      await invoke("set_interactive_mode", { interactive: false }).catch(() => {});
      await saveChatContactAndOpen({
        appId: prompt.appId,
        sender: prompt.sender,
        handle: trimmed,
        aumid: prompt.aumid,
      });
      window.dispatchEvent(new CustomEvent("chat-contacts-updated"));
      onComplete();
    } catch (err) {
      await invoke("set_interactive_mode", { interactive: true }).catch(() => {});
      setError(typeof err === "string" ? err : "Format tidak valid");
      setSubmitting(false);
    }
  };

  const handleSkip = async (e: React.MouseEvent) => {
    e.stopPropagation();
    setSubmitting(true);
    try {
      await invoke("set_interactive_mode", { interactive: false }).catch(() => {});
      await handleChatNotificationClick({
        appName: prompt.appDisplayName,
        aumid: prompt.aumid,
        title: prompt.rawTitle || prompt.sender,
        skipHandlePrompt: true,
      });
    } catch {
      // Fallback handled in backend
    } finally {
      onComplete();
    }
  };

  return (
    <div
      onClick={(e) => e.stopPropagation()}
      onMouseDown={(e) => e.stopPropagation()}
      style={{
        display: "flex",
        flexDirection: "column",
        gap: 6,
        width: "100%",
        padding: "8px 12px",
        boxSizing: "border-box",
      }}
    >
      <div
        style={{
          display: "flex",
          alignItems: "center",
          justifyContent: "space-between",
          gap: 8,
        }}
      >
        <span
          style={{
            fontSize: 11.5,
            fontWeight: 600,
            color: "#f4f4f5",
            whiteSpace: "nowrap",
            overflow: "hidden",
            textOverflow: "ellipsis",
          }}
        >
          {promptQuestion}
        </span>
        <button
          type="button"
          onClick={handleSkip}
          disabled={submitting}
          style={{
            background: "rgba(255,255,255,0.08)",
            border: "1px solid rgba(255,255,255,0.12)",
            color: "#d4d4d8",
            fontSize: 10.5,
            fontWeight: 600,
            padding: "2px 8px",
            borderRadius: 6,
            cursor: "pointer",
            flexShrink: 0,
          }}
        >
          Lewati
        </button>
      </div>

      <form
        onSubmit={handleSubmit}
        style={{ display: "flex", alignItems: "center", gap: 6, width: "100%" }}
      >
        <input
          ref={inputRef}
          type="text"
          value={value}
          disabled={submitting}
          onChange={(e) => {
            setValue(e.target.value);
            if (error) setError(null);
          }}
          onKeyDown={(e) => {
            e.stopPropagation();
            if (e.key === "Escape") {
              handleSkip(e as unknown as React.MouseEvent);
            }
          }}
          placeholder={placeholderText}
          style={{
            flex: 1,
            minWidth: 0,
            height: 26,
            padding: "0 8px",
            borderRadius: 7,
            border: error
              ? "1px solid rgba(248,113,113,0.75)"
              : "1px solid rgba(255,255,255,0.16)",
            background: "rgba(0,0,0,0.45)",
            color: "#ffffff",
            fontSize: 11.5,
            outline: "none",
          }}
        />
        <button
          type="submit"
          disabled={submitting}
          style={{
            height: 26,
            padding: "0 10px",
            borderRadius: 7,
            border: "none",
            background: "#22c55e",
            color: "#052e16",
            fontSize: 11,
            fontWeight: 700,
            cursor: "pointer",
            flexShrink: 0,
          }}
        >
          Simpan
        </button>
      </form>

      {error && (
        <span
          style={{
            fontSize: 10,
            color: "#f87171",
            lineHeight: 1.2,
          }}
        >
          {error}
        </span>
      )}
    </div>
  );
};


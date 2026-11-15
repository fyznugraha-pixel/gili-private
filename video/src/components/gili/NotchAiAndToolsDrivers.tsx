import React, { useCallback, useMemo, useRef, useState } from "react";
import { ClipboardPanel, ClipboardItem } from "../../../../src/components/ui/ClipboardPanel";
import { QuickAiChatNotchCard } from "../../../../src/components/ui/aichat/QuickAiChatNotchCard";
import { DEMO_CLIPBOARD_ITEMS } from "../../shims/giliDemoFixtures";
import {
  resetVideoAiStreamState,
  syncVideoAiStreamState,
} from "../../shims/tauriCore";
import {
  clickButtonMatching,
  setReactInputValue,
  useGiliDomInteraction,
} from "../../shims/remotionInteractionDriver";

export interface QuickAiInteractionState {
  promptText: string;
  submitted?: boolean;
  streamedReplyText?: string;
  streamComplete?: boolean;
}

const noop = () => undefined;

function extractDomProbeText(raw: string): string {
  const withoutActionBlock = raw.replace(/```gili_action[\s\S]*$/g, "");
  const cleaned = withoutActionBlock
    .replace(/[*_`#[\]()>~-]/g, " ")
    .replace(/\s+/g, " ")
    .trim();
  if (!cleaned) return "";
  const words = cleaned.split(" ").filter((w) => w.length >= 2);
  return words.slice(-2).join(" ");
}

export const InteractiveQuickAiCard: React.FC<{
  interaction: QuickAiInteractionState;
  isIsland: boolean;
  onHeightChange: (height: number) => void;
}> = ({ interaction, isIsland, onHeightChange }) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const [sessionEpoch, setSessionEpoch] = useState(0);
  const wasSubmittedRef = useRef(false);

  const handleExpandedChange = useCallback(
    (expanded: boolean) => {
      onHeightChange(expanded ? 360 : 138);
    },
    [onHeightChange],
  );

  useGiliDomInteraction(
    "quick-ai",
    `${interaction.promptText}|${Boolean(interaction.submitted)}|${interaction.streamedReplyText ?? ""}|${Boolean(interaction.streamComplete)}`,
    () => {
      const root = containerRef.current;
      if (!root) return false;

      if (!interaction.submitted) {
        if (wasSubmittedRef.current) {
          wasSubmittedRef.current = false;
          resetVideoAiStreamState();
          setSessionEpoch((n) => n + 1);
          return false;
        }
        const input = root.querySelector<HTMLInputElement>('input:not([type="file"])');
        if (!input) return true;
        return !setReactInputValue(input, interaction.promptText);
      }

      wasSubmittedRef.current = true;
      const replyTarget = interaction.streamedReplyText ?? "";
      syncVideoAiStreamState(replyTarget, Boolean(interaction.streamComplete));

      const input = root.querySelector<HTMLInputElement>('input:not([type="file"])');
      if (input) {
        if (input.value !== interaction.promptText) {
          setReactInputValue(input, interaction.promptText);
          return false;
        }
        const sent = clickButtonMatching(root, (btn) => {
          const aria = btn.getAttribute("aria-label") ?? "";
          return /kirim|send/i.test(aria);
        });
        if (sent) return false;
      }

      if (!replyTarget) {
        return Boolean(root.querySelector(".animate-spin"));
      }

      if (interaction.streamComplete && root.querySelector(".animate-spin")) {
        return false;
      }

      const probe = extractDomProbeText(replyTarget);
      if (!probe) return true;
      const domText = (root.textContent ?? "").replace(/\s+/g, " ");
      return domText.includes(probe);
    },
  );

  return (
    <div ref={containerRef} className="w-full h-full">
      <QuickAiChatNotchCard
        key={sessionEpoch}
        isIsland={isIsland}
        shortcutLabel="CTRL + ALT + A"
        optLanguage="id"
        onExpandedChange={handleExpandedChange}
        onOpenFullChat={noop}
        onCancel={noop}
      />
    </div>
  );
};

export const InteractiveClipboardPanel: React.FC<{
  searchText: string;
  pinnedExtraId?: string;
}> = ({ searchText, pinnedExtraId }) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const [, setCopiedId] = useState<string | null>(null);

  const items = useMemo<ClipboardItem[]>(
    () =>
      DEMO_CLIPBOARD_ITEMS.map((item) =>
        pinnedExtraId && item.id === pinnedExtraId ? { ...item, pinned: true } : item,
      ),
    [pinnedExtraId],
  );

  useGiliDomInteraction("clipboard-search", searchText, () => {
    const root = containerRef.current;
    if (!root) return false;
    const input = root.querySelector<HTMLInputElement>("input");
    if (!input) return true;
    return !setReactInputValue(input, searchText);
  });

  return (
    <div ref={containerRef} className="w-full h-full">
      <ClipboardPanel
        items={items}
        onCopyItem={(item) => setCopiedId(item.id)}
        onCopyText={noop}
        onDeleteItem={noop}
        onTogglePinItem={noop}
        onClearAll={noop}
      />
    </div>
  );
};

import React, { useCallback, useMemo, useRef, useState } from "react";
import { QuickNoteNotchCard } from "../../../../src/components/ui/MiniNotePanel";
import { QuickTodoNotchCard } from "../../../../src/components/ui/QuickTodoNotchCard";
import type { MiniNoteItem, NoteColor } from "../../../../src/services/noteUtils";
import type { TodoItem } from "../../../../src/services/todoUtils";
import { DEMO_FIXED_TIMESTAMP, DEMO_MINI_NOTES } from "../../shims/giliDemoFixtures";
import {
  clickButtonMatching,
  normalizeButtonLabel,
  setReactInputValue,
  useGiliDomInteraction,
} from "../../shims/remotionInteractionDriver";
import { GILI_ACCENTS } from "../../theme/tokens";

export interface QuickTodoInteractionState {
  typedText: string;
  submitted?: boolean;
  checkedSavedTask?: boolean;
}

export interface QuickNoteInteractionState {
  typedText: string;
  color?: NoteColor;
  pinned?: boolean;
  submitted?: boolean;
}

const noop = () => undefined;

function buildQuickTodoItem(text: string, dueAt?: number | null): TodoItem {
  return {
    id: "todo-quick-demo",
    text,
    completed: false,
    createdAt: DEMO_FIXED_TIMESTAMP,
    dueAt: dueAt ?? undefined,
    reminders: dueAt ? [0, 10] : undefined,
  };
}

function buildQuickNoteItem(
  text: string,
  color: NoteColor,
  pinned: boolean,
): MiniNoteItem {
  return {
    id: "note-quick-demo",
    title: text.split("\n")[0]?.slice(0, 42) || "Catatan Cepat",
    content: text,
    color,
    pinned,
    updatedAt: DEMO_FIXED_TIMESTAMP,
  };
}

export function ensureQuickNoteBoardSeeded(
  text = "Ide Rilis v2: Liquid Glass + Dock Floating",
  color: NoteColor = "coral",
  pinned = true,
): void {
  if (typeof window === "undefined") return;
  try {
    const raw = window.localStorage.getItem("gili_mini_notes_v2");
    const parsed: MiniNoteItem[] = raw ? JSON.parse(raw) : DEMO_MINI_NOTES;
    const withoutDemo = Array.isArray(parsed)
      ? parsed.filter((n) => n.id !== "note-quick-demo")
      : [...DEMO_MINI_NOTES];
    const quickCard = buildQuickNoteItem(text, color, pinned);
    window.localStorage.setItem(
      "gili_mini_notes_v2",
      JSON.stringify([quickCard, ...withoutDemo]),
    );
  } catch {
    // Ignore storage quota errors
  }
}

export const InteractiveQuickTodoCard: React.FC<{
  interaction: QuickTodoInteractionState;
  baseItems: TodoItem[];
  isIsland: boolean;
  onHeightChange: (height: number) => void;
}> = ({ interaction, baseItems, isIsland, onHeightChange }) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const [savedTask, setSavedTask] = useState<TodoItem | null>(null);
  const [isSaved, setIsSaved] = useState(false);
  const [hasDue, setHasDue] = useState(false);
  const isSavedRef = useRef(false);
  isSavedRef.current = isSaved;

  const handleSave = useCallback((text: string, dueAt?: number | null) => {
    const created = buildQuickTodoItem(text, dueAt);
    setSavedTask(created);
    return created;
  }, []);

  const handleSavedChange = useCallback(
    (saved: boolean) => {
      setIsSaved(saved);
      onHeightChange(saved ? 330 : hasDue ? 246 : 204);
    },
    [hasDue, onHeightChange],
  );

  const handleDueChange = useCallback(
    (due: boolean) => {
      setHasDue(due);
      if (!isSavedRef.current) {
        onHeightChange(due ? 246 : 204);
      }
    },
    [onHeightChange],
  );

  const renderedTodos = useMemo(() => {
    if (!savedTask) return baseItems;
    return [
      { ...savedTask, completed: Boolean(interaction.checkedSavedTask) },
      ...baseItems,
    ];
  }, [baseItems, savedTask, interaction.checkedSavedTask]);

  useGiliDomInteraction(
    "quick-todo",
    `${interaction.typedText}|${Boolean(interaction.submitted)}`,
    () => {
      const root = containerRef.current;
      if (!root) return false;
      const inputSelector = 'input:not([type="datetime-local"]):not([type="checkbox"])';
      if (interaction.submitted) {
        if (isSavedRef.current) return true;
        const input = root.querySelector<HTMLInputElement>(inputSelector);
        if (input && input.value !== interaction.typedText) {
          setReactInputValue(input, interaction.typedText);
          return false;
        }
        clickButtonMatching(root, (btn) =>
          /^(simpan|save)/i.test(normalizeButtonLabel(btn)),
        );
        return false;
      }
      const input = root.querySelector<HTMLInputElement>(inputSelector);
      if (!input) return true;
      return !setReactInputValue(input, interaction.typedText);
    },
  );

  return (
    <div ref={containerRef} className="w-full h-full">
      <QuickTodoNotchCard
        todoItems={renderedTodos}
        optAccent={GILI_ACCENTS.sapphire}
        optLanguage="id"
        shortcutLabel="CTRL + ALT + T"
        isIsland={isIsland}
        onSave={handleSave}
        onToggleTodo={noop}
        onDeleteTodo={noop}
        onCancel={noop}
        onOpenTodoList={noop}
        onSavedStateChange={handleSavedChange}
        onDueStateChange={handleDueChange}
      />
    </div>
  );
};

export const InteractiveQuickNoteCard: React.FC<{
  interaction: QuickNoteInteractionState;
  isIsland: boolean;
  onHeightChange: (height: number) => void;
}> = ({ interaction, isIsland, onHeightChange }) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const [isSaved, setIsSaved] = useState(false);
  const isSavedRef = useRef(false);
  const selectedColorRef = useRef<NoteColor>("blue");
  isSavedRef.current = isSaved;

  const handleSave = useCallback((text: string, color: NoteColor, pinned: boolean) => {
    const created = buildQuickNoteItem(text, color, pinned);
    try {
      window.localStorage.setItem(
        "gili_mini_notes_v2",
        JSON.stringify([created, ...DEMO_MINI_NOTES]),
      );
    } catch {
      // Ignore storage quota errors
    }
    return created;
  }, []);

  const handleSavedChange = useCallback(
    (saved: boolean) => {
      setIsSaved(saved);
      onHeightChange(saved ? 330 : 156);
    },
    [onHeightChange],
  );

  useGiliDomInteraction(
    "quick-note",
    `${interaction.typedText}|${interaction.color ?? ""}|${Boolean(interaction.pinned)}|${Boolean(interaction.submitted)}`,
    () => {
      const root = containerRef.current;
      if (!root) return false;
      if (isSavedRef.current && interaction.submitted) return true;

      const textarea = root.querySelector("textarea");
      if (textarea && setReactInputValue(textarea, interaction.typedText)) {
        return false;
      }

      if (interaction.color && selectedColorRef.current !== interaction.color) {
        const clicked = clickButtonMatching(
          root,
          (btn) => btn.getAttribute("aria-label") === interaction.color,
        );
        if (clicked) {
          selectedColorRef.current = interaction.color;
          return false;
        }
      }

      const isAlreadyPinned = Boolean(
        Array.from(root.querySelectorAll("button")).find((btn) =>
          /disematkan|pinned/i.test(normalizeButtonLabel(btn)),
        ),
      );
      if (Boolean(interaction.pinned) !== isAlreadyPinned) {
        const clickedPin = clickButtonMatching(root, (btn) =>
          /sematkan|pin|disematkan|pinned/i.test(normalizeButtonLabel(btn)),
        );
        if (clickedPin) return false;
      }

      if (interaction.submitted && !isSavedRef.current) {
        clickButtonMatching(root, (btn) =>
          /^(simpan|save)/i.test(normalizeButtonLabel(btn)),
        );
        return false;
      }

      return true;
    },
  );

  return (
    <div ref={containerRef} className="w-full h-full">
      <QuickNoteNotchCard
        onSave={handleSave}
        onCancel={noop}
        onOpenNotesList={noop}
        onSavedStateChange={handleSavedChange}
        shortcutLabel="CTRL + SHIFT + N"
        isIsland={isIsland}
      />
    </div>
  );
};

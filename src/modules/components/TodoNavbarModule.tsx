import React, { useState, useEffect, useRef, useCallback } from "react";
import { Check, Plus, Trash2 } from "lucide-react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { Tooltip } from "../../components/ui/Tooltip";
import { makeTriggerA11yProps, TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import {
  TODO_STORAGE_KEY,
  type TodoItem,
  loadCanonicalTodos,
  addCanonicalTodo,
  toggleCanonicalTodo,
  deleteCanonicalTodo,
} from "../../services/todoUtils";
import { listenCrossWindowEvent } from "../../utils/crossWindowSync";
import { IosFancyTrigger } from "./IosFancyCard";

export const TodoNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const [suppressOuterTip, setSuppressOuterTip] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const [todos, setTodos] = useState<TodoItem[]>(() => loadCanonicalTodos());
  const [newTask, setNewTask] = useState("");

  const loadTodos = useCallback(() => {
    setTodos(loadCanonicalTodos());
  }, []);

  useEffect(() => {
    loadTodos();
    const unsubCross = listenCrossWindowEvent("gili_todos_updated", loadTodos);
    const onStorage = (e: StorageEvent) => {
      if (e.key === TODO_STORAGE_KEY || e.key === null) loadTodos();
    };
    window.addEventListener("storage", onStorage);
    return () => {
      unsubCross();
      window.removeEventListener("storage", onStorage);
    };
  }, [loadTodos]);

  const pendingTodos = todos.filter((t) => !t.completed);
  const topTodo = pendingTodos[0];

  const handleToggleTop = (e: React.MouseEvent) => {
    e.stopPropagation();
    if (!topTodo) {
      setIsOpen((v) => !v);
      return;
    }
    setTodos(toggleCanonicalTodo(topTodo.id));
  };

  const handleToggleItem = (id: string) => {
    setTodos(toggleCanonicalTodo(id));
  };

  const handleAddTodo = (e: React.FormEvent) => {
    e.preventDefault();
    const trimmed = newTask.trim();
    if (!trimmed) return;
    setTodos(addCanonicalTodo(trimmed));
    setNewTask("");
  };

  const handleDeleteTodo = (id: string) => {
    setTodos(deleteCanonicalTodo(id));
  };

  const handleTogglePopover = () => {
    if (!isOpen) loadTodos();
    setIsOpen((v) => !v);
  };

  const triggerTooltip = topTodo
    ? tx(
        lang,
        `Focus task: ${topTodo.text} (${pendingTodos.length} remaining)`,
        `Tugas fokus: ${topTodo.text} (${pendingTodos.length} belum selesai)`
      )
    : tx(
        lang,
        "All tasks completed · click to manage To-Do",
        "Semua tugas selesai · klik untuk kelola To-Do"
      );

  return (
    <>
      <Tooltip
        content={triggerTooltip}
        side={tooltipSide}
        disabled={isOpen || suppressOuterTip}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : undefined}
      >
        <IosFancyTrigger
          ref={anchorRef}
          asDiv
          moduleId="to_do_fokus"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleTogglePopover}
          backdrop={
            <span
              className="absolute inset-0 opacity-20"
              style={{
                backgroundImage:
                  "repeating-linear-gradient(-45deg, transparent 0px, transparent 6px, rgba(255,255,255,0.22) 6px, rgba(255,255,255,0.22) 10px)",
              }}
            />
          }
          {...makeTriggerA11yProps(
            handleTogglePopover,
            topTodo
              ? tx(
                  lang,
                  `Focus To-Do: ${topTodo.text}, ${pendingTodos.length} left`,
                  `To-Do Fokus: ${topTodo.text}, ${pendingTodos.length} tersisa`
                )
              : tx(
                  lang,
                  "Focus To-Do: All done",
                  "To-Do Fokus: Semua selesai"
                ),
            isOpen
          )}
          className={TRIGGER_FOCUS_RING}
        >
          {isCompact ? (
            <span className="relative z-[1] flex flex-col items-center justify-center leading-none">
              <Check size={15} className="text-white" strokeWidth={2.5} />
              {pendingTodos.length > 0 && (
                <span className="mt-0.5 px-1 rounded-[4px] bg-[#ff5a5f] text-[8px] font-bold text-white tabular-nums">
                  {pendingTodos.length}
                </span>
              )}
            </span>
          ) : (
            <span className="relative z-[1] flex items-center gap-2 min-w-0">
              <div
                className="shrink-0 flex items-center"
                onMouseEnter={() => setSuppressOuterTip(true)}
                onMouseLeave={() => setSuppressOuterTip(false)}
              >
                <Tooltip
                  content={
                    topTodo
                      ? tx(
                          lang,
                          "Complete directly from bar",
                          "Centang selesai langsung dari bar"
                        )
                      : tx(lang, "Done", "Selesai")
                  }
                  side={tooltipSide}
                  isLightMode={isLight}
                >
                  <button
                    type="button"
                    onClick={handleToggleTop}
                    className={`w-[18px] h-[18px] rounded-full border-[1.8px] flex items-center justify-center transition-colors shrink-0 cursor-pointer ${TRIGGER_FOCUS_RING} ${
                      topTodo
                        ? "border-rose-200/80 text-rose-200/75 hover:border-white hover:bg-white/15"
                        : "border-emerald-300 bg-emerald-400/25 text-emerald-100"
                    }`}
                  >
                    <Check size={10} strokeWidth={2.8} />
                  </button>
                </Tooltip>
              </div>
              <span className="text-[12px] font-bold text-white truncate max-w-[110px]">
                {topTodo ? topTodo.text : tx(lang, "All tasks done!", "Semua tugas beres!")}
              </span>
              {pendingTodos.length > 0 && (
                <span className="gili-preserve-white min-w-[18px] h-[18px] px-1 rounded-[6px] bg-[#ff5a5f] text-[10px] font-bold text-white flex items-center justify-center tabular-nums shrink-0 shadow-sm">
                  {pendingTodos.length}
                </span>
              )}
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={tx(lang, "Focus To-Do", "To-Do Fokus")}
        moduleId="to_do_fokus"
        currentView={view}
        config={config}
        width={280}
        needsKeyboardFocus={true}
      >
        <div className="flex flex-col gap-2.5">
          <form onSubmit={handleAddTodo} className="flex items-center gap-1.5">
            <input
              type="text"
              value={newTask}
              onChange={(e) => setNewTask(e.target.value)}
              placeholder={tx(lang, "Write a new task...", "Tulis tugas baru...")}
              className={`flex-1 min-w-0 h-7 px-2.5 rounded-[8px] bg-white/[0.06] border border-white/[0.12] text-[11.5px] text-white placeholder-zinc-400 ${TRIGGER_FOCUS_RING}`}
            />
            <Tooltip
              content={tx(lang, "Add task", "Tambah tugas")}
              side="top"
              isLightMode={isLight}
            >
              <button
                type="submit"
                className={`w-7 h-7 rounded-[8px] bg-[#3882F6] hover:bg-[#2563eb] text-[#ffffff] flex items-center justify-center transition-colors cursor-pointer shrink-0 ${TRIGGER_FOCUS_RING}`}
              >
                <Plus size={14} />
              </button>
            </Tooltip>
          </form>

          <div className="flex flex-col gap-1 max-h-[170px] overflow-y-auto pr-0.5">
            {todos.length === 0 ? (
              <div className="text-[11px] text-zinc-400 py-3 text-center">
                {tx(lang, "No tasks yet.", "Belum ada daftar tugas.")}
              </div>
            ) : (
              todos.map((item) => (
                <div
                  key={item.id}
                  className="w-full min-w-0 overflow-hidden flex items-center justify-between gap-2 px-2 py-1.5 rounded-[8px] bg-white/[0.04] hover:bg-white/[0.07] transition-colors"
                >
                  <button
                    type="button"
                    onClick={() => handleToggleItem(item.id)}
                    className={`flex items-center gap-2 flex-1 min-w-0 text-left cursor-pointer rounded ${TRIGGER_FOCUS_RING}`}
                  >
                    <span
                      className={`w-4 h-4 rounded-full border flex items-center justify-center shrink-0 transition-colors ${
                        item.completed
                          ? "bg-emerald-500 border-emerald-500 text-[#ffffff]"
                          : "border-zinc-400 hover:border-emerald-400"
                      }`}
                    >
                      {item.completed && <Check size={10} strokeWidth={3} />}
                    </span>
                    <span
                      className={`text-[11.5px] truncate min-w-0 ${
                        item.completed
                          ? "line-through text-zinc-400"
                          : "text-zinc-100"
                      }`}
                    >
                      {item.text}
                    </span>
                  </button>
                  <Tooltip
                    content={tx(lang, "Delete", "Hapus")}
                    side="top"
                    isLightMode={isLight}
                  >
                    <button
                      type="button"
                      onClick={() => handleDeleteTodo(item.id)}
                      className={`text-zinc-400 hover:text-rose-400 transition-colors cursor-pointer shrink-0 p-1 rounded ${TRIGGER_FOCUS_RING}`}
                    >
                      <Trash2 size={12} />
                    </button>
                  </Tooltip>
                </div>
              ))
            )}
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

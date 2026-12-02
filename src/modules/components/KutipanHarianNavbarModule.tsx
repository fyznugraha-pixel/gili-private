import React, { useState, useRef } from "react";
import { RefreshCw, Copy, Check } from "lucide-react";
import { NavbarModuleProps } from "../registry";
import { NavbarPopoverShell, useNavbarIsLightSurface } from "./NavbarPopoverShell";
import { copyTextToClipboard } from "../../utils/clipboard";
import { getLocalDateKey } from "../../utils/dateTime";
import { TRIGGER_FOCUS_RING } from "../../utils/triggerA11y";
import { getNavbarTooltipSide, tx, useTaskbarLang } from "../../services/taskbarI18n";
import { Tooltip } from "../../components/ui/Tooltip";
import { IosFancyTrigger } from "./IosFancyCard";

export const DAILY_QUOTES = [
  {
    en: "Start first, refine along the way.",
    id: "Mulai dulu, sempurnakan sambil jalan.",
  },
  {
    en: "Small progress each day adds up to big results.",
    id: "Sedikit kemajuan setiap hari menghasilkan hasil besar.",
  },
  {
    en: "Focus on progress, not perfection.",
    id: "Fokus pada progres, bukan kesempurnaan.",
  },
  {
    en: "Discipline is the bridge between goals and accomplishment.",
    id: "Disiplin adalah jembatan antara tujuan dan pencapaian.",
  },
  {
    en: "A short break is part of steady productivity.",
    id: "Istirahat sejenak adalah bagian dari produktivitas.",
  },
  {
    en: "Handle what matters most before urgent tasks take over.",
    id: "Kerjakan hal terpenting sebelum hal mendesak mengambil alih.",
  },
  {
    en: "Small consistency beats a brief burst of motivation.",
    id: "Konsistensi kecil mengalahkan lonjakan semangat sesaat.",
  },
];

const QUOTES = DAILY_QUOTES;

const QUOTE_KEY = "gili_quote_daily_v1";

function getInitialQuoteIdx(): number {
  const today = getLocalDateKey();
  try {
    const raw = localStorage.getItem(QUOTE_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      if (parsed?.date === today && typeof parsed.idx === "number") {
        return parsed.idx % QUOTES.length;
      }
    }
  } catch { }
  const now = new Date();
  const daySeed = now.getFullYear() * 366 + now.getMonth() * 31 + now.getDate();
  return daySeed % QUOTES.length;
}

export const KutipanHarianNavbarModule: React.FC<NavbarModuleProps> = ({
  view = "compact",
  config,
}) => {
  const lang = useTaskbarLang();
  const isLight = useNavbarIsLightSurface(config);
  const tooltipSide = getNavbarTooltipSide(config?.position);
  const isVertical = config?.position === "left" || config?.position === "right";
  const isCompact = view === "compact" || isVertical;
  const [isOpen, setIsOpen] = useState(false);
  const anchorRef = useRef<HTMLElement>(null);
  const [idx, setIdx] = useState<number>(getInitialQuoteIdx);
  const [copied, setCopied] = useState(false);

  const quoteItem = QUOTES[idx % QUOTES.length];
  const currentQuote = tx(lang, quoteItem.en, quoteItem.id);

  const handleNextQuote = () => {
    const nextIdx = (idx + 1) % QUOTES.length;
    setIdx(nextIdx);
    try {
      const nextQuote = QUOTES[nextIdx];
      localStorage.setItem(
        QUOTE_KEY,
        JSON.stringify({
          date: getLocalDateKey(),
          idx: nextIdx,
          text: tx(lang, nextQuote.en, nextQuote.id),
          author: "Gili",
        })
      );
      window.dispatchEvent(new Event("gili_quote_updated"));
    } catch { }
  };

  const handleCopy = async () => {
    const ok = await copyTextToClipboard(currentQuote);
    if (ok) {
      setCopied(true);
      setTimeout(() => setCopied(false), 1200);
    }
  };

  const handleToggle = () => setIsOpen((v) => !v);
  const titleText = tx(lang, "Daily Quote", "Kutipan Harian");

  return (
    <>
      <Tooltip
        content={`${titleText}: "${currentQuote}"`}
        side={tooltipSide}
        disabled={isOpen}
        isLightMode={isLight}
        wrapperClassName={isVertical ? "w-full" : ""}
      >
        <IosFancyTrigger
          ref={anchorRef}
          moduleId="kutipan_harian"
          variant={isCompact ? "compact" : "pill"}
          isVertical={isVertical}
          active={isOpen}
          onClick={handleToggle}
          aria-label={`${titleText}: ${currentQuote}`}
          aria-expanded={isOpen}
          aria-haspopup="dialog"
          className={TRIGGER_FOCUS_RING}
          backdrop={
            !isCompact ? (
              <span className="absolute left-1.5 -top-1 font-serif text-[34px] leading-none text-white/15 select-none">
                &ldquo;
              </span>
            ) : null
          }
        >
          {isCompact ? (
            <span className="relative z-[1] font-serif text-[26px] leading-none text-amber-100/80 pt-2 select-none">
              &ldquo;
            </span>
          ) : (
            <span className="relative z-[1] font-serif italic text-[11.5px] font-medium text-amber-50 truncate min-w-0 max-w-[155px] pl-1">
              {currentQuote}
            </span>
          )}
        </IosFancyTrigger>
      </Tooltip>

      <NavbarPopoverShell
        isOpen={isOpen}
        onClose={() => setIsOpen(false)}
        anchorRef={anchorRef}
        title={titleText}
        moduleId="kutipan_harian"
        currentView={view}
        config={config}
        width={268}
      >
        <div className="flex flex-col gap-2.5">
          <div className="p-3 rounded-[10px] bg-white/[0.04] border border-white/[0.08] text-[12px] italic text-zinc-100 leading-relaxed break-words">
            "{currentQuote}"
          </div>
          <div className="flex items-center gap-1.5">
            <button
              type="button"
              onClick={handleNextQuote}
              className={`flex-1 min-w-0 h-7 px-2 rounded-[7px] bg-pink-500/20 hover:bg-pink-500/30 text-[#f472b6] text-[11px] font-semibold flex items-center justify-center gap-1 cursor-pointer ${TRIGGER_FOCUS_RING}`}
            >
              <RefreshCw size={11} className="shrink-0" />
              <span className="truncate">{tx(lang, "Another Quote", "Kutipan Lain")}</span>
            </button>
            <button
              type="button"
              onClick={handleCopy}
              className={`h-7 px-2.5 shrink-0 rounded-[7px] bg-white/[0.06] hover:bg-white/[0.12] text-zinc-200 text-[11px] flex items-center gap-1 cursor-pointer ${TRIGGER_FOCUS_RING}`}
            >
              {copied ? (
                <Check size={11} className="text-emerald-400 shrink-0" />
              ) : (
                <Copy size={11} className="shrink-0" />
              )}
              <span>{copied ? tx(lang, "Copied", "Disalin") : tx(lang, "Copy", "Salin")}</span>
            </button>
          </div>
        </div>
      </NavbarPopoverShell>
    </>
  );
};

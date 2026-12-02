import React, { useEffect, useMemo, useRef, useState } from "react";
import { Check, Copy } from "lucide-react";
import { openUrl } from "@tauri-apps/plugin-opener";
import { t } from "../../../services/i18n";
import {
  parseMarkdownBlocks,
  parseMarkdownInline,
  type MarkdownInlineToken,
} from "../../../utils/aiMarkdown";

export interface AiMarkdownContentProps {
  content: string;
  isStreaming?: boolean;
  accentColor?: string;
  compact?: boolean;
  isLightMode?: boolean;
  className?: string;
}

const INDENT_CLASSES = ["pl-0", "pl-3.5", "pl-7"] as const;

function detectLightMode(explicit?: boolean): boolean {
  if (typeof explicit === "boolean") return explicit;
  if (typeof document === "undefined") return false;
  return (
    document.documentElement.classList.contains("light") ||
    Boolean(document.getElementById("notch-pill")?.classList.contains("light"))
  );
}

function renderInlineTokens(
  tokens: MarkdownInlineToken[],
  keyPrefix: string,
  isLight: boolean
): React.ReactNode[] {
  return tokens.map((tok, idx) => {
    const key = `${keyPrefix}-${idx}`;
    switch (tok.type) {
      case "text":
        return <React.Fragment key={key}>{tok.text}</React.Fragment>;
      case "bold":
        return (
          <strong key={key} className="font-semibold text-white">
            {renderInlineTokens(tok.children, key, isLight)}
          </strong>
        );
      case "italic":
        return (
          <em key={key} className="italic text-zinc-100">
            {renderInlineTokens(tok.children, key, isLight)}
          </em>
        );
      case "boldItalic":
        return (
          <strong key={key} className="font-semibold italic text-white">
            {renderInlineTokens(tok.children, key, isLight)}
          </strong>
        );
      case "strike":
        return (
          <s key={key} className="line-through text-zinc-400">
            {renderInlineTokens(tok.children, key, isLight)}
          </s>
        );
      case "code":
        return (
          <code
            key={key}
            className={`px-1.5 py-[1px] mx-[1px] rounded-[5px] border font-mono text-[0.88em] ${
              isLight
                ? "bg-black/[0.06] border-black/10 text-[#1d4ed8]"
                : "bg-white/[0.09] border-white/[0.1] text-[#93c5fd]"
            }`}
          >
            {tok.text}
          </code>
        );
      case "link":
        return (
          <a
            key={key}
            href={tok.href}
            onClick={(e) => {
              e.preventDefault();
              e.stopPropagation();
              openUrl(tok.href).catch(() => {});
            }}
            className={`underline underline-offset-2 cursor-pointer ${
              isLight
                ? "text-[#2563eb] hover:text-[#1d4ed8] decoration-[#2563eb]/50"
                : "text-[#60a5fa] hover:text-[#93c5fd] decoration-[#60a5fa]/50"
            }`}
          >
            {renderInlineTokens(tok.label, key, isLight)}
          </a>
        );
    }
  });
}

function renderLines(
  lines: string[],
  keyPrefix: string,
  isLight: boolean,
  cursor?: React.ReactNode
): React.ReactNode {
  return lines.map((line, lineIdx) => (
    <React.Fragment key={`${keyPrefix}-l-${lineIdx}`}>
      {lineIdx > 0 && <br />}
      {renderInlineTokens(parseMarkdownInline(line), `${keyPrefix}-l-${lineIdx}`, isLight)}
      {lineIdx === lines.length - 1 ? cursor : null}
    </React.Fragment>
  ));
}

const MarkdownCodeBlock: React.FC<{
  language: string;
  content: string;
  compact: boolean;
  isLight: boolean;
}> = ({ language, content, compact, isLight }) => {
  const [copied, setCopied] = useState(false);
  const timerRef = useRef<number | null>(null);

  useEffect(() => {
    return () => {
      if (timerRef.current !== null) window.clearTimeout(timerRef.current);
    };
  }, []);

  const handleCopyCode = () => {
    navigator.clipboard.writeText(content).catch(() => {});
    setCopied(true);
    if (timerRef.current !== null) window.clearTimeout(timerRef.current);
    timerRef.current = window.setTimeout(() => setCopied(false), 1600);
  };

  return (
    <div
      data-no-swipe="true"
      className={`rounded-[12px] overflow-hidden border shadow-inner my-0.5 ${
        isLight
          ? "border-black/10 bg-black/[0.04]"
          : "border-white/[0.1] bg-black/45"
      }`}
    >
      <div
        className={`flex items-center justify-between px-3 py-1.5 border-b text-[10.5px] ${
          isLight
            ? "bg-black/[0.04] border-black/[0.08] text-[#52525b]"
            : "bg-white/[0.04] border-white/[0.07] text-[#a1a1aa]"
        }`}
      >
        <span className="font-mono uppercase tracking-wider">
          {language || "code"}
        </span>
        <button
          type="button"
          onClick={handleCopyCode}
          className={`inline-flex items-center gap-1 px-1.5 py-0.5 rounded-[6px] transition-colors cursor-pointer ${
            isLight
              ? "hover:bg-black/[0.08] text-[#52525b] hover:text-[#18181b]"
              : "hover:bg-white/[0.08] text-[#a1a1aa] hover:text-white"
          }`}
        >
          {copied ? (
            <Check size={11} className={isLight ? "text-emerald-600" : "text-emerald-400"} />
          ) : (
            <Copy size={11} />
          )}
          <span>{copied ? t("aichat_copied") : t("quick_ai_copy")}</span>
        </button>
      </div>
      <pre
        className={`${compact ? "p-2.5 text-[11.5px]" : "p-3 text-[12px]"} font-mono leading-relaxed overflow-x-auto no-scrollbar m-0 select-text ${
          isLight ? "text-[#18181b]" : "text-[#e4e4e7]"
        }`}
      >
        <code>{content}</code>
      </pre>
    </div>
  );
};

export const AiMarkdownContent: React.FC<AiMarkdownContentProps> = ({
  content,
  isStreaming = false,
  accentColor = "#3882F6",
  compact = false,
  isLightMode,
  className = "",
}) => {
  const isLight = detectLightMode(isLightMode);
  const blocks = useMemo(() => parseMarkdownBlocks(content), [content]);

  const cursor = isStreaming ? (
    <span
      aria-hidden="true"
      style={{
        background: accentColor,
        boxShadow: `0 0 8px ${accentColor}`,
      }}
      className="inline-block w-[2px] h-[1em] ml-0.5 align-[-0.18em] rounded-sm animate-pulse"
    />
  ) : null;

  if (blocks.length === 0) {
    return (
      <div className={`break-words whitespace-pre-wrap ${className}`}>
        {content}
        {cursor}
      </div>
    );
  }

  return (
    <div className={`flex flex-col ${compact ? "gap-1.5" : "gap-2"} break-words ${className}`}>
      {blocks.map((block, bIdx) => {
        const isLastBlock = bIdx === blocks.length - 1;
        const tailCursor = isLastBlock ? cursor : null;
        const key = `md-b-${bIdx}`;

        switch (block.type) {
          case "heading": {
            const cls =
              block.level === 1
                ? compact
                  ? "text-[13.5px] font-bold text-white"
                  : "text-[15px] font-bold text-white"
                : block.level === 2
                  ? compact
                    ? "text-[13px] font-semibold text-white"
                    : "text-[14px] font-semibold text-white"
                  : "text-[13px] font-semibold text-[#e4e4e7]";
            return (
              <div key={key} className={`${cls} leading-snug mt-0.5`}>
                {renderInlineTokens(parseMarkdownInline(block.text), key, isLight)}
                {tailCursor}
              </div>
            );
          }

          case "code":
            return (
              <React.Fragment key={key}>
                <MarkdownCodeBlock
                  language={block.language}
                  content={block.content}
                  compact={compact}
                  isLight={isLight}
                />
                {tailCursor && !block.closed ? (
                  <div className="h-3 flex items-center">{tailCursor}</div>
                ) : (
                  tailCursor
                )}
              </React.Fragment>
            );

          case "blockquote":
            return (
              <blockquote
                key={key}
                className="pl-3 border-l-2 border-[#3882F6]/60 text-[#d4d4d8] italic my-0.5"
              >
                {renderLines(block.lines, key, isLight, tailCursor)}
              </blockquote>
            );

          case "hr":
            return (
              <React.Fragment key={key}>
                <hr className="border-white/10 my-1" />
                {tailCursor}
              </React.Fragment>
            );

          case "list": {
            const ListTag = block.ordered ? "ol" : "ul";
            return (
              <ListTag key={key} className="flex flex-col gap-1 m-0 p-0 list-none">
                {block.items.map((item, itemIdx) => {
                  const isLastItem = itemIdx === block.items.length - 1;
                  const indentCls = INDENT_CLASSES[item.indent] || "pl-0";
                  return (
                    <li
                      key={`${key}-i-${itemIdx}`}
                      className={`flex items-start gap-2 ${indentCls}`}
                    >
                      <span
                        aria-hidden="true"
                        className="shrink-0 text-[#a1a1aa] select-none font-medium min-w-[0.75rem]"
                      >
                        {block.ordered ? item.marker || `${itemIdx + 1}.` : "•"}
                      </span>
                      <span className="min-w-0 flex-1">
                        {renderInlineTokens(
                          parseMarkdownInline(item.text),
                          `${key}-i-${itemIdx}`,
                          isLight
                        )}
                        {isLastItem ? tailCursor : null}
                      </span>
                    </li>
                  );
                })}
              </ListTag>
            );
          }

          case "paragraph":
          default:
            return (
              <p key={key} className="m-0">
                {renderLines(block.lines, key, isLight, tailCursor)}
              </p>
            );
        }
      })}
    </div>
  );
};

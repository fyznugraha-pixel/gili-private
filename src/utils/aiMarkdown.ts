export type MarkdownInlineToken =
  | { type: "text"; text: string }
  | { type: "bold"; children: MarkdownInlineToken[] }
  | { type: "italic"; children: MarkdownInlineToken[] }
  | { type: "boldItalic"; children: MarkdownInlineToken[] }
  | { type: "strike"; children: MarkdownInlineToken[] }
  | { type: "code"; text: string }
  | { type: "link"; label: MarkdownInlineToken[]; href: string };

export interface MarkdownListItem {
  text: string;
  indent: number;
  marker?: string;
}

export type MarkdownBlock =
  | { type: "paragraph"; lines: string[] }
  | { type: "heading"; level: 1 | 2 | 3; text: string }
  | { type: "code"; language: string; content: string; closed: boolean }
  | { type: "list"; ordered: boolean; items: MarkdownListItem[] }
  | { type: "blockquote"; lines: string[] }
  | { type: "hr" };

const ESCAPABLE_CHARS = new Set(["\\", "*", "_", "`", "~", "[", "]"]);
const WORD_CHAR_RE = /[a-zA-Z0-9_]/;
const SAFE_HTTP_RE = /^https?:\/\/\S+$/i;

function isWordBoundary(text: string, idx: number): boolean {
  if (idx < 0 || idx >= text.length) return true;
  return !WORD_CHAR_RE.test(text[idx]);
}

function skipInlineCode(text: string, tickIdx: number): number | null {
  const close = text.indexOf("`", tickIdx + 1);
  if (close <= tickIdx + 1) return null;
  const slice = text.slice(tickIdx + 1, close);
  return slice.includes("\n") ? null : close;
}

function findDelimClose(
  text: string,
  from: number,
  delim: string,
  requireWordBoundary: boolean
): number {
  if (from >= text.length || /\s/.test(text[from])) return -1;

  let i = from;
  while (i < text.length) {
    if (text[i] === "\\" && i + 1 < text.length) {
      i += 2;
      continue;
    }
    if (text[i] === "`") {
      const codeEnd = skipInlineCode(text, i);
      if (codeEnd !== null) {
        i = codeEnd + 1;
        continue;
      }
    }

    if (delim === "*" && text.startsWith("**", i)) {
      const innerClose = findDelimClose(text, i + 2, "**", false);
      if (innerClose !== -1) {
        i = innerClose + 2;
        continue;
      }
      while (i < text.length && text[i] === "*") i += 1;
      continue;
    }

    if (text.startsWith(delim, i)) {
      // For `**` hitting `***`, prefer matching the outer two stars so nested `*...*` stays paired.
      const closeAt =
        delim === "**" && text.startsWith("***", i) && !text.startsWith("****", i)
          ? i + 1
          : i;

      if (closeAt > from && !/\s/.test(text[closeAt - 1])) {
        if (!requireWordBoundary || isWordBoundary(text, closeAt + delim.length)) {
          return closeAt;
        }
      }
      i = closeAt + delim.length;
      continue;
    }
    i += 1;
  }
  return -1;
}

function parseLinkAt(
  text: string,
  start: number,
  depth: number
): { token: MarkdownInlineToken; nextIdx: number } | null {
  let i = start + 1;
  while (i < text.length) {
    if (text[i] === "\\" && i + 1 < text.length) {
      i += 2;
      continue;
    }
    if (text[i] === "[" || text[i] === "\n") return null;
    if (text[i] === "]") break;
    i += 1;
  }
  if (i >= text.length || text[i] !== "]" || text[i + 1] !== "(") return null;

  const rawLabel = text.slice(start + 1, i);
  if (!rawLabel.trim()) return null;

  const closeParen = text.indexOf(")", i + 2);
  if (closeParen === -1) return null;

  const href = text.slice(i + 2, closeParen).trim();
  if (href.includes("\n") || !SAFE_HTTP_RE.test(href)) return null;

  return {
    token: { type: "link", label: parseMarkdownInline(rawLabel, depth + 1), href },
    nextIdx: closeParen + 1,
  };
}

export function parseMarkdownInline(text: string, depth = 0): MarkdownInlineToken[] {
  if (!text) return [];
  if (depth >= 4) return [{ type: "text", text }];

  const tokens: MarkdownInlineToken[] = [];
  const pushText = (chunk: string) => {
    if (!chunk) return;
    const prev = tokens[tokens.length - 1];
    if (prev && prev.type === "text") {
      prev.text += chunk;
    } else {
      tokens.push({ type: "text", text: chunk });
    }
  };

  let i = 0;
  while (i < text.length) {
    const ch = text[i];

    if (ch === "\\" && i + 1 < text.length && ESCAPABLE_CHARS.has(text[i + 1])) {
      pushText(text[i + 1]);
      i += 2;
      continue;
    }

    if (ch === "`") {
      const codeEnd = skipInlineCode(text, i);
      if (codeEnd !== null) {
        tokens.push({ type: "code", text: text.slice(i + 1, codeEnd) });
        i = codeEnd + 1;
        continue;
      }
    }

    if (ch === "[") {
      const parsedLink = parseLinkAt(text, i, depth);
      if (parsedLink) {
        tokens.push(parsedLink.token);
        i = parsedLink.nextIdx;
        continue;
      }
    }

    if (text.startsWith("***", i)) {
      const close = findDelimClose(text, i + 3, "***", false);
      if (close !== -1) {
        tokens.push({
          type: "boldItalic",
          children: parseMarkdownInline(text.slice(i + 3, close), depth + 1),
        });
        i = close + 3;
        continue;
      }
    }

    if (text.startsWith("**", i)) {
      const close = findDelimClose(text, i + 2, "**", false);
      if (close !== -1) {
        tokens.push({
          type: "bold",
          children: parseMarkdownInline(text.slice(i + 2, close), depth + 1),
        });
        i = close + 2;
        continue;
      }
    }

    if (text.startsWith("__", i) && isWordBoundary(text, i - 1)) {
      const close = findDelimClose(text, i + 2, "__", true);
      if (close !== -1) {
        tokens.push({
          type: "bold",
          children: parseMarkdownInline(text.slice(i + 2, close), depth + 1),
        });
        i = close + 2;
        continue;
      }
    }

    if (text.startsWith("~~", i)) {
      const close = findDelimClose(text, i + 2, "~~", false);
      if (close !== -1) {
        tokens.push({
          type: "strike",
          children: parseMarkdownInline(text.slice(i + 2, close), depth + 1),
        });
        i = close + 2;
        continue;
      }
    }

    if (ch === "*" && !text.startsWith("**", i)) {
      const close = findDelimClose(text, i + 1, "*", false);
      if (close !== -1) {
        tokens.push({
          type: "italic",
          children: parseMarkdownInline(text.slice(i + 1, close), depth + 1),
        });
        i = close + 1;
        continue;
      }
    }

    if (ch === "_" && !text.startsWith("__", i) && isWordBoundary(text, i - 1)) {
      const close = findDelimClose(text, i + 1, "_", true);
      if (close !== -1) {
        tokens.push({
          type: "italic",
          children: parseMarkdownInline(text.slice(i + 1, close), depth + 1),
        });
        i = close + 1;
        continue;
      }
    }

    pushText(ch);
    i += 1;
  }

  return tokens;
}

const FENCE_OPEN_RE = /^\s*```([^\n`]*)$/;
const FENCE_CLOSE_RE = /^\s*```\s*$/;
const HR_RE = /^\s{0,3}(?:[-*_]\s*){3,}$/;
const HEADING_RE = /^\s{0,3}(#{1,6})\s+(.+?)(?:\s+#+\s*)?$/;
const QUOTE_RE = /^\s{0,3}>\s?(.*)$/;
const UL_RE = /^(\s*)[-*+•]\s+(.*)$/;
const OL_RE = /^(\s*)(\d+[.)])\s+(.*)$/;

function isBlockStarter(line: string): boolean {
  return (
    line.trim() === "" ||
    FENCE_OPEN_RE.test(line) ||
    HR_RE.test(line) ||
    HEADING_RE.test(line) ||
    QUOTE_RE.test(line) ||
    UL_RE.test(line) ||
    OL_RE.test(line)
  );
}

export function parseMarkdownBlocks(raw: string): MarkdownBlock[] {
  if (!raw) return [];
  const lines = raw.replace(/\r\n?/g, "\n").split("\n");
  const blocks: MarkdownBlock[] = [];
  let i = 0;

  while (i < lines.length) {
    const line = lines[i];

    if (line.trim() === "") {
      i += 1;
      continue;
    }

    const fenceOpen = line.match(FENCE_OPEN_RE);
    if (fenceOpen) {
      const language = fenceOpen[1].trim().split(/\s+/)[0] || "";
      const codeLines: string[] = [];
      let closed = false;
      i += 1;
      while (i < lines.length) {
        if (FENCE_CLOSE_RE.test(lines[i])) {
          closed = true;
          i += 1;
          break;
        }
        codeLines.push(lines[i]);
        i += 1;
      }
      blocks.push({ type: "code", language, content: codeLines.join("\n"), closed });
      continue;
    }

    if (HR_RE.test(line)) {
      blocks.push({ type: "hr" });
      i += 1;
      continue;
    }

    const heading = line.match(HEADING_RE);
    if (heading) {
      const level = Math.min(3, heading[1].length) as 1 | 2 | 3;
      blocks.push({ type: "heading", level, text: heading[2].trim() });
      i += 1;
      continue;
    }

    if (QUOTE_RE.test(line)) {
      const quoteLines: string[] = [];
      while (i < lines.length) {
        const m = lines[i].match(QUOTE_RE);
        if (!m) break;
        quoteLines.push(m[1]);
        i += 1;
      }
      blocks.push({ type: "blockquote", lines: quoteLines });
      continue;
    }

    const ulFirst = line.match(UL_RE);
    if (ulFirst) {
      const items: MarkdownListItem[] = [];
      while (i < lines.length) {
        const m = lines[i].match(UL_RE);
        if (!m) break;
        items.push({ indent: Math.min(2, Math.floor(m[1].length / 2)), text: m[2] });
        i += 1;
      }
      blocks.push({ type: "list", ordered: false, items });
      continue;
    }

    const olFirst = line.match(OL_RE);
    if (olFirst) {
      const items: MarkdownListItem[] = [];
      while (i < lines.length) {
        const m = lines[i].match(OL_RE);
        if (!m) break;
        items.push({
          indent: Math.min(2, Math.floor(m[1].length / 2)),
          marker: m[2],
          text: m[3],
        });
        i += 1;
      }
      blocks.push({ type: "list", ordered: true, items });
      continue;
    }

    const paraLines: string[] = [line];
    i += 1;
    while (i < lines.length && !isBlockStarter(lines[i])) {
      paraLines.push(lines[i]);
      i += 1;
    }
    blocks.push({ type: "paragraph", lines: paraLines });
  }

  return blocks;
}

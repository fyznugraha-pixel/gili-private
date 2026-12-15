#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gili {

enum class AiMdBlockKind {
    Paragraph,
    Heading,
    CodeBlock,
    ListItem,
    Blockquote,
    HorizontalRule
};

struct AiMdInlineSpan {
    uint32_t start = 0;   // UTF-16 code unit offset in display_text
    uint32_t length = 0;  // UTF-16 code unit length
    bool bold = false;
    bool italic = false;
    bool strike = false;
    bool code = false;
    bool is_link = false;
    std::string href;
};

struct AiMdBlock {
    AiMdBlockKind kind = AiMdBlockKind::Paragraph;
    int heading_level = 0;         // 1..3 for Heading
    int list_indent = 0;           // 0..2 for ListItem
    std::wstring list_marker;      // L"\u2022" or L"1."
    std::string code_language;     // e.g., "rust", "ts", "bash"
    std::string raw_code_utf8;     // exact copyable code text for CodeBlock
    std::wstring display_text;     // clean UTF-16 display text with markdown syntax stripped
    std::vector<AiMdInlineSpan> spans;
};

std::wstring ai_md_utf8_to_wide(const std::string& utf8);
std::vector<AiMdBlock> parse_ai_markdown_blocks(const std::string& markdown_utf8);

} // namespace gili

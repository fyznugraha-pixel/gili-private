#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gili {

struct NotchAiActionResult {
    std::string action_type;
    bool success = true;
    std::string message;
    std::string tab_target;
};

struct NotchAiMessage {
    std::string id;
    std::string role;       // "user" or "assistant"
    std::string content;
    std::string model_name;
    bool is_error = false;
    bool is_streaming = false;
    std::vector<NotchAiActionResult> actions;
};

struct NotchAiConvSummary {
    std::string id;
    std::string title;
    std::string preview;
    int message_count = 0;
    uint64_t updated_at_ms = 0;
    bool active = false;
};

struct NotchAiModelOption {
    std::string provider;
    std::string model_id;
    std::string label;
    bool is_free = false;
};

struct NotchAiChatState {
    std::string active_conv_id;
    std::vector<NotchAiMessage> messages;
    std::vector<NotchAiConvSummary> conversations;
    std::vector<NotchAiModelOption> available_models;
    std::string active_provider;
    std::string active_model_id;
    std::string active_model_label;
    bool has_api_key = false;
    bool gili_free_available = false;
    bool using_gili_free = false;
    bool is_streaming = false;
    bool can_retry = false;
    std::string error_banner;

    // Local UI state (preserved across incoming Rust snapshots)
    std::string input_text;
    size_t input_cursor = 0;       // UTF-8 byte offset within input_text
    bool input_all_selected = false;
    bool input_focused = false;
    bool tall_expanded = false;
    bool model_dropdown_open = false;
    bool history_open = false;
    float history_scroll_y = 0.0f;
    std::string attached_clipboard;
    float scroll_y = 0.0f;
    float scroll_target_y = 0.0f;
    bool auto_follow_bottom = true;
    std::string copied_msg_id;
    uint64_t copied_until_ms = 0;
    std::string copied_code_key;
    uint64_t copied_code_until_ms = 0;
    uint64_t caret_anchor_ms = 0;
    bool has_synced_once = false;
};

enum class NotchAiChatHitZone {
    None,
    ModelPill,
    ModelDropdownItem,
    ModelDropdownManageBtn,
    HistoryBtn,
    HistoryBackBtn,
    HistoryItem,
    HistoryDeleteBtn,
    NewChatBtn,
    PopOutBtn,
    SetupKeyBtn,
    EmptyStarterChip,
    MessageCopyBtn,
    RetryBtn,
    CodeCopyBtn,
    MarkdownLink,
    ActionCardBtn,
    MessageArea,
    AttachClipboardBtn,
    ClearAttachBtn,
    InputBox,
    SendOrStopBtn
};

struct NotchAiChatHitResult {
    NotchAiChatHitZone zone = NotchAiChatHitZone::None;
    int index = -1;
    std::string msg_id;
    std::string extra_text; // code text, URL, tab target, or conversation id
};

struct NotchAiChatInteraction {
    NotchAiChatHitZone hovered = NotchAiChatHitZone::None;
    int hovered_index = -1;
    std::string hovered_key;
};

} // namespace gili

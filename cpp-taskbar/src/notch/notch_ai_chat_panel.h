#pragma once

#include "notch/notch_ai_chat_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

void populate_demo_ai_chat_state(NotchAiChatState& state);
void notch_clear_ai_chat_layout_cache();

float ai_chat_compute_max_scroll_y(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& state
);

float ai_chat_compute_history_max_scroll_y(
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& state
);

std::string ai_chat_starter_prompt(int chip_idx);

void draw_notch_ai_chat_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& state,
    const NotchAiChatInteraction& inter,
    bool is_light,
    float alpha
);

NotchAiChatHitResult hit_test_notch_ai_chat_panel(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& state,
    float x_dip,
    float y_dip
);

} // namespace gili

#pragma once

#include "notch/notch_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class PanelFrameHitZone {
    None,
    StatusBar,
    PrevTab,
    Notifications,
    TitleBar,
    Settings,
    NextTab,
    BottomNavbar,
    BottomNavTab
};

struct PanelFrameState {
    std::string title = "Now Playing";
    int current_tab_idx = 0;
    int total_tabs = 12;
    std::vector<int> tab_order = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }; // visible panel ids in dock order
    bool has_prev = false;
    bool has_next = true;
    bool notif_active = false;
    bool settings_active = false;
    bool show_settings_button = true;
    bool hide_title_bar = false;
    bool hide_page_dots = false;
    int unread_notifs = 2;
    std::string weather_temp = "28°";
    bool bottom_nav_hovered = false;
    float bottom_nav_morph = 0.0f; // 0 = dots, 1 = expanded icon pill navbar
    PanelFrameHitZone hovered_zone = PanelFrameHitZone::None;
    int hovered_nav_tab = -1;
};

struct PanelFrameHitResult {
    PanelFrameHitZone zone = PanelFrameHitZone::None;
    int tab_index = -1;
};

// Exact 1:1 Direct2D port of PanelNavHeader (Status Bar + Title Bar with <, Bell, 18px Title, Gear, >).
void draw_notch_panel_nav_header(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchIdleState& idle,
    const PanelFrameState& frame,
    bool is_light,
    float alpha
);

// Exact 1:1 Direct2D port of PanelPageDots (blue active pill dot that morphs into 34px glass icon navbar on hover).
void draw_notch_panel_page_dots(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const PanelFrameState& frame,
    bool is_light,
    float alpha
);

constexpr float kNotchBottomBezelCollapsed = 20.0f;
constexpr float kNotchNavbarExpandHeight = 26.0f;

// Returns the middle content area between PanelNavHeader and PanelPageDots (adapts cleanly when title bar, dots, or hover-expanded navbar change).
D2D1_RECT_F compute_notch_panel_content_rect(
    const D2D1_RECT_F& body_rect,
    bool hide_title_bar = false,
    bool hide_page_dots = false,
    float nav_extra_h = 0.0f
);

PanelFrameHitResult hit_test_notch_panel_frame(
    const D2D1_RECT_F& body_rect,
    const PanelFrameState& frame,
    float x_dip,
    float y_dip
);

} // namespace gili

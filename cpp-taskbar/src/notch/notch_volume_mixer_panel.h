#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchAudioDeviceType {
    Speaker,
    Headphones,
    Bluetooth,
    Display,
    Microphone
};

struct NotchAudioEndpoint {
    std::string id;
    std::string name;
    std::string desc;
    NotchAudioDeviceType type = NotchAudioDeviceType::Speaker;
    bool is_default = false;
};

struct NotchAudioSession {
    int id = 0;
    std::string name;
    std::string badge_letter;
    D2D1_COLOR_F badge_color{ 0.22f, 0.51f, 0.96f, 1.0f };
    int volume_pct = 80;
    bool muted = false;
};

struct NotchVolumeMixerState {
    int master_volume_pct = 76;
    bool master_muted = false;
    int mic_volume_pct = 80;
    bool mic_muted = false;
    bool show_output_view = false;
    bool device_view_input = false;
    float apps_scroll_y = 0.0f;
    std::vector<NotchAudioEndpoint> endpoints;
    std::vector<NotchAudioEndpoint> input_endpoints;
    std::vector<NotchAudioSession> sessions;
};

enum class NotchMixerHitZone {
    None,
    MasterCapsule,
    MasterMuteBtn,
    OutputCard,
    AppMuteBadge,
    AppSlider,
    OutputBackBtn,
    DeviceTabOutput,
    DeviceTabInput,
    OutputDeviceCard,
    InputDeviceCard,
    OutputAddBluetoothCard,
    OutputBottomSlider,
    OutputTestSoundBtn,
    InputMicMuteBtn
};

struct NotchMixerHitResult {
    NotchMixerHitZone zone = NotchMixerHitZone::None;
    int index = -1;
    float slider_ratio = 0.0f;
};

struct NotchMixerInteraction {
    NotchMixerHitZone hovered = NotchMixerHitZone::None;
    int hovered_index = -1;
    bool dragging_master = false;
    bool dragging_output_slider = false;
    int dragging_app_index = -1;
};

void populate_demo_volume_mixer_state(NotchVolumeMixerState& st);
void mixer_select_output_device(NotchVolumeMixerState& st, int endpoint_idx);
void mixer_select_input_device(NotchVolumeMixerState& st, int endpoint_idx);

// Exact 1:1 Direct2D port of VolumeMixerPanel.tsx + AudioOutputPanel.tsx
void draw_notch_volume_mixer_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchVolumeMixerState& state,
    const NotchMixerInteraction& inter,
    bool is_light,
    float alpha
);

NotchMixerHitResult hit_test_notch_volume_mixer_panel(
    const D2D1_RECT_F& content_rect,
    const NotchVolumeMixerState& state,
    float x_dip,
    float y_dip
);

// Helper for continuous drag updates
float compute_mixer_master_ratio(const D2D1_RECT_F& content_rect, float y_dip);
float compute_mixer_app_ratio(const D2D1_RECT_F& content_rect, float x_dip);
float compute_mixer_output_slider_ratio(const D2D1_RECT_F& content_rect, float x_dip);

} // namespace gili

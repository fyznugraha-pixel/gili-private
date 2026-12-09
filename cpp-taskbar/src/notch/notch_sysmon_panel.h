#pragma once

#include <array>
#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

enum class NotchSysSubTab {
    Summary = 0,
    Cpu = 1,
    Gpu = 2,
    Wifi = 3,
    Memory = 4
};

struct NotchSysMonState {
    NotchSysSubTab sub_tab = NotchSysSubTab::Summary;
    int cpu_usage = 24;
    float cpu_speed_ghz = 3.6f;
    int cpu_temp_c = 54;
    std::array<int, 8> cpu_cores = { 22, 34, 18, 41, 15, 20, 29, 17 };
    int process_count = 210;
    std::string top_process = "gili-taskbar";
    int top_process_cpu = 4;

    int gpu_usage = 19;
    int gpu_temp_c = 49;
    float gpu_vram_gb = 1.8f;

    float mem_used_gb = 8.4f;
    float mem_total_gb = 16.0f;
    int mem_usage = 53;

    float wifi_down_mbps = 12.4f;
    float wifi_up_mbps = 2.1f;
    int wifi_usage = 18;
    int ping_ms = 14;
    std::string wifi_ssid = "Gili_5G";

    std::array<float, 20> cpu_hist = { 18, 22, 20, 26, 24, 31, 28, 25, 22, 19, 27, 33, 29, 24, 21, 26, 30, 25, 23, 24 };
    std::array<float, 20> gpu_hist = { 14, 16, 15, 19, 21, 18, 17, 22, 20, 18, 16, 21, 24, 20, 18, 17, 19, 21, 18, 19 };
    std::array<float, 20> wifi_hist = { 10, 14, 12, 18, 16, 22, 15, 13, 19, 24, 17, 14, 12, 16, 21, 18, 15, 13, 17, 18 };
    std::array<float, 20> mem_hist = { 51, 51, 52, 52, 52, 53, 53, 52, 53, 53, 54, 53, 53, 52, 53, 53, 53, 52, 53, 53 };

    uint64_t prev_idle_time = 0;
    uint64_t prev_kernel_time = 0;
    uint64_t prev_user_time = 0;
    bool has_prev_cpu_sample = false;
    bool has_live_rust_metrics = false;
    bool temp_fahrenheit = false;
    int tick_counter = 0;
};

enum class NotchSysHitZone {
    None,
    SubTabBtn,
    SummaryCardCpu,
    SummaryCardGpu,
    SummaryCardWifi,
    SummaryCardMemory
};

struct NotchSysHitResult {
    NotchSysHitZone zone = NotchSysHitZone::None;
    int index = -1;
};

struct NotchSysInteraction {
    NotchSysHitZone hovered = NotchSysHitZone::None;
    int hovered_index = -1;
};

void sysmon_sample_live_tick(NotchSysMonState& st);

// Exact 1:1 Direct2D port of src/components/ui/SystemMonitorPanel.tsx (Summary 2x2 + CPU/GPU/Wi-Fi/Memory Detail)
void draw_notch_sysmon_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchSysMonState& state,
    const NotchSysInteraction& inter,
    bool is_light,
    float alpha
);

NotchSysHitResult hit_test_notch_sysmon_panel(
    const D2D1_RECT_F& content_rect,
    const NotchSysMonState& state,
    float x_dip,
    float y_dip
);

} // namespace gili

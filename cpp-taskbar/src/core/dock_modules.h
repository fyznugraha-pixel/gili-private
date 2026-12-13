#pragma once

#include "core/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gili {

enum class ModuleVisualKind {
    IconText,
    RingGauge,
    AreaSparkline,
    AudioSpectrum,
    MediaNowPlaying,
    MediaControls,
    TogglePill,
    DesktopPager,
    PrivacyIndicator,
    VolumeBars,
};

enum class ModuleIconKind {
    Calendar,
    CheckCircle,
    Timer,
    Note,
    Clipboard,
    Droplet,
    CalendarGrid,
    Flame,
    Camera,
    Launcher,
    Hourglass,
    Calculator,
    Clock,
    Book,
    Code,
    Inbox,
    Cpu,
    Wifi,
    Battery,
    Speaker,
    Desktop,
    Moon,
    Thermometer,
    HardDrive,
    Shield,
    Sliders,
    Headphones,
    Radio,
    Music,
    CloudSun,
    Globe,
    Waveform,
    Play,
    Quote,
    Wind,
    Sun,
    Crescent,
    Leaf,
    Smile,
    Eye,
};

struct CatalogModuleTheme {
    const char* id;
    const char* name;
    const char* name_en;
    const char* default_primary;
    const char* default_secondary;
    const char* default_compact;
    uint32_t grad_start_rgb;
    uint32_t grad_mid_rgb;
    uint32_t grad_end_rgb;
    uint32_t accent_rgb;
    bool light_surface;
    bool vertical_grad;
    int default_group; // 2=middle, 3=system/right
    ModuleVisualKind visual_kind;
    ModuleIconKind icon_kind;
};

struct ModuleItemEntry {
    std::string id;
    std::string title;
    std::string sub;
    bool done = false;
};

struct ModuleSnapshot {
    std::string id;
    std::string primary_text;
    std::string secondary_text;
    std::string compact_text;
    std::string badge_text;
    std::string badge_color;
    std::string tooltip;
    std::string thumbnail_data_url;
    float progress = -1.0f; // 0..1 when shown, <0 hidden
    float position_sec = 0.0f;
    float duration_sec = 0.0f;
    bool active = false;
    bool alert = false;
    int active_index = 0;
    int total_count = 0;
    bool has_items = false;
    std::vector<float> bars; // up to 16 bands (spectrum / sparkline / mixer)
    std::vector<ModuleItemEntry> items;
};

struct AudioSpectrumState {
    std::array<float, 16> bands{};
    bool is_playing = false;
    bool has_live_data = false;
};

// Returns true for the 7 built-in core taskbar slots (not catalog add-on modules).
bool is_builtin_dock_module_id(const std::string& id);

// Resolves legacy aliases (e.g. "system" -> "pantau_sistem", "media" -> "sedang_diputar").
std::string canonicalize_catalog_module_id(const std::string& id);

// Looks up theme & visual metadata for any of the 40 catalog modules (nullptr if unknown).
const CatalogModuleTheme* find_catalog_module_theme(const std::string& id);

// Returns localized display name (ID or EN) for a catalog module.
const char* localized_catalog_module_name(const CatalogModuleTheme& t);

// Returns all 40 catalog module definitions in canonical order.
const std::vector<CatalogModuleTheme>& all_catalog_module_themes();

struct LocalCalendarLabels {
    std::string month_short;
    std::string day_num;
    std::string primary_text;
    std::string secondary_text;
};

// Computes live local date labels (month badge, day number, formatted date, ISO week).
LocalCalendarLabels current_local_calendar_labels();

// Builds a rich fallback/demo snapshot for a catalog module ID when live IPC data hasn't arrived yet.
ModuleSnapshot make_default_module_snapshot(const std::string& id);

} // namespace gili

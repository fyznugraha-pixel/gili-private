#pragma once

#include "core/dock_items.h"
#include "core/dock_modules.h"
#include "core/glass_math.h"
#include "core/types.h"
#include "layout/dock_layout.h"
#include "render/icon_cache.h"
#include "widgets/clock_widget.h"
#include "widgets/module_widgets.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

#include <unordered_map>
#include <vector>

namespace gili {

struct DockInteractionRenderState {
    int hovered_item_index = -1;
    int pressed_item_index = -1;
    int hovered_app_index = -1;

    // Shared animated hover highlight pill (spring 440/34)
    bool hover_pill_visible = false;
    RectF hover_pill_rect{};

    // Active drag-to-reorder state for PinnedAppsGroup and CatalogModules
    int dragging_app_index = -1;
    int dragging_module_slot = -1;
    float drag_offset_x = 0.0f;
    float drag_offset_y = 0.0f;

    // Smoothly interpolated per-app magnification transforms (120Hz easing)
    std::vector<AppMagnifyTransform> app_mag_anim;

    // Live snapshots + 16-band audio spectrum for the 40 catalog modules
    const std::unordered_map<std::string, ModuleSnapshot>* module_snapshots = nullptr;
    AudioSpectrumState audio_spectrum{};
};

class CoreWidgetsRenderer {
public:
    void shutdown();

    void render(
        ID2D1DeviceContext* dc,
        IDWriteFactory* dwrite_factory,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& pal,
        const DockSurfaceMetrics& metrics,
        const DockLayoutResult& layout,
        const std::vector<DockAppItem>& apps,
        const SystemTrayTelemetry& telemetry,
        const DockInteractionRenderState& interaction
    );

private:
    IconCache icon_cache_;
    ModuleWidgetRenderer module_renderer_;
    ClockWidgetRenderer clock_renderer_;
    winrt::com_ptr<IDWriteTextFormat> label_fmt_;
    winrt::com_ptr<IDWriteTextFormat> bat_pct_fmt_;
    winrt::com_ptr<IDWriteTextFormat> search_hint_fmt_;

    void ensure_formats(IDWriteFactory* dwrite_factory);
    void draw_search_glyph(ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, ID2D1Brush* sub_ink, ID2D1Brush* accent, SearchButtonStyle btn_style, bool hovered, bool pressed, DockPosition pos, bool is_light, ID2D1StrokeStyle* round_stroke);
    void draw_chevron_glyph(ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, DockPosition pos, bool is_light, ID2D1StrokeStyle* round_stroke);
    void draw_wifi_glyph(ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, bool connected, bool is_light, ID2D1StrokeStyle* round_stroke);
    void draw_volume_glyph(ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, float volume, bool muted, bool is_light, ID2D1StrokeStyle* round_stroke);
    void draw_battery_glyph(ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, ID2D1Brush* accent, const SystemTrayTelemetry& tel, bool is_vert, bool is_light);
    void draw_bell_glyph(ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, ID2D1Brush* accent, int unread, bool is_light, ID2D1StrokeStyle* round_stroke);
};

} // namespace gili

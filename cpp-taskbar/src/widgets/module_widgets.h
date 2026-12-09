#pragma once

#include "core/dock_items.h"
#include "core/dock_modules.h"
#include "core/glass_math.h"
#include "core/types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

#include <cstdint>
#include <unordered_map>

namespace gili {

class IconCache;

class ModuleWidgetRenderer {
public:
    ModuleWidgetRenderer() = default;
    ~ModuleWidgetRenderer() = default;

    void init(IDWriteFactory* dwrite_factory);
    void reset();

    void draw_catalog_module(
        ID2D1DeviceContext* dc,
        ID2D1Factory* d2d_factory,
        const DockHitItem& item,
        const ModuleSnapshot* snapshot,
        const AudioSpectrumState& spectrum,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& dock_pal,
        bool hovered,
        bool dragging,
        float drag_dx,
        float drag_dy,
        ID2D1StrokeStyle* round_stroke,
        IconCache* icon_cache = nullptr
    );

private:
    IDWriteFactory* dwrite_ = nullptr;
    std::unordered_map<uint64_t, winrt::com_ptr<IDWriteTextFormat>> text_cache_;
};

} // namespace gili

#pragma once

#include "core/dock_modules.h"
#include "widgets/module_visuals.h"

#include <string>

namespace gili {

// Renders Batch 5 catalog modules (33..40: Media Lanjutan & Gaya Hidup) at 1:1 parity.
bool try_draw_module_batch_5(
    ModuleDrawCtx& ctx,
    const std::string& canonical_id,
    const ModuleSnapshot& snap
);

} // namespace gili

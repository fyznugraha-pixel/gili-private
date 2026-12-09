#pragma once

#include "core/dock_modules.h"
#include "widgets/module_visuals.h"

#include <string>

namespace gili {

// Renders Batch 4 catalog modules (25..32: Sistem Lanjutan & Media Inti) at 1:1 parity.
bool try_draw_module_batch_4(
    ModuleDrawCtx& ctx,
    const std::string& canonical_id,
    const ModuleSnapshot& snap,
    const AudioSpectrumState& spectrum
);

} // namespace gili

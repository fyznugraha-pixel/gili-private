#pragma once

#include "core/dock_modules.h"
#include "widgets/module_visuals.h"

#include <string>

namespace gili {

// Renders Batch 3 catalog modules (17..24: Sistem Inti) at 1:1 parity with React IosFancyTrigger.
// Returns true if the module ID was handled by Batch 3.
bool try_draw_module_batch_3(
    ModuleDrawCtx& ctx,
    const std::string& canonical_id,
    const ModuleSnapshot& snap
);

} // namespace gili

#pragma once

#include "core/dock_modules.h"
#include "widgets/module_visuals.h"

#include <string>

namespace gili {

// Renders Batch 1 catalog modules (1..8: Produktif Inti) at 1:1 parity with React IosFancyTrigger.
// Returns true if the module ID was handled by Batch 1.
bool try_draw_module_batch_1(
    ModuleDrawCtx& ctx,
    const std::string& canonical_id,
    const ModuleSnapshot& snap
);

} // namespace gili

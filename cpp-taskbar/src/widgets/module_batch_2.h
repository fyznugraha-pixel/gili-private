#pragma once

#include "core/dock_modules.h"
#include "widgets/module_visuals.h"

#include <string>

namespace gili {

// Renders Batch 2 catalog modules (9..16: Produktif Lanjutan) at 1:1 parity with React IosFancyTrigger.
// Returns true if the module ID was handled by Batch 2.
bool try_draw_module_batch_2(
    ModuleDrawCtx& ctx,
    const std::string& canonical_id,
    const ModuleSnapshot& snap
);

} // namespace gili

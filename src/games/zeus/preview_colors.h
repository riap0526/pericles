// [video] colorblind_mode in Zeus: the hooks on the functions that draw the building preview and Zeus's addresses for the
// core's colors (core/display/preview_colors.h).
#pragma once

#include "games/zeus/site.h"

namespace zeus::preview_colors {

void RegisterSettings(); // [video] colorblind_mode (the core's)

// After every module that checks the first bytes of the drawing functions (image_draw). All hooks or none.
void Attach();

} // namespace zeus::preview_colors

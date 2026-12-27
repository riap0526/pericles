// The language changed while the game runs (core/lang/change.h): where Zeus keeps its texts, when they can be changed,
// and what is made again afterwards.
#pragma once

#include "core/lang/change.h"

namespace zeus::language_change {

// At the exe's entry point, after language::Attach.
void Attach();

// For the offline tests.
const core::lang::change::Game &TheGame();

} // namespace zeus::language_change

// The rows of information below the side panel (core/ui/side_extras, core/ui/side_rows) from Zeus's memory: the unemployed
// or the workers needed, the enemy's army, the sanctuaries of the gods, the heroes. Only reads; calls none of the game's functions but
// the one that gives its texts (several of the game's own "get" functions write: building_model_for 0x53c200, and with it
// monument_percent 0x53eca0; 0x4ea490; 0x46d520; 0x57c630, which gives a hero's status, can reach 0x4faa00).
#pragma once

#include "core/ui/side_rows.h"

namespace zeus::side_info {

void Read(core::ui::side_rows::Data *out);

} // namespace zeus::side_info

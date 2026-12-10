// Zeus's limit tables to move (relocation.cpp; the mechanism is core/hook/relocate.h).
#pragma once

#include "core/hook/relocate.h"

namespace zeus::relocation {

// The list: the tables, every field of the code that names them, the fields that keep their value, the data words.
const core::relocate::Plan &Plan();

} // namespace zeus::relocation

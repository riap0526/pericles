// The registrations that core/reimpl may install when the tables lie in the larger layout (core/hook/relocate.h): each
// takes every table's place and count where it uses them (core/hook/limit_table.h, games/zeus/limit_tables.h), and was
// compared so with record numbers past the game's own counts. Any other registration asked for in that layout stays
// the game's own function, and the log names it.
//
// Apart from the registration line on purpose: a function joins this list when it has been converted and compared,
// without its registration changing. Each entry is a name of replaced_list.h (ZEUS_REPLACED_FUNCTIONS), followed by a
// comma.
#pragma once

#include "games/zeus/reimpl/replaced_list.h"

#define ZEUS_LARGER_FUNCTIONS

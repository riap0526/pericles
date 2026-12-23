// The window closed while one of the game's message boxes is open (core/ui/box_close.h).
#pragma once

namespace zeus::box_close {

// From the game layer's attach, after every module that checks modal_dialog_run's first bytes (game_menu): the
// hook on it. Not installed: the game's own way.
bool Attach();

} // namespace zeus::box_close

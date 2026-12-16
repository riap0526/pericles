// The save window's preview in Pericles (core/options/save_host's PreviewGame): the reader (save_preview), the
// minimap's pictures from the game's interface and Poseidon packs, the city's name, the date and the adventure's name
// as the game shows them, and the icons the game's top panel shows beside the funds and the population.
#pragma once

namespace zeus::save_preview_host {

// Game thread, after save_window::Attach (only when the save window is available).
void Attach();

} // namespace zeus::save_preview_host

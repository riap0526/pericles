// Zeus's info for the core (core/game.h): the names, the settings file, the game's own size and this layer's entry
// points (games/zeus/zeus.h).
#include "core/game.h"
#include "core/lang/strings.h"
#include "games/zeus/zeus.h"

#ifndef ENGINE_VERSION
#define ENGINE_VERSION "dev" // set by CMakeLists.txt for the DLL; the offline tests build without it
#endif

namespace {

constexpr core::lang::Str kExeLabel{"notice.untested_exe_target", "English GOG and Steam Zeus.exe 2.1.4.0"};

const core_game_info kZeus = {
    "zeus",
    "Pericles",
    ENGINE_VERSION,
    L"Pericles",
    L"zeus_engine.ini",
    "zeus_engine.ini",
    1024, // the largest of the game's three sizes (640x480, 800x600, 1024x768)
    768,
    &zeus_register_settings,
    &zeus_attach,
    &zeus_editor_exe,
    "382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57", // GOG and Steam: the same exe
    kExeLabel.english,
    1, // the background mode: the game runs as in front when told so (the tick trace runs there)
    "https://github.com/riap0526/pericles/releases/latest",
    &zeus_before_hooks, // the limit tables, before any hook (off unless the environment asks for it)
    kExeLabel.key,
    720, // the lowest city screen: the sidebar's box gives the rows (core/display/city_layout RowsShort)
    "an episode",
};

} // namespace

extern "C" const core_game_info *game_info(void)
{
    return &kZeus;
}

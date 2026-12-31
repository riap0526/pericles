// Pericles's own texts for players in the options window (a text check scans every string literal here).
#include "games/zeus/options_text.h"

#include "core/options/option_text.h"
#include "core/settings/settings.h"
#include "core/ui/hotkey.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace zeus::options_text {
namespace {

using core::lang::Str;
using core::options::option_text::ChoiceText;
using core::options::option_text::Text;

#define CHOICES(name, ...) const ChoiceText name[] = {__VA_ARGS__}
#define N(a) static_cast<int>(sizeof(a) / sizeof((a)[0]))

CHOICES(kIntro,
        {"play", "The game's intro movie plays when the game starts.", "Play"},
        {"skip", "The game starts at the main menu.", "Skip"});

CHOICES(kMenus,
        {"city", "In a fret border, with your city blurred around it. A picture of your own named "
                 "menu_background.png or .bmp in Pericles's folder or the game folder is used instead of the city.",
         "City"},
        {"panel", "In a fret border on the game's own panel pattern.", "Panel"},
        {"framed", "In a fret border, black around it.", "Framed"},
        {"original", "The game's own picture, black around it, as the game shows it on a wide screen.", "Original"});

CHOICES(kWorldMap,
        {"scaled", "Larger than its own size (see the scale below), in a fret border, over the background below.",
         "Scaled"},
        {"native", "At its own size, centered, over the background below.", "Native"});

CHOICES(kWorldMapBackground,
        {"map", "The same map, blurred and darkened.", "Blurred map"},
        {"city", "Your city as it was when you opened the map, standing still, as if the map were a window over it.",
         "City"});

CHOICES(kSidePanel,
        {"pericles", "Modeled on the side panel of Emperor: Rise of the Middle Kingdom. The minimap stays on the side "
                     "panel, in a box shared with the messages (Tab switches them).", "Pericles"},
        {"original", "Zeus's own side panel.", "Original"});

CHOICES(kAutosaveInterval,
        {"1", "Every month."},
        {"2", "Every 2 months."},
        {"3", "Every 3 months."},
        {"6", "Twice a year, in the same months as the original game."},
        {"12", "Once a year."});

CHOICES(kColorblind,
        {"off", "Green: you can build here. Red: you can't build here.", "Off"},
        {"on", "Blue: you can build here. Dark gray: you can't build here.", "On"});

const Text kTexts[] = {
    {"ui", "intro_movie", "Whether the game plays its intro movie when it starts.", kIntro, N(kIntro), true},
    {"ui", "side_panel", "How the side panel looks.", kSidePanel, N(kSidePanel)},
    {"gameplay", "ares_defends",
     "Ares walks to invaders and fights them. The Dragon helps if it is with him. You need a finished sanctuary to "
     "Ares, priests and regular sacrifices. In the original game, he doesn't go after enemies.",
     nullptr, 0},
    {"ui", "remove_top_bar_strip", "Removes the white strip under the top bar for a cleaner look, as in some promotional "
                                   "materials from before the game's release.",
     nullptr, 0},
    {"video", "menu_screens", "What is around the main menu, the choice of leader and adventure, briefings, high "
                                "scores, victory and defeat.",
     kMenus, N(kMenus)},
    {"video", "colorblind_mode", "Colors that are easier to tell apart with color blindness, for the building preview "
                                 "while you place a building.",
     kColorblind, N(kColorblind)},
    {"video", "world_map", "How the world map is shown on a screen larger than the map.", kWorldMap, N(kWorldMap)},
    {"video", "world_map_scale", "How large the map is, in percent of its own size. Auto: as large as fits.", nullptr,
     0},
    {"video", "world_map_background", "What is around the map.", kWorldMapBackground, N(kWorldMapBackground)},
    {"audio", "nature_sounds", "Sounds like wind and bells play in the city now and then. Each one fades in, moves "
                               "around you and fades out. The Ambient sounds slider also sets their volume.",
     nullptr, 0},
    // The shared texts, but Zeus's adventures have episodes, not missions.
    {"gameplay", "autosave_interval", "How often the game saves your city by itself, while the game's own Autosave "
                                      "option is on. The save at the start of an episode is not changed.",
     kAutosaveInterval, N(kAutosaveInterval)},
    {"game", "difficulty", "How hard the game is. A change takes effect at once. The episode's result counts the "
                           "lowest difficulty you played it at: once you lower it, raising it again later does not "
                           "change that.",
     nullptr, 0, false, "Difficulty"},
};

const Str kGameKeyUses{"hotkeys.game_key_uses", "The game also uses this key; it no longer reaches the game."};
const Str kGameKeyReacts{"hotkeys.game_key_reacts", "The game also reacts to this key itself."};

#undef CHOICES
#undef N

} // namespace

const Str kOptionsTitle{"options.title", "Pericles options"};
// The name inside sentences ({product}); not in the version line, the log or the name of a folder.
const Str kProductName{"product.name", "Pericles"};

const Str kReplayCant{"menu.replay_cant", "Can't replay this episode"};
const Str kReplayMissingCity{"menu.replay_missing_city",
    "This episode starts with your city from an earlier episode, but its save is missing."};

const Str kAdventureCantStart{"menu.adventure_cant_start", "Can't start this adventure"};
const Str kAdventureMissing{"menu.adventure_missing", "The file \"{0}.pak\" is missing from the Adventures folder."};
const Str kEpisodeCant{"menu.episode_cant", "Can't start this episode"};
const Str kHomeCityNotKeptTitle{"menu.home_city_not_kept_title", "Couldn't save this city for a later episode"};
const Str kHomeCityNotSaved{"menu.home_city_not_saved",
    "Your home city couldn't be saved. Make sure the disk has free space, then try again."};
const Str kHomeCityStillNotSaved{"menu.home_city_still_not_saved",
    "Your city still isn't saved. Try again, or restart the game and load an earlier save."};
const Str kHomeCityNeedsRestart{"menu.home_city_needs_restart",
    "Saving won't work until you restart the game. Then load an earlier save."};

const Str kAresFightsInvaders{"sanctuary.ares_defends", "Ares himself will hunt down enemy soldiers in your city."};

void Register()
{
    core::settings::SetProductName(kProductName);
    core::options::option_text::SetGameTexts(kTexts, static_cast<int>(sizeof(kTexts) / sizeof(kTexts[0])));
}

// Zeus's own keys (game_wndproc 0x5c4a90, cheat_key 0x42c700, the R poll); our fixed keys (F5, Alt+Enter, Shift+F7)
// are answered by the core (core/options/hotkeys_page) first. Not said: F2, F5 and F6 are also polled, without a visible
// effect; Alt+D, Alt+Z and Alt+F11 are development keys.
const char *GameKeyNote(unsigned vk, unsigned mods)
{
    using core::ui::kModAlt;
    using core::ui::kModCtrl;
    const char *const uses = core::lang::Tr(kGameKeyUses);
    if (mods == kModAlt && vk >= '1' && vk <= '5') { // recalling army groups 1-5
        return uses;
    }
    if (mods == (kModCtrl | kModAlt) && vk == 'C') { // the game's cheat box
        return uses;
    }
    if ((vk == VK_INSERT || vk == VK_DELETE) && mods == 0) {
        // Only for typing in the game (insert / overwrite, deleting): hardly ever used, so nothing to tell.
        return nullptr;
    }
    if (vk == 'R') { // polled by the game while placing a building, whatever we do with the key press
        return core::lang::Tr(kGameKeyReacts);
    }
    if ((mods & (kModCtrl | kModAlt)) == 0) {
        const bool used = vk == 'P' || vk == 'M' || (vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) ||
                          vk == VK_OEM_4 || vk == VK_OEM_6 || vk == VK_OEM_PLUS || vk == VK_ADD ||
                          vk == VK_OEM_MINUS || vk == VK_SUBTRACT || (vk >= VK_F1 && vk <= VK_F8) || vk == VK_SPACE ||
                          vk == VK_TAB || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT;
        if (used) {
            return uses;
        }
    }
    return nullptr;
}

} // namespace zeus::options_text

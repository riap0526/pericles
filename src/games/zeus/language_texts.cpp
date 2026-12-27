// What the check of a language (core/options/language_check.h) has to know about this game: all our texts, and which of
// the game's own are names and no texts for the player. See language.h.
#include "games/zeus/language.h"

#include "core/options/language_check.h"

namespace zeus::language {
namespace {

#include "games/zeus/our_texts.inc"

const core::lang::check::GameTexts kTexts{kOurs, static_cast<int>(sizeof(kOurs) / sizeof(kOurs[0])), Names()};

} // namespace

void AttachCheck()
{
    core::options::language_check::Attach(Files(), kTexts);
}

} // namespace zeus::language

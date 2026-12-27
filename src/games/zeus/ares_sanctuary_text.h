// With [gameplay] ares_defends on, the window of Ares's sanctuary says that he fights invaders too: one sentence of ours in
// the game's paragraph about him. With the setting off (the default) the paragraph is the game's own.
//
// Zeus.exe: the window (0x5813f0, from 0x582593 on) puts the paragraph together from three texts of group 132, a space after
// the first two (0x5e8fd0): what the god does (his number + 0x42), what the sanctuary gives (+ 0x50) and what praying
// brings (+ 0x5e). It copies them into 2000 bytes on its stack and draws them at once with text_wrapped 0x5090a0. The call
// that fetches the second, 0x582634, goes to ours, which hands on what lang_get_string 0x507bf0 gives, for Ares with our
// sentence behind it. Only this one call: the same text asked for anywhere else stays as it is.
//
// Threads: the game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::ares_sanctuary_text {

// After ares_defends' Attach. Checks the call and the function it goes to; the game's own text (logged) when one does not
// match.
void Attach();

// For the offline test: what the call goes to, and the change of the call without the check.
bool RedirectForTest();
const char *__cdecl TextForTest(int group, int index);

} // namespace zeus::ares_sanctuary_text

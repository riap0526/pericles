// The side panel's list of goods (the Distribution page) ends at its 18th row.
//
// Zeus.exe draws the list with 0x517f50 (no arguments, ret): it has 0x517e30 fill 18 ints at 0xf9fd28 (-1 and -2 are the
// headings, -3 a free row, the others goods), then compares each row's kind of trade with the next row's, for the line
// between two kinds. The loop's end (0x517f7f) lets the 18th row be compared with a 19th, which is not the list's: it is
// 0xf9fd70, how many messages there were when their number was last drawn (0x517cd0). That number is taken for a good, and
// its record is looked up at 0x1607ec4 + 96 times the number. From 388 messages on that is past the end of the program's
// memory, so with 18 rows, the last a good that is sold, the game ends with an access violation at 0x517fa7.
// The filling does not stop at 18 either: a city can have 20 goods, with the headings 22 rows, and the last four go over
// 0xf9fd70 and the start of the list of soldiers the military panel shows (0xf9fd74 and on).
//
// The fix hooks 0x517f50: while the game draws, the row after the last is a free one, as it is after every shorter list, so
// the line below the last row is drawn as always; the four places have their own values again afterwards. The jumps and calls
// inside the function stay the game's (a language with fonts of its own changes two of them, games/zeus/text_layout).
//
// Always on: nothing else is drawn, nothing of the saved game is read or written, and there is no setting.
// Log: "zeus: list of goods: <ends at its last row|as in the original> ..." once at the start.
// Threads: the game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::trade_goods_list {

// Checks the place and hooks it; as in the original (logged) when it does not match.
void Attach();

// For the offline tests.
const Detour *Detours(int *count);

} // namespace zeus::trade_goods_list

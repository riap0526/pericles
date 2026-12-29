// The places of a fixed size into which Zeus.exe (SHA-256 382bcd28...0a57) copies its texts without a look at their lengths, and
// which texts go into each together (core/lang/text_room.h). Found by following every use of a text to where it is copied
// (strcpy, strcat, sprintf, written out by the compiler); the sizes are to the function's return address, or to the next address the
// code uses. Copies that are given a size are not here.
//
// A tag in a text ("[amount]") is counted as it is written. Where a text's tags are filled in before it is copied, what is put in is
// shorter than the tag, or it is a part of its own here.
#pragma once

#include "core/lang/text_room.h"

#include <iterator>

namespace zeus::language {

inline constexpr short kToEnd = core::lang::text_room::kAll;

inline constexpr core::lang::text_room::Row kTextRoomRows[] = {
    // On the stack: past the end is the return address.
    // The window of a hippodrome (0x56e960), "%s %d %s"
    {500, 14, false, {{167, 12, 12}, {167, 13, 13}}},
    {500, 14, false, {{167, 14, 14}, {167, 15, 15}}},
    {500, 14, false, {{167, 18, 18}, {167, 19, 19}}},
    {500, 13, false, {{167, 20, 21}}},
    // The window of a sanctuary (0x5825d1, 0x582661, 0x5826d3): three behind each other, each one of the god's
    {2000, 16, false, {{132, 66, 79}, {132, 80, 93}, {132, 132, 132, 1, true}, {132, 94, 107}}},
    // A site's material (0x580d6f), "%s %s": the building's name (0x587680), or "[pyramid_name] to [god]" with both filled in
    {500, 2, false, {{178, 24, 24}, {28, 0, kToEnd}, {44, 393, 393}, {157, 0, kToEnd}}},
    // A hero's hall (0x57c9af, 0x57ca9a): with the hero's name
    {100, 2, false, {{185, 59, 59}, {185, 0, 7}}},
    {100, 2, false, {{185, 62, 62}, {185, 0, 7}}},
    // What is needed for a hero (0x4faa70), "%d %s %s %s" of these at most
    {1000,
     16,
     false,
     {{98, 0, kToEnd, 3},
      {157, 0, kToEnd, 1, true},
      {8, 0, kToEnd, 1, true},
      {185, 0, kToEnd, 1, true},
      {64, 0, kToEnd, 1, true},
      {274, 0, kToEnd, 1, true},
      {44, 148, 148, 1, true},
      {23, 15, 15, 1, true}}},
    // The side panel (0x518420, 0x518750, 0x51a734, 0x597284, 0x5983d1), a walker (0x57541b, 0x5755b3)
    {1000, 28, false, {{60, 0, kToEnd}, {8, 0, kToEnd}}},
    {1000, 28, false, {{50, 0, kToEnd}}},
    {1000, 13, false, {{61, 13, 13}}},
    {1000, 28, false, {{59, 0, kToEnd, 2}}},
    {1000, 34, false, {{44, 328, 328}, {139, 0, kToEnd}}},
    {1000, 5, false, {{129, 0, kToEnd, 3}, {28, 0, kToEnd, 2}}},
    // The choice of an adventure (0x42a8e0): "%s %d", then in another text; the end of the game's help (0x50ab3f)
    {1000, 13, false, {{195, 9, 15}}},
    {2000, 1024, false, {{195, 45, 45}, {5, 152, 192, 1, true}}},
    {1000, 300, false, {{5, 150, 150}}},
    // The events (0x46bb14, 0x46ce34), "%d %s %d" (0x5b3f34, 0x5b4303)
    {200, 13, false, {{44, 139, 139}}},
    {300, 2, false, {{290, 0, kToEnd}, {44, 357, 357}}},
    {100, 26, false, {{44, 148, 148}}},
    // The editor's list of events (0x46728a, 0x4672dd): the kind, a god and the names of the next row, which are cut to 40 bytes
    {100, 48, true, {{156, 0, kToEnd}, {157, 0, kToEnd}}},
    // An event's three names (0x467ce0)
    {200, 30, false, {{23, 0, 26, 3}, {34, 0, 2, 1, true}, {157, 0, 13, 1, true}, {84, 0, 8, 1, true}}},

    // In the game's data: past the end are its variables.
    // A name offered to a new player (0x409951, 0xf2a77c)
    {32, 1, false, {{197, 0, kToEnd}}},
    // The names the editor stores (0x5c2d98, 0x5c2e35, 0x5c2ecc; the same place), and an episode's title and description
    // (0x51d076, 0x902964; 0x51d0a8, 0x9029a4)
    {32, 1, true, {{21, 0, kToEnd}, {331, 0, kToEnd, 1, true}, {139, 0, kToEnd, 1, true}, {196, 0, kToEnd, 1, true}}},
    {64, 1, true, {{44, 37, 37}}},
    {500, 1, true, {{44, 38, 38}}},
    // A year (0x527874, 0xfe2668), "%d %s"
    {52, 13, false, {{20, 0, 1}}},
    // The side panel's rows (0x51c330, 0xf9f9b0)
    {64, 16, false, {{59, 7, 7}, {133, 17, 18, 1, true}}},
    // "<player> <number>" (0x465b73, 0x916d70): a player's name has 31 bytes at most
    {128, 33, false, {{152, 0, kToEnd}}},
    // "<a building>: <city>" (0x5b2a77, 0x5b2bb4, 0x5b9501, 0x5b95b1; 0x16072d8): the city's name in full or the short one, or one
    // of 31 bytes a player or an adventure gives
    {200, 34, false, {{28, 0, kToEnd}}},
    {200,
     3,
     false,
     {{28, 0, kToEnd},
      {21, 0, kToEnd},
      {331, 0, kToEnd, 1, true}}},
    // The main menu's boxes (0x5be486, 0x5be559): 260 bytes each
    {260, 1, false, {{333, 0, kToEnd}}},
    // The hints of an overlay (0xef7f70, 0x4f6a85), its lines divided by "@L": what a house needs (0x55fb20), a building's
    // problems (0x565360), the soldiers in a house (0x5638a0) and the others
    {500, 9, false, {{66, 1, 1}, {23, 14, 14}, {23, 15, 15}, {23, 18, 18}, {23, 20, 20}, {23, 21, 21}, {23, 43, 43}}},
    {500, 15, false, {{66, 4, 4}, {66, 5, 5}, {66, 6, 6}, {66, 7, 7}, {66, 8, 8}, {66, 9, 9}, {66, 10, 10}}},
    {500, 15, false, {{66, 4, 4}, {66, 11, 11}, {66, 12, 12}, {66, 13, 13}, {66, 14, 14}, {66, 9, 9}, {66, 10, 10}}},
    {500, 40, false, {{66, 83, 83}, {66, 81, 97, 3}, {66, 2, 2, 2}, {66, 98, 99}}},
    {500, 40, false, {{66, 0, kToEnd, 2}}},
};
inline constexpr core::lang::text_room::Rooms kTextRooms{kTextRoomRows, static_cast<int>(std::size(kTextRoomRows)),
                                                         "Zeus_Editor_Text.eng"};

} // namespace zeus::language

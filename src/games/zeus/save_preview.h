// The save window's preview of a Zeus save (core/options/save_preview), read from the file alone: no game address is
// read and no game function called, so it runs on any thread (the save window reads on a thread of its own).
//
// A save is 139 blocks after a table that describes each (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57): the game reads
// them by their order and compares each block's element size and count with its own (save_read_chunk 0x50cb80); the
// addresses in the table are not used. A block with its flag set starts with a DWORD: 0x80000000 raw bytes follow,
// 0 all zeros, else that many bytes of PKWARE DCL "implode" data. Only the blocks the preview needs are unpacked; the
// others are stepped over by their length.
#pragma once

#include <cstddef>
#include <string>

#include "core/options/save_minimap_sg3.h"
#include "core/options/save_preview.h"

namespace zeus::save_preview {

// The mark of a larger city's save (core/save/svx; games/zeus/save_svx writes it). Read reads such a save too: the
// game's own blocks from its section, the buildings from 4000 up for the minimap from theirs.
inline constexpr char kLargerMark[9] = "PERICLES";

// Preview::gameFlags bits.
constexpr unsigned kScienceNames = 1; // Poseidon's two renamed buildings (science_names 0x4200f0 would hold)

// False when the file is not a save this version reads (why: the reason, for the log).
bool Read(const unsigned char *data, size_t size, core::options::save_preview::Preview *out, std::string *why);

// The minimap's pictures (core/options/save_minimap_sg3): the interface pack in the game's folder gameDir (ending in
// '\'), the building types' table read with read32 (a DWORD of the game at an address: the game's own memory, or the
// exe's file in the offline test).
core::options::save_minimap::Sg3Setup MinimapSetup(const std::wstring &gameDir, uint32_t (*read32)(uint32_t address));

// An adventure's name as the player sees it: a folder name may start with one of # & @ [ ] ^, which the game's text
// drawing shows as a blank (text_draw 0x508800: # as a space, the others have no glyph in font_glyph_map 0x63be2c);
// that character is left out.
std::string AdventureName(const std::string &stored);

} // namespace zeus::save_preview

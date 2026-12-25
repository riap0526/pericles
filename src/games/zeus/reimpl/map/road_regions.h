// The road regions of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): every road tile gets the label of the
// roads joined to it, and the ten largest regions are listed. Without the environment variables core/reimpl reads,
// none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x491fe0, no arguments: both byte tables of labels and the list of ten (0xfeb0fc: label, size) cleared; then over the
// map, row by row, each tile whose terrain has 0x40 without 4 and that has no label yet starts the next region
// (0x492120 labels it and counts its tiles), which goes into the list before the first smaller one (an equal one stays
// before it). eax is the tile offset after the map's last row.
int __cdecl RoadRegionsRebuild();

extern const core::reimpl::Replaced kRoadRegionsRebuild;

} // namespace zeus::reimpl

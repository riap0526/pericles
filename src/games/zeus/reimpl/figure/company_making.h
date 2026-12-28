// The companies of soldiers of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) made and taken away, our own implementation
// (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4dda00 (building, kind): the first free one of the companies 1 .. 20 becomes the building's, with its standard (a
// figure of the kind 0xe, made at the map's corner). kind: only its low word. The company's number, 0 when all twenty
// are in use.
int __cdecl CompanyCreateForBuilding(int building, int kind);
// 0x4de980 (company): takes it away with its standard. Its building's +0x50 is cleared without a look at the number:
// an enemy's company has -1, which is a word before the building table.
int __cdecl CompanyRemove(int company);

extern const core::reimpl::Replaced kCompanyCreateForBuilding;
extern const core::reimpl::Replaced kCompanyRemove;

} // namespace zeus::reimpl

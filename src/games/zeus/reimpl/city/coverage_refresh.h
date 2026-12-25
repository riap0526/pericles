// The city's shares of people with each service of Zeus.exe 2.1.4.0, computed again: our own implementation
// (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x491eb0, no arguments: 0x566a90 and 0x5669f0 with their eight fixed addresses (0x91ea70 .. 0x91ea7c, 0x91ea8c ..
// 0x91ea98). eax is the second one's.
int __cdecl CityCoverageRefresh();

extern const core::reimpl::Replaced kCityCoverageRefresh;

} // namespace zeus::reimpl

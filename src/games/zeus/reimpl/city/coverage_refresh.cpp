// The city's shares of people with each service of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x491eb0). It only
// calls the two functions that compute them; the addresses it gives them are the game's own, as the original pushes
// them.
#include "games/zeus/reimpl/city/coverage_refresh.h"

#include "games/zeus/reimpl/house_day_jobs.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Function;

namespace {

using FourPointersFn = int(__cdecl *)(int *a, int *b, int *c, int *d);

int *Pointer(DWORD address)
{
    return reinterpret_cast<int *>(static_cast<std::uintptr_t>(address));
}

constexpr DWORD kSharesA = 0x91ea70; // four dwords
constexpr DWORD kSharesB = 0x91ea8c; // four dwords

} // namespace

// 0x491eb0. No conditional jump.
int __cdecl CityCoverageRefresh()
{
    Function<FourPointersFn>(kCityCoverageStatsA)(Pointer(kSharesA + 4), Pointer(kSharesA + 8), Pointer(kSharesA + 12),
                                                  Pointer(kSharesA)); // 0x491ec4
    return Function<FourPointersFn>(kCityCoverageStatsB)(Pointer(kSharesB + 4), Pointer(kSharesB + 12),
                                                         Pointer(kSharesB + 8), Pointer(kSharesB)); // 0x491edd
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

const Region kRefreshWrites[] = {{kSharesA, 16}, {kSharesB, 16}};
const Callee kRefreshCallees[] = {Ours(kCityCoverageStatsA), Ours(kCityCoverageStatsB)};

} // namespace

const Replaced kCityCoverageRefresh{"coverage_refresh", 0x491eb0, {0x68, 0x70, 0xea, 0x91, 0x00, 0x68, 0x7c, 0xea},
                                    Cdecl(0), Stateful(&CityCoverageRefresh, kRefreshWrites), Calls(kRefreshCallees),
                                    Branches(0)};

} // namespace zeus::reimpl

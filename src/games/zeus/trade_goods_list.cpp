// The side panel's list of goods ends at its 18th row (trade_goods_list.h).
#include "games/zeus/trade_goods_list.h"

#include "core/log.h"

#include <cstring>

namespace zeus::trade_goods_list {
namespace {

// __cdecl without arguments, ret; only the jump at 0x51704a leads here.
const Site kDraw{"sidebar_trade_goods_draw", 0x517f50, {0x81, 0xec, 0xf8, 0x03, 0x00, 0x00, 0x53, 0x55}};
using Draw_fn = void(__cdecl *)();
Draw_fn o_Draw = nullptr;

// Behind the list's 18 rows: the number of messages last drawn, then three ints of the list of soldiers. 20 goods (1 to 22
// without 15 and 22) and two headings are 22 rows, so no more than these four are written over.
constexpr DWORD kBehind = 0xf9fd70;
constexpr int kWrittenOver = 4;
constexpr int kFreeRow = -3;

void __cdecl Draw_detour()
{
    int *const behind = At<int>(kBehind);
    int before[kWrittenOver];
    std::memcpy(before, behind, sizeof(before));
    behind[0] = kFreeRow;
    Original(o_Draw, kDraw)();
    std::memcpy(behind, before, sizeof(before));
}

} // namespace

void Attach()
{
    const bool on = Matches(kDraw) && Install(kDraw, &Draw_detour, o_Draw);
    core_log("zeus: list of goods: %s", on ? "ends at its last row"
                                          : "as in the original (its place does not match the known Zeus.exe, or the hook "
                                            "could not be installed)");
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {{&kDraw, reinterpret_cast<void *>(&Draw_detour)}};
    *count = 1;
    return kDetours;
}

} // namespace zeus::trade_goods_list

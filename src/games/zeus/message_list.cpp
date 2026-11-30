// [gameplay] message_list_full in Zeus (message_list.h). The rule, the setting and the log are the core's; here are
// Zeus's addresses.
//
// message_slot_take 0x5221b0 (Zeus.exe 2.1.4.0): no arguments, ret, the record in eax (or -1 when the list is full);
// its only caller is city_message_post (0x521aa2), which drops the message on -1 (0x521aac) and otherwise adds 1 to
// messages_count (0x521ab2) and to the sequence counter (0x521b2b). Records: 1,000 of 0x3c bytes from 0xfd3838
// (+8 year, +0xa kind, +0xc sequence, +0xf month: the writes at 0x521af0..0x521b21). The popup queue: 20 ints of
// sequence numbers at 0xfd3690 (city_message_queue_pop 0x521d30). The template's category: a short at 0xf13cb2 +
// kind * 0x50; the game's own "delete read messages" (0x522c90) keeps category 4.
#include "games/zeus/message_list.h"

#include "core/diag/guard.h"
#include "core/sim/message_list.h"

namespace zeus::message_list {
namespace {

namespace ml = core::sim::message_list;

const Site kSlotTake{"message_slot_take", 0x5221b0, {0x66, 0x83, 0x3d, 0x42, 0x38, 0xfd, 0x00, 0x00}};

core::diag::Feature g_feature{"full message list (games/zeus/message_list)"};

const ml::Layout kLayout{"zeus",
                         &g_feature,
                         0xfd3838, // the first record
                         1000,
                         0x3c,
                         0xa,      // kind
                         0xc,      // sequence
                         0x8,      // year
                         0xf,      // month
                         0xfd37f0, // messages_count
                         0xfd37e4, // message_current
                         0xfd37f4, // the sequence counter
                         0x91ec04, // year (read at 0x521ace)
                         0x91ec08, // month (read at 0x521ad5)
                         0xfd3690, // the popup queue
                         20,
                         0xf13cb2, // the templates' categories
                         0x50,
                         4};

int(__cdecl *o_SlotTake)() = nullptr;

int __cdecl SlotTake_detour()
{
    return ml::Take(kLayout, Original(o_SlotTake, kSlotTake));
}

} // namespace

void RegisterSettings()
{
    ml::RegisterSettings();
}

void Attach()
{
    if (!Matches(kSlotTake)) {
        core::diag::Disable(g_feature, "message_slot_take does not match");
        ml::Attach(kLayout, false, "message_slot_take does not match the known Zeus.exe");
        return;
    }
    if (!Install(kSlotTake, &SlotTake_detour, o_SlotTake)) {
        core::diag::Disable(g_feature, "the hook could not be installed");
        ml::Attach(kLayout, false, "the hook on message_slot_take could not be installed");
        return;
    }
    ml::Attach(kLayout, true, nullptr);
}

void LogState()
{
    ml::LogState(kLayout);
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kSlotTake, reinterpret_cast<void *>(&SlotTake_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::message_list

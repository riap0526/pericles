#include "games/zeus/replaced.h"

#include "core/diag/trace.h"
#include "core/game.h"
#include "core/platform/files.h"
#include "core/ui/notice.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/people_room.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/larger_list.h"
#include "games/zeus/reimpl/replaced_list.h"
#include "games/zeus/timing.h"

#include <string>

namespace zeus::replaced {

void Attach()
{
    unsigned long low = 0, size = 0;
    core::diag::trace::ExeDataSection(&low, &size);
    std::wstring settings = core_files_folder();
    settings += core_game()->ini_file ? core_game()->ini_file : L"";
    static const core::reimpl::Replaced *const kList[] = {ZEUS_REPLACED_FUNCTIONS};
    // The hooks the larger tables put on functions the replaced ones call.
    static core::reimpl::KnownHook hooks[8];
    int hookCount = 0;
    for (const auto leads : {&zeus::people_room::Leads, &zeus::larger_tables::Leads}) {
        int n = 0;
        const Lead *l = leads(&n);
        for (int i = 0; i < n && hookCount < static_cast<int>(sizeof hooks / sizeof hooks[0]); ++i) {
            hooks[hookCount++] = {l[i].site->address, l[i].detour};
        }
    }
    static const core::reimpl::Replaced *const kLarger[] = {ZEUS_LARGER_LIST nullptr}; // the last is no entry
    core::reimpl::Attach(core::reimpl::Game{"zeus", kList, static_cast<int>(sizeof kList / sizeof kList[0]), low, size,
                                            &zeus::timing::GameTicks,
                                            [](const char *text) { core::ui::notice::Post(text, true); }, settings,
                                            kLarger, static_cast<int>(sizeof kLarger / sizeof kLarger[0]) - 1, hooks,
                                            hookCount});
}

} // namespace zeus::replaced

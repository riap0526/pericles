#include "games/zeus/replaced.h"

#include "core/diag/trace.h"
#include "core/game.h"
#include "core/platform/files.h"
#include "core/ui/notice.h"
#include "games/zeus/timing.h"

#include <string>

namespace zeus::replaced {

void Attach()
{
    unsigned long low = 0, size = 0;
    core::diag::trace::ExeDataSection(&low, &size);
    std::wstring settings = core_files_folder();
    settings += core_game()->ini_file ? core_game()->ini_file : L"";
    // No function of this build is replaced yet: count-only addresses work without a registration.
    core::reimpl::Attach(core::reimpl::Game{"zeus", nullptr, 0, low, size, &zeus::timing::GameTicks,
                                            [](const char *text) { core::ui::notice::Post(text, true); }, settings});
}

} // namespace zeus::replaced

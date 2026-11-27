#include "games/zeus/replaced.h"

#include "core/diag/trace.h"
#include "core/game.h"
#include "core/platform/files.h"
#include "core/ui/notice.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/timing.h"

#include <string>

namespace zeus::replaced {

void Attach()
{
    unsigned long low = 0, size = 0;
    core::diag::trace::ExeDataSection(&low, &size);
    std::wstring settings = core_files_folder();
    settings += core_game()->ini_file ? core_game()->ini_file : L"";
    static const core::reimpl::Replaced *const kList[] = {
        &reimpl::kCalcGeneralDirection,
        &reimpl::kCalcMissileShooterDirection,
        &reimpl::kCalcMissileDirection,
        &reimpl::kBuildingUpdateHighestId,
        &reimpl::kHouseDecayTaxCoverage,
        &reimpl::kBuildingMain,
        &reimpl::kBuildingStorageAmount,
        &reimpl::kBuildingIsSanctuary,
        &reimpl::kBuildingTypeIsAgora,
        &reimpl::kBuildingIsGrandAgora,
        &reimpl::kBuildingIsCommonAgora,
        &reimpl::kDesirabilityAddRect,
        &reimpl::kMapRoutingGetPathOnWater,
        &reimpl::kMapRoutingGetPath,
    };
    core::reimpl::Attach(core::reimpl::Game{"zeus", kList, static_cast<int>(sizeof kList / sizeof kList[0]), low, size,
                                            &zeus::timing::GameTicks,
                                            [](const char *text) { core::ui::notice::Post(text, true); }, settings});
}

} // namespace zeus::replaced

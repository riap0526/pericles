// The registrations of this build, in the order they are handed to core/reimpl. There is one list: the game layer
// (games/zeus/replaced.cpp) and the offline comparison with the exe's own code (offline_compare.exe) both build their
// array from this macro, so a function registered here is compared offline too, and one that is not is in neither.
//
// A macro of the entries rather than an array of its own: the game layer keeps its array where it was (a static in
// its attach function), so moving the list here changed nothing in ddraw.dll.
#pragma once

#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/trade_helpers.h"
#include "games/zeus/reimpl/warning_checks.h"
#if defined(ZEUS_MATCHED)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#define ZEUS_REPLACED_FUNCTIONS_MAIN                                                                                   \
    &::zeus::reimpl::kCalcGeneralDirection, &::zeus::reimpl::kCalcMissileShooterDirection,                             \
        &::zeus::reimpl::kCalcMissileDirection, &::zeus::reimpl::kBuildingUpdateHighestId,                             \
        &::zeus::reimpl::kHouseDecayTaxCoverage, &::zeus::reimpl::kBuildingMain,                                       \
        &::zeus::reimpl::kBuildingStorageAmount, &::zeus::reimpl::kBuildingIsSanctuary,                                \
        &::zeus::reimpl::kBuildingIsGrandAgora, &::zeus::reimpl::kBuildingIsCommonAgora,                               \
        &::zeus::reimpl::kDesirabilityAddRect, &::zeus::reimpl::kMapRoutingGetPathOnWater,                             \
        &::zeus::reimpl::kMapRoutingGetPath, &::zeus::reimpl::kStorageRefusesGoods, &::zeus::reimpl::kCityStockAdd,    \
        &::zeus::reimpl::kCityStockRemove, &::zeus::reimpl::kStorageAddGoods, &::zeus::reimpl::kStorageRemoveGoods,    \
        &::zeus::reimpl::kFigureServiceCover6c, &::zeus::reimpl::kFigureServiceCover6d,                                \
        &::zeus::reimpl::kFigureServiceCover6f, &::zeus::reimpl::kFigureServiceCover71,                                \
        &::zeus::reimpl::kFigureServiceCover77, &::zeus::reimpl::kFigureServiceCover78,                                \
        &::zeus::reimpl::kFigureServiceCover4e, &::zeus::reimpl::kFigureServiceReduceRisks,                            \
        &::zeus::reimpl::kFigureServiceReduceF4, &::zeus::reimpl::kBuildingGoodsTotal,                                 \
        &::zeus::reimpl::kFigureMarketDistribute, &::zeus::reimpl::kFigureTrailMark,                                   \
        &::zeus::reimpl::kBuildingPairRoadAccessTile, &::zeus::reimpl::kBuildingPairHasRoadAccess,                     \
        &::zeus::reimpl::kWorkshopStartNextBatch, &::zeus::reimpl::kWorkshopNeedsMaterial,                             \
        &::zeus::reimpl::kStoragePickGoodToGet, &::zeus::reimpl::kStoragePickGoodToEmpty,                              \
        &::zeus::reimpl::kAgoraGoodSetting, &::zeus::reimpl::kAgoraStallsStock, &::zeus::reimpl::kAgoraStallsCostSum,  \
        &::zeus::reimpl::kHouseConsumeGoods, &::zeus::reimpl::kHouseCheckTile,                                         \
        &::zeus::reimpl::kHouseResetDayCounters, &::zeus::reimpl::kCityResetPairIfValid,                               \
        &::zeus::reimpl::kDayResetScratch, &::zeus::reimpl::kFigureCountType57,                                        \
        &::zeus::reimpl::kCityWarningCheckFood, &::zeus::reimpl::kCityWarningCheckUnrest,                              \
        &::zeus::reimpl::kCityWarningCheckHygiene, &::zeus::reimpl::kCityWarningCheckPopularity,                       \
        &::zeus::reimpl::kFigureWarningEncounter, &::zeus::reimpl::kVendorGoToStorage, \
        &::zeus::reimpl::kVendorCarriesAnything, &::zeus::reimpl::kVendorLoadsFromCounters, \
        &::zeus::reimpl::kVendorLoadsFromStorage, &::zeus::reimpl::kVendorLoadsFromGranary, \
        &::zeus::reimpl::kVendorReleaseCarrier, &::zeus::reimpl::kTraderQuotaReached, \
        &::zeus::reimpl::kTraderCanSellTo, &::zeus::reimpl::kCityCanImportGoods, &::zeus::reimpl::kTraderCanBuyFrom, \
        &::zeus::reimpl::kTraderCanSellInto, &::zeus::reimpl::kTraderSellOneLoad, &::zeus::reimpl::kFinancePayImport, \
        &::zeus::reimpl::kTraderRecordSold, &::zeus::reimpl::kTraderRecordBought, \
        &::zeus::reimpl::kClosestBurningRuin, &::zeus::reimpl::kClosestIdleSuperintendent, \
        &::zeus::reimpl::kSentryPickPatrol, &::zeus::reimpl::kPriestFindAnimal, &::zeus::reimpl::kPriestFindStorage, \
        &::zeus::reimpl::kClosestHouseWithRoom, &::zeus::reimpl::kPopulationAddHomeless, \
        &::zeus::reimpl::kAmbientCountsShift, &::zeus::reimpl::kFireFigureAction, \
        &::zeus::reimpl::kGrowerAddHarvest, &::zeus::reimpl::kGrowerUnload, &::zeus::reimpl::kGrowerFinishWork, \
        &::zeus::reimpl::kGrowerReturnHome, &::zeus::reimpl::kHerderReachedAnimal, \
        &::zeus::reimpl::kHerderDepositGoods, &::zeus::reimpl::kCartCheckArrival, &::zeus::reimpl::kStoremanFacing, \
        &::zeus::reimpl::kDonkeyCaravanOf, &::zeus::reimpl::kDonkeyLoadLevel, &::zeus::reimpl::kAssistantImage, \
        &::zeus::reimpl::kAssistantVendorOf, &::zeus::reimpl::kFigureAttackableAt, \
        &::zeus::reimpl::kMissileTargetHere, &::zeus::reimpl::kHorseTileIsExit, &::zeus::reimpl::kHorseImageDirection, \
        &::zeus::reimpl::kTraderBuyOneLoad, &::zeus::reimpl::kCaravanRecheckStorage, \
        &::zeus::reimpl::kShipRecheckStorage, \
        &::zeus::reimpl::kTileNeighborsHaveFlags, \
        &::zeus::reimpl::kTileNeighborsMatchFlags, &::zeus::reimpl::kTileNeighborsMarkBuilding83, \
        &::zeus::reimpl::kTileNeighborsCount, &::zeus::reimpl::kFootprintTileWithFlaggedNeighbors, \
        &::zeus::reimpl::kMapPointInside, &::zeus::reimpl::kDesirabilityClass, \
        &::zeus::reimpl::kStorageTakeFromPool, &::zeus::reimpl::kStorageReturnToPool, \
        &::zeus::reimpl::kBuildingFind3c3eByLink, &::zeus::reimpl::kFigureTakeCycleSlot, \
        &::zeus::reimpl::kFigureRecordFlag, &::zeus::reimpl::kFigureLinkTarget, &::zeus::reimpl::kFigureIsTargetable, \
        &::zeus::reimpl::kHeroIsPresent, &::zeus::reimpl::kFigureTakeScratchRecord, &::zeus::reimpl::kCityFindByKey, \
        &::zeus::reimpl::kFinanceTaxEstimate, &::zeus::reimpl::kFinanceYearEstimate, &::zeus::reimpl::kFinanceTotals, \
        &::zeus::reimpl::kFinanceCapAt7, &::zeus::reimpl::kRatingLowest, &::zeus::reimpl::kRatingCountBelow, \
        &::zeus::reimpl::kRatingUpdate, &::zeus::reimpl::kCountersBumpPair, &::zeus::reimpl::kConst25, \
        &::zeus::reimpl::kPercent25OfPopulation, &::zeus::reimpl::kTypeIs33, &::zeus::reimpl::kTypeIs33Or3b, \
        &::zeus::reimpl::kImageGroupRemap

// The matched functions (matched/) are in this build only with ZEUS_MATCHED: ddraw.dll when the build option is on,
// the offline comparison always.
#if defined(ZEUS_MATCHED)
#define ZEUS_REPLACED_FUNCTIONS ZEUS_REPLACED_FUNCTIONS_MAIN, ZEUS_MATCHED_FUNCTIONS
#else
#define ZEUS_REPLACED_FUNCTIONS ZEUS_REPLACED_FUNCTIONS_MAIN
#endif

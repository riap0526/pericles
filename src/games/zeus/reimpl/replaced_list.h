// The registrations of this build, in the order they are handed to core/reimpl. There is one list: the game layer
// (games/zeus/replaced.cpp) and the offline comparison with the exe's own code (offline_compare.exe) both build their
// array from this macro, so a function registered here is compared offline too, and one that is not is in neither.
//
// A macro of the entries rather than an array of its own: the game layer keeps its array where it was (a static in
// its attach function), so moving the list here changed nothing in ddraw.dll.
#pragma once

#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_goods.h"
#include "games/zeus/reimpl/figure_moves.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/event_queries.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/goods_checks.h"
#include "games/zeus/reimpl/population_houses.h"
#include "games/zeus/reimpl/route_flood.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/tile_search.h"
#include "games/zeus/reimpl/trade_helpers.h"
#include "games/zeus/reimpl/warning_checks.h"
#include "games/zeus/reimpl/season_and_city.h"
#include "games/zeus/reimpl/event_god_queries.h"
#include "games/zeus/reimpl/war_and_moves.h"
#include "games/zeus/reimpl/undo_countdown.h"
#include "games/zeus/reimpl/year_month_counters.h"
#include "games/zeus/reimpl/house_day_jobs.h"
#include "games/zeus/reimpl/city_event_methods.h"
#include "games/zeus/reimpl/legion_figure_jobs.h"
#include "games/zeus/reimpl/terrain_context.h"
#include "games/zeus/reimpl/record_inits.h"
#include "games/zeus/reimpl/bounded_writes.h"
#include "games/zeus/reimpl/figure_army_counts.h"
#include "games/zeus/reimpl/table_lookups.h"
#include "games/zeus/reimpl/building/circuit.h"
#include "games/zeus/reimpl/building/market_shortages.h"
#include "games/zeus/reimpl/building/monument_goods.h"
#include "games/zeus/reimpl/city/labor_available.h"
#include "games/zeus/reimpl/event/event_messages.h"
#include "games/zeus/reimpl/event/event_timing.h"
#include "games/zeus/reimpl/event/monument_goals.h"
#include "games/zeus/reimpl/figure/agora_targets.h"
#include "games/zeus/reimpl/figure/army_recount.h"
#include "games/zeus/reimpl/figure/attack_target.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure/hero_targets.h"
#include "games/zeus/reimpl/figure/priest_altar.h"
#include "games/zeus/reimpl/figure/walker_orders.h"
#include "games/zeus/reimpl/figure/company_orders.h"
#include "games/zeus/reimpl/figure/monster_fight.h"
#include "games/zeus/reimpl/map/enemy_routes.h"
#include "games/zeus/reimpl/map/route_mask.h"
#include "games/zeus/reimpl/building/market_supply.h"
#include "games/zeus/reimpl/building/goods_receivers.h"
#include "games/zeus/reimpl/city/industry_day.h"
#include "games/zeus/reimpl/city/soldiers_count.h"
#include "games/zeus/reimpl/city/random_draw.h"
#include "games/zeus/reimpl/figure/company_making.h"
#include "games/zeus/reimpl/figure/priest_errands.h"
#include "games/zeus/reimpl/figure/missiles_and_trains.h"
#include "games/zeus/reimpl/figure/herds.h"
#include "games/zeus/reimpl/figure/school_walkers.h"
#include "games/zeus/reimpl/figure/cart_senders.h"
#include "games/zeus/reimpl/figure/vendor_carriers.h"
#include "games/zeus/reimpl/figure/vendor_takes.h"
#include "games/zeus/reimpl/figure/immigrants.h"
#include "games/zeus/reimpl/city/houses_and_people.h"
#include "games/zeus/reimpl/building/monument_parts.h"
#include "games/zeus/reimpl/event/event_message_fill.h"
#include "games/zeus/reimpl/map/map_walks.h"
#include "games/zeus/reimpl/map/resource_tiles.h"
#include "games/zeus/reimpl/building/harvest.h"
#include "games/zeus/reimpl/building/house_totals.h"
#include "games/zeus/reimpl/building/model_queries.h"
#include "games/zeus/reimpl/building/stock_totals.h"
#include "games/zeus/reimpl/building/two_part.h"
#include "games/zeus/reimpl/city/coverage_refresh.h"
#include "games/zeus/reimpl/city/income_and_tax.h"
#include "games/zeus/reimpl/event/city_favor.h"
#include "games/zeus/reimpl/figure/army_morale.h"
#include "games/zeus/reimpl/map/road_regions.h"
#include "games/zeus/reimpl/event/god_sanctuary.h"
#if defined(ZEUS_MATCHED)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#define ZEUS_REPLACED_FUNCTIONS_MAIN                                                                                   \
    &::zeus::reimpl::kCalcGeneralDirection, &::zeus::reimpl::kCalcMissileShooterDirection,                             \
        &::zeus::reimpl::kCalcMissileDirection, &::zeus::reimpl::kBuildingUpdateHighestId,                             \
        &::zeus::reimpl::kHouseDecayTaxCoverage, &::zeus::reimpl::kBuildingMain,                                       \
        &::zeus::reimpl::kBuildingStorageAmount, &::zeus::reimpl::kBuildingIsSanctuary,                                \
        &::zeus::reimpl::kBuildingTypeIsAgora, &::zeus::reimpl::kNbrSameHeight,                                       \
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
        &::zeus::reimpl::kImageGroupRemap, \
        &::zeus::reimpl::kSideSoldierCountAdjust, \
        &::zeus::reimpl::kFigureAssignCycleSlot, &::zeus::reimpl::kModeValue56f0d0,                                    \
        &::zeus::reimpl::kMapPointInsideMargin, &::zeus::reimpl::kBuildingCheckLinkedFigure,                           \
        &::zeus::reimpl::kTerrainHeightStep, &::zeus::reimpl::kImageForKindA, &::zeus::reimpl::kImageForKindB,         \
        &::zeus::reimpl::kFootprintTilesClear, &::zeus::reimpl::kForeignCityCheck,                                     \
        &::zeus::reimpl::kPopulationAddNoting, &::zeus::reimpl::kPopulationRemoveCall,                                 \
        &::zeus::reimpl::kPopulationRemove, &::zeus::reimpl::kBuildingChainSum,                                        \
        &::zeus::reimpl::kBuildingChainNeedsWork, &::zeus::reimpl::kNeighbourHasFigureHere,                            \
        &::zeus::reimpl::kFigureAtBuildingState78, &::zeus::reimpl::kTerrainAllows,                                    \
        &::zeus::reimpl::kBuildingGoodsByKind, &::zeus::reimpl::kBuildingCanAccept, &::zeus::reimpl::kFigureCycleKind, \
        &::zeus::reimpl::kTypeCategory, &::zeus::reimpl::kHouseLevelGapA, &::zeus::reimpl::kHouseLevelGapB,            \
        &::zeus::reimpl::kBuildingClass3Level, &::zeus::reimpl::kRouteFloodReachesA,                                   \
        &::zeus::reimpl::kRouteFloodCall, &::zeus::reimpl::kRouteFloodReachesB, &::zeus::reimpl::kRouteFloodReachesC, \
        &::zeus::reimpl::kTileTwoBitField, &::zeus::reimpl::kClearTwoCnt, \
        &::zeus::reimpl::kFigureAdvanceTick, \
        &::zeus::reimpl::kFigureTileHeightUpdate, &::zeus::reimpl::kFigureCorpseCountdown, \
        &::zeus::reimpl::kFormationResetAction, &::zeus::reimpl::kFigureInActiveFormation, \
        &::zeus::reimpl::kCurrentHealthyAtPost, &::zeus::reimpl::kMovementClassInSet, \
        &::zeus::reimpl::kCartImageGroup, &::zeus::reimpl::kTowerSentryPickTarget, \
        &::zeus::reimpl::kMissileTargetByPriority, &::zeus::reimpl::kSoldierNearestEnemy, \
        &::zeus::reimpl::kCanLaunchMissile, &::zeus::reimpl::kCrossCountryDelta, &::zeus::reimpl::kCrossCountryAdvanceY, \
        &::zeus::reimpl::kCrossCountryAdvanceX, &::zeus::reimpl::kFigureBusyOrFlag10, &::zeus::reimpl::kFigureIsPoseidon, \
        &::zeus::reimpl::kGodHostileInPerson, &::zeus::reimpl::kFindKind3bNear, &::zeus::reimpl::kNextOwnedOfKind, \
        &::zeus::reimpl::kApolloCanFightMonster, &::zeus::reimpl::kFigureMayAttackMythic, \
        &::zeus::reimpl::kBuildingAddInputGoods, &::zeus::reimpl::kDeliveryMarkBuilding, \
        &::zeus::reimpl::kHouseImageGroupLevel, &::zeus::reimpl::kHouseImageGroup, \
        &::zeus::reimpl::kRouteReachRoad, &::zeus::reimpl::kRouteReachMask11c, &::zeus::reimpl::kRouteReachMask15c, \
        &::zeus::reimpl::kRouteReachMask200, &::zeus::reimpl::kRouteReachMask13c, &::zeus::reimpl::kRouteReachMask12c, \
        &::zeus::reimpl::kRouteReachMask19c, &::zeus::reimpl::kRouteReachMask10c, &::zeus::reimpl::kRouteReachWalls, \
        &::zeus::reimpl::kEventKindFlagA, &::zeus::reimpl::kEventKindFlagB, &::zeus::reimpl::kEventKindHasCity,        \
        &::zeus::reimpl::kEventRequestOpen, &::zeus::reimpl::kEventIsOtherLive, &::zeus::reimpl::kEventByNumber,       \
        &::zeus::reimpl::kEventPassesFilter, &::zeus::reimpl::kEventCity, &::zeus::reimpl::kEventDueThisMonth,         \
        &::zeus::reimpl::kEventNotYetDue, &::zeus::reimpl::kEventUnderWay, &::zeus::reimpl::kEventMonthsLeft,          \
        &::zeus::reimpl::kEventOfMessage, &::zeus::reimpl::kEventHasProgress, &::zeus::reimpl::kEventIsHelpRequest,    \
        &::zeus::reimpl::kEventAmount, &::zeus::reimpl::kCompanyEventCity, &::zeus::reimpl::kCityGoodsFlag,            \
        &::zeus::reimpl::kCityRecordOpen, &::zeus::reimpl::kCityRecordIsActive, &::zeus::reimpl::kCityRecordVisible,   \
        &::zeus::reimpl::kCityVisibleOrActive, &::zeus::reimpl::kCityStrength,                                         \
        &::zeus::reimpl::kCityStrengthThreeFifths, &::zeus::reimpl::kCityThreeSum, &::zeus::reimpl::kCityListBcHas,    \
        &::zeus::reimpl::kCityListC4Has, &::zeus::reimpl::kMapCityListA8Has, &::zeus::reimpl::kMapCityListBcHas,       \
        &::zeus::reimpl::kMapCityListC4Has, &::zeus::reimpl::kMapObjectCity, &::zeus::reimpl::kGoalEventStateIs10,     \
        &::zeus::reimpl::kGoalCityStateIs2, &::zeus::reimpl::kRouteTravelTime, &::zeus::reimpl::kAdventureGodAt,       \
        &::zeus::reimpl::kAdventureMonsterAt, &::zeus::reimpl::kAdventureHeroAt, &::zeus::reimpl::kGodHostileMonster,  \
        &::zeus::reimpl::kGodFriendlyMonster, &::zeus::reimpl::kMonsterHero, &::zeus::reimpl::kAdventureGodSlot,       \
        &::zeus::reimpl::kAdventureMonsterSlot, &::zeus::reimpl::kAdventureHeroSlot,                                   \
        &::zeus::reimpl::kAdventureMonsterFriendly, &::zeus::reimpl::kAdventureSlotSide, &::zeus::reimpl::kHeroHall,   \
        &::zeus::reimpl::kHeroCanBuildHall, &::zeus::reimpl::kBuildMenuHasItem, &::zeus::reimpl::kEnemiesPresent,      \
        &::zeus::reimpl::kTrackTileListed, &::zeus::reimpl::kBuildingTypeGod, &::zeus::reimpl::kMonsterWalksOnLand,    \
        &::zeus::reimpl::kBuildingIsOrchardTree, &::zeus::reimpl::kOrchardYieldPercent,                                \
        &::zeus::reimpl::kOrchardTreeYield, &::zeus::reimpl::kBuildingFindForFigure, &::zeus::reimpl::kBuildingIsField, \
        &::zeus::reimpl::kGodCanBuildSanctuary, &::zeus::reimpl::kClassCostEstimate, \
        &::zeus::reimpl::kGoodsGodWaiting, &::zeus::reimpl::kMonthStatsRollover,                                       \
        &::zeus::reimpl::kRatingOverallUpdate, &::zeus::reimpl::kHousesPopulationSum,                                  \
        &::zeus::reimpl::kPopulationRequestYearly, &::zeus::reimpl::kOrchardsAgeTick,                             \
        &::zeus::reimpl::kOrchardAgeDecrement, &::zeus::reimpl::kOrchardsSeasonReset,                             \
        &::zeus::reimpl::kOrchardHarvestReset, &::zeus::reimpl::kGodsFourSanctuaries,                             \
        &::zeus::reimpl::kBuilding85CostShare, &::zeus::reimpl::kCityUnrestLevel, &::zeus::reimpl::kYearCycleCheck, \
        &::zeus::reimpl::kCityRatioBelowHalf, &::zeus::reimpl::kTierMonthlyIncome,                               \
        &::zeus::reimpl::kTierPopularityAdjust, &::zeus::reimpl::kEventIsType1Or1e,                               \
        &::zeus::reimpl::kEventType1Active, &::zeus::reimpl::kEventField2e, &::zeus::reimpl::kEventType4Active,    \
        &::zeus::reimpl::kGodBaseValue, &::zeus::reimpl::kGodValueByFlag, &::zeus::reimpl::kBuildingIsType2c2d85,  \
        &::zeus::reimpl::kBuildingIsType2936, &::zeus::reimpl::kBuildingIsTypeSet4f,                             \
        &::zeus::reimpl::kBuildingIsLivedHouse, &::zeus::reimpl::kFigureRouteTileAhead,                          \
        &::zeus::reimpl::kFigureKindPercent, &::zeus::reimpl::kFigureFindTargetNear,                              \
        &::zeus::reimpl::kFigureFindTargetAt, &::zeus::reimpl::kFigureFaceTargetTick,                            \
        &::zeus::reimpl::kFigureNextRouteDirection, &::zeus::reimpl::kFormationNearestBuilding,                  \
        &::zeus::reimpl::kFigureNearestOf8Points, &::zeus::reimpl::kMonsterKindFlag,                             \
        &::zeus::reimpl::kFigureNearestType35, &::zeus::reimpl::kFigureNearestReachable28,                       \
        &::zeus::reimpl::kBestOf5Hundreds, &::zeus::reimpl::kFigureFindFreeWaterTile, &::zeus::reimpl::kRoamAdjacentRoads, \
        &::zeus::reimpl::kUndoReduceTimeAvailable, \
        &::zeus::reimpl::kFloodReach17d, &::zeus::reimpl::kFloodFirstListed, &::zeus::reimpl::kFloodFindLast, \
        &::zeus::reimpl::kFloodFindFirst, &::zeus::reimpl::kFloodAll, &::zeus::reimpl::kRegionLabel, \
        &::zeus::reimpl::kFindBestTile, &::zeus::reimpl::kRingBestTile, &::zeus::reimpl::kRoadAccess4, \
        &::zeus::reimpl::kRoadAccessTwo, &::zeus::reimpl::kHousesTake, &::zeus::reimpl::kPopulationMoodChange, \
        &::zeus::reimpl::kPopulationYearAverage, &::zeus::reimpl::kPopulationLeave, \
        &::zeus::reimpl::kBuildingWorkerBonus, &::zeus::reimpl::kBuildingMark16, \
        &::zeus::reimpl::kBuildingWorkersFull, &::zeus::reimpl::kBuildingWalkerValid, &::zeus::reimpl::kValueTier, \
        &::zeus::reimpl::kList5Has, &::zeus::reimpl::kAgoraRestockFlags, &::zeus::reimpl::kAgoraStockFlags, \
        &::zeus::reimpl::kBuildingGoodsBelow, &::zeus::reimpl::kBuildingGoodsTotal5, \
        &::zeus::reimpl::kBuildingProgressPercent, &::zeus::reimpl::kOrchardSeasonFlag, \
        &::zeus::reimpl::kStorageFindReceiver, &::zeus::reimpl::kHouseServiceDecay, \
        &::zeus::reimpl::kHouseWaterFlagsReset, &::zeus::reimpl::kBuildingDesirabilityUpdate, \
        &::zeus::reimpl::kHouseListFill, &::zeus::reimpl::kBuildingTimerTick, \
        &::zeus::reimpl::kGranaryStocksCalculate, &::zeus::reimpl::kBuildingUnlinkFigure, \
        &::zeus::reimpl::kCitiesYearClear, &::zeus::reimpl::kYearResetCounters, \
        &::zeus::reimpl::kCityCoverageStatsA, &::zeus::reimpl::kCityCoverageStatsB, \
        &::zeus::reimpl::kCityAddFavor, &::zeus::reimpl::kCityFavorDrift, &::zeus::reimpl::kCityValueSub, \
        &::zeus::reimpl::kCityValueMove, &::zeus::reimpl::kQueuedRecordsAdd, &::zeus::reimpl::kRouteFind, \
        &::zeus::reimpl::kEventNextKind4, &::zeus::reimpl::kInvasionEventNext, \
        &::zeus::reimpl::kFormationLegionTotals, &::zeus::reimpl::kLegionDamageDecrease, \
        &::zeus::reimpl::kLegionMaxFiguresSet, &::zeus::reimpl::kFormationUpdateDirections, \
        &::zeus::reimpl::kFigureUnlinkTarget, &::zeus::reimpl::kFigureScratchClear, \
        &::zeus::reimpl::kTerrainImageContextGet, &::zeus::reimpl::kQueuedRecordInit, \
        &::zeus::reimpl::kEventClearFields, &::zeus::reimpl::kCityRelation, &::zeus::reimpl::kNodePoolAlloc, \
        &::zeus::reimpl::kTextUpper, &::zeus::reimpl::kGotoTargetCtor, &::zeus::reimpl::kFigureChainLeader, \
        &::zeus::reimpl::kFigureCountType, &::zeus::reimpl::kFigureCountThree, &::zeus::reimpl::kMilitaryTotals, \
        &::zeus::reimpl::kFigureRingTarget, &::zeus::reimpl::kTradeFlagsPct, &::zeus::reimpl::kSlotRecordCopy, \
        &::zeus::reimpl::kBldSlotTile, \
        &::zeus::reimpl::kModelLayoutTable, \
        &::zeus::reimpl::kModelTable5e4, &::zeus::reimpl::kBuildingPartCount, &::zeus::reimpl::kModelTableCcc, \
        &::zeus::reimpl::kModelStageIndex, &::zeus::reimpl::kModelIsTopPart, &::zeus::reimpl::kModelWorkersCap, \
        &::zeus::reimpl::kModelLayerShownA, &::zeus::reimpl::kModelLayerShownB, \
        &::zeus::reimpl::kBuildingTypeFarmlike, &::zeus::reimpl::kGodSanctuaryType, \
        &::zeus::reimpl::kHouseTaxMonth, &::zeus::reimpl::kTradeIncomeEstimate, &::zeus::reimpl::kCityIncomeEstimate, \
        &::zeus::reimpl::kIncomeRatioFull, &::zeus::reimpl::kIncomeRatioPeople, &::zeus::reimpl::kIncomeRatiosRefresh, \
        &::zeus::reimpl::kHousesMoodChange, &::zeus::reimpl::kHousesRoomRefresh, \
        &::zeus::reimpl::kHousesCulturePoints, &::zeus::reimpl::kBuildingDbCounterStep, \
        &::zeus::reimpl::kStoragesAccessTotals, &::zeus::reimpl::kFoodTotalsRefresh, &::zeus::reimpl::kCircuitWalk, \
        &::zeus::reimpl::kCircuitCheck, &::zeus::reimpl::kHarvestMonthsRefresh, &::zeus::reimpl::kHarvestMarkFarms, \
        &::zeus::reimpl::kBuilding50TileSpan, &::zeus::reimpl::kBuilding50RoadRefresh, \
        &::zeus::reimpl::kBuilding50RoadFlag, &::zeus::reimpl::kRoadRegionsRebuild, \
        &::zeus::reimpl::kCitiesFavorDrift, &::zeus::reimpl::kTierCityFavor, &::zeus::reimpl::kArmiesMoraleDay, \
        &::zeus::reimpl::kCityCoverageRefresh, \
        &::zeus::reimpl::kMarketMissingFoods, &::zeus::reimpl::kMarketMissingGoods, \
        &::zeus::reimpl::kMarketMissingArmament, &::zeus::reimpl::kMarketArmamentSource, \
        &::zeus::reimpl::kMonumentGoodsFlag, &::zeus::reimpl::kLaborAvailableRecalc, \
        &::zeus::reimpl::kEventCityAttitude, &::zeus::reimpl::kEventCityAttitudeClass, \
        &::zeus::reimpl::kEventFillMessage, &::zeus::reimpl::kEventMessageTitle, \
        &::zeus::reimpl::kEventMessageFirst, &::zeus::reimpl::kEventSetDefaults, \
        &::zeus::reimpl::kEventNextRequest, &::zeus::reimpl::kEventTravelMonths, \
        &::zeus::reimpl::kEventMonthsToWarn, &::zeus::reimpl::kObjectiveMonumentsLocate, \
        &::zeus::reimpl::kAdventureMonumentSlot, &::zeus::reimpl::kMonumentKindHasVariant, \
        &::zeus::reimpl::kCommonAgoraTargetCtor, &::zeus::reimpl::kGrandAgoraTargetCtor, \
        &::zeus::reimpl::kArmiesRecount, &::zeus::reimpl::kArmyMoraleLossOnDeath, \
        &::zeus::reimpl::kArmyMoraleAdd, &::zeus::reimpl::kSoldierNextHouse, \
        &::zeus::reimpl::kFigureStartAttackBuilding, &::zeus::reimpl::kFigureChainLeaderOf, \
        &::zeus::reimpl::kMonsterStatsLoad, &::zeus::reimpl::kMonsterReleaseFighters, \
        &::zeus::reimpl::kDesirabilityUpdateTerrain, &::zeus::reimpl::kFloodReach13d, \
        &::zeus::reimpl::kNearestRingTile, &::zeus::reimpl::kTileNeighborsGrowthAtMost, \
        &::zeus::reimpl::kResourceTileFindNearest, &::zeus::reimpl::kResourceTileFindNearestIn, \
        &::zeus::reimpl::kResourceTileExists, \
        &::zeus::reimpl::kFigureRouteRemove, &::zeus::reimpl::kFigureRouteNextDirection, \
        &::zeus::reimpl::kCrossCountryMove, &::zeus::reimpl::kFigurePlaceAt, &::zeus::reimpl::kTileHeadsDropDead, \
        &::zeus::reimpl::kFigureDestNearTile, &::zeus::reimpl::kFigureDropTargetLinks, \
        &::zeus::reimpl::kFigureAttackNearTarget, &::zeus::reimpl::kMonsterNearestFigure, \
        &::zeus::reimpl::kMonsterNearestTile, &::zeus::reimpl::kHeroNearestGod, \
        &::zeus::reimpl::kHeroNearestMonsterExcept, &::zeus::reimpl::kHeroNearestMonsterOf, \
        &::zeus::reimpl::kHeroFindOtherTarget, &::zeus::reimpl::kHeroTargetKinds5And1, \
        &::zeus::reimpl::kPriestChooseErrand, &::zeus::reimpl::kPriestAltarReserve, \
        &::zeus::reimpl::kPriestAltarWait, &::zeus::reimpl::kPriestAltarRelease, \
        &::zeus::reimpl::kBuildingAltarPart, &::zeus::reimpl::kCarrierGoNextBuilding, \
        &::zeus::reimpl::kCarrierGoFirstBuilding, &::zeus::reimpl::kFigureTurnBackIfFlag, \
        &::zeus::reimpl::kSuperintendentSeekFire, &::zeus::reimpl::kSuperintendentSeekIntruder, \
        &::zeus::reimpl::kVendorGoHome, &::zeus::reimpl::kVendorHomeOrDone, &::zeus::reimpl::kVendorHomeOrDoneB, \
        &::zeus::reimpl::kFindFreeKind33, &::zeus::reimpl::kWalkerAcceptsBuilding, \
        &::zeus::reimpl::kHunterGoOwnedAnimal, &::zeus::reimpl::kHunterGoReadyAnimal, \
        &::zeus::reimpl::kFigureGoHomeWithAction, &::zeus::reimpl::kCompaniesTimersUpdate, \
        &::zeus::reimpl::kGodTurnSoldiersBack, &::zeus::reimpl::kFigureNibbleAdd, \
        &::zeus::reimpl::kEnemyRouteFlood, &::zeus::reimpl::kEnemyRouteFloodCall, \
        &::zeus::reimpl::kEnemyRouteGridUpdate, &::zeus::reimpl::kEnemyRouteGridRebuild, \
        &::zeus::reimpl::kEnemyRouteGridRebuildJump, \
        &::zeus::reimpl::kEventMessageFill, \
        &::zeus::reimpl::kResourceTradeStateDrop, &::zeus::reimpl::kGodDeliverPendingGoods, \
        &::zeus::reimpl::kMonumentsTick, &::zeus::reimpl::kMonumentPartIs5Or6d, \
        &::zeus::reimpl::kSanctuaryEntrancePart, &::zeus::reimpl::kSanctuaryAltarRoadTile, \
        &::zeus::reimpl::kCitySoldiersCount, \
        &::zeus::reimpl::kIndustryDayCount, &::zeus::reimpl::kFarmOnFertileGround, \
        &::zeus::reimpl::kFootprintHasTerrain, &::zeus::reimpl::kFootprintIsFertile, \
        &::zeus::reimpl::kBuildingOnFertileGround, &::zeus::reimpl::kIncomingGoodsCount, \
        &::zeus::reimpl::kStorageFindGoodToSend, &::zeus::reimpl::kGoodsReceiverExists, \
        &::zeus::reimpl::kWorkshopReceiverExists, &::zeus::reimpl::kStorageCanSendGood, \
        &::zeus::reimpl::kStoragesRoomForGood, \
        &::zeus::reimpl::kMarketFindSupply, &::zeus::reimpl::kAgoraMainOf, \
        &::zeus::reimpl::kRouteMaskUpdate, &::zeus::reimpl::kRouteMaskRebuild, \
        &::zeus::reimpl::kImmigrantCartCreate, \
        &::zeus::reimpl::kImmigrantFamilyCreate, \
        &::zeus::reimpl::kHousesSendImmigrants, \
        &::zeus::reimpl::kHomelessCreate, \
        &::zeus::reimpl::kHousesEvictOvercrowded, \
        &::zeus::reimpl::kHousesSpawnRandomWalkers, \
        &::zeus::reimpl::kVendorTakeFoodSlot, \
        &::zeus::reimpl::kVendorTakeGoodsSlot, \
        &::zeus::reimpl::kVendorTakeArmamentSlot, \
        &::zeus::reimpl::kVendorCreateArmsCarriers, \
        &::zeus::reimpl::kVendorTakeArms, \
        &::zeus::reimpl::kVendorCreateGoodsCarriers, \
        &::zeus::reimpl::kVendorCreateArmamentCarriers, \
        &::zeus::reimpl::kVendorCreateFoodCarriers, \
        &::zeus::reimpl::kVendorTakeFood, \
        &::zeus::reimpl::kVendorTakeGoods, \
        &::zeus::reimpl::kVendorTakeArmament, \
        &::zeus::reimpl::kBibliothekeSendScholar, \
        &::zeus::reimpl::kObservatorySendAstronomer, \
        &::zeus::reimpl::kUniversitySendTrainees, \
        &::zeus::reimpl::kLaboratorySendInventor, \
        &::zeus::reimpl::kInventorsWorkshopSendTrainee, \
        &::zeus::reimpl::kMuseumSendCurator, \
        &::zeus::reimpl::kCorralSendCart, \
        &::zeus::reimpl::kChariotFactorySendBuyer, \
        &::zeus::reimpl::kFormationHerdSpawn, \
        &::zeus::reimpl::kFormationUpdateAll, \
        &::zeus::reimpl::kHerdAnimalsBreedAndCull, \
        &::zeus::reimpl::kSanctuarySpawnPriest, \
        &::zeus::reimpl::kPriestCollectOffering, \
        &::zeus::reimpl::kFigureLaunchMissile, \
        &::zeus::reimpl::kCartTrainCreate, \
        &::zeus::reimpl::kEffectShootAtBuilding, \
        &::zeus::reimpl::kRandomGenerateNext, \
        &::zeus::reimpl::kCompanyCreateForBuilding, &::zeus::reimpl::kCompanyRemove

// The matched functions (matched/) are in this build only with ZEUS_MATCHED: ddraw.dll when the build option is on,
// the offline comparison always.
#if defined(ZEUS_MATCHED)
#define ZEUS_REPLACED_FUNCTIONS ZEUS_REPLACED_FUNCTIONS_MAIN, ZEUS_MATCHED_FUNCTIONS
#else
#define ZEUS_REPLACED_FUNCTIONS ZEUS_REPLACED_FUNCTIONS_MAIN
#endif

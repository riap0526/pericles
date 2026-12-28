// Every registration of this build and what shows that it is right when the tables lie in the larger layout
// (core/hook/relocate.h). core/reimpl installs a registration there only when it is named here; any other stays the
// game's own function, and the log names it. A new registration goes into one of the groups below, or stays out until
// its evidence is there (the check of this folder asks for it).
//
// Apart from the registration line on purpose: a function joins a group without its registration changing. Each entry
// is a name of replaced_list.h (ZEUS_REPLACED_FUNCTIONS), followed by a comma, in one group only.
#pragma once

#include "games/zeus/reimpl/replaced_list.h"

// They read or write a table that gets more records, with a record number that can pass the game's own count: each
// takes every table's place and count where it uses them (core/hook/limit_table.h, games/zeus/limit_tables.h), or
// leaves that to what it calls (it declares such a table's memory, or hands on a record number of its caller's), and
// was compared so with numbers past the game's own counts.
#define ZEUS_LARGER_FUNCTIONS                                                                                          \
    &::zeus::reimpl::kBuildingUpdateHighestId, &::zeus::reimpl::kHouseDecayTaxCoverage,                                \
    &::zeus::reimpl::kBuildingMain, &::zeus::reimpl::kBuildingStorageAmount, &::zeus::reimpl::kBuildingIsSanctuary,    \
    &::zeus::reimpl::kBuildingIsGrandAgora, &::zeus::reimpl::kBuildingIsCommonAgora,                                   \
    &::zeus::reimpl::kMapRoutingGetPathOnWater, &::zeus::reimpl::kMapRoutingGetPath,                                   \
    &::zeus::reimpl::kStorageRefusesGoods, &::zeus::reimpl::kCityStockAdd, &::zeus::reimpl::kCityStockRemove,          \
    &::zeus::reimpl::kStorageAddGoods, &::zeus::reimpl::kStorageRemoveGoods, &::zeus::reimpl::kWorkshopStartNextBatch, \
    &::zeus::reimpl::kWorkshopNeedsMaterial, &::zeus::reimpl::kStoragePickGoodToGet,                                   \
    &::zeus::reimpl::kStoragePickGoodToEmpty, &::zeus::reimpl::kAgoraGoodSetting, &::zeus::reimpl::kAgoraStallsStock,  \
    &::zeus::reimpl::kAgoraStallsCostSum, &::zeus::reimpl::kHouseConsumeGoods, &::zeus::reimpl::kHouseCheckTile,       \
    &::zeus::reimpl::kFigureCountType57, &::zeus::reimpl::kFigureWarningEncounter,                                     \
    &::zeus::reimpl::kTileNeighborsMarkBuilding83, &::zeus::reimpl::kStorageTakeFromPool,                              \
    &::zeus::reimpl::kStorageReturnToPool, &::zeus::reimpl::kBuildingFind3c3eByLink,                                   \
    &::zeus::reimpl::kFigureTakeCycleSlot, &::zeus::reimpl::kFigureRecordFlag, &::zeus::reimpl::kFigureLinkTarget,     \
    &::zeus::reimpl::kFigureIsTargetable, &::zeus::reimpl::kHeroIsPresent, &::zeus::reimpl::kFigureTakeScratchRecord,  \
    &::zeus::reimpl::kFinanceTaxEstimate, &::zeus::reimpl::kSideSoldierCountAdjust,                                    \
    &::zeus::reimpl::kFigureAssignCycleSlot, &::zeus::reimpl::kBuildingCheckLinkedFigure,                              \
    &::zeus::reimpl::kBuildingChainSum, &::zeus::reimpl::kBuildingChainNeedsWork,                                      \
    &::zeus::reimpl::kNeighbourHasFigureHere, &::zeus::reimpl::kFigureAtBuildingState78,                               \
    &::zeus::reimpl::kBuildingGoodsByKind, &::zeus::reimpl::kBuildingCanAccept, &::zeus::reimpl::kFigureCycleKind,     \
    &::zeus::reimpl::kHouseLevelGapA, &::zeus::reimpl::kHouseLevelGapB, &::zeus::reimpl::kHeroHall,                    \
    &::zeus::reimpl::kTrackTileListed, &::zeus::reimpl::kBuildingIsOrchardTree, &::zeus::reimpl::kOrchardYieldPercent, \
    &::zeus::reimpl::kOrchardTreeYield, &::zeus::reimpl::kBuildingFindForFigure, &::zeus::reimpl::kBuildingIsField,    \
    &::zeus::reimpl::kGoodsGodWaiting, &::zeus::reimpl::kHousesPopulationSum, &::zeus::reimpl::kOrchardsAgeTick,       \
    &::zeus::reimpl::kOrchardAgeDecrement, &::zeus::reimpl::kOrchardsSeasonReset,                                      \
    &::zeus::reimpl::kOrchardHarvestReset, &::zeus::reimpl::kCityUnrestLevel, &::zeus::reimpl::kBuildingIsType2c2d85,  \
    &::zeus::reimpl::kBuildingIsType2936, &::zeus::reimpl::kBuildingIsTypeSet4f,                                       \
    &::zeus::reimpl::kBuildingIsLivedHouse, &::zeus::reimpl::kFigureRouteTileAhead,                                    \
    &::zeus::reimpl::kFigureKindPercent, &::zeus::reimpl::kFigureFindTargetNear, &::zeus::reimpl::kFigureFindTargetAt, \
    &::zeus::reimpl::kFigureFaceTargetTick, &::zeus::reimpl::kFigureNextRouteDirection,                                \
    &::zeus::reimpl::kFormationNearestBuilding, &::zeus::reimpl::kFigureNearestOf8Points,                              \
    &::zeus::reimpl::kFigureNearestType35, &::zeus::reimpl::kFigureNearestReachable28,                                 \
    &::zeus::reimpl::kFigureFindFreeWaterTile, &::zeus::reimpl::kRoamAdjacentRoads,                                    \
    &::zeus::reimpl::kUndoReduceTimeAvailable, &::zeus::reimpl::kFindBestTile, &::zeus::reimpl::kRingBestTile,         \
    &::zeus::reimpl::kHousesTake, &::zeus::reimpl::kBuildingWorkerBonus, &::zeus::reimpl::kBuildingMark16,             \
    &::zeus::reimpl::kBuildingWorkersFull, &::zeus::reimpl::kBuildingWalkerValid, &::zeus::reimpl::kAgoraRestockFlags, \
    &::zeus::reimpl::kAgoraStockFlags, &::zeus::reimpl::kBuildingProgressPercent, &::zeus::reimpl::kOrchardSeasonFlag, \
    &::zeus::reimpl::kStorageFindReceiver, &::zeus::reimpl::kHouseServiceDecay,                                        \
    &::zeus::reimpl::kHouseWaterFlagsReset, &::zeus::reimpl::kBuildingDesirabilityUpdate,                              \
    &::zeus::reimpl::kHouseListFill, &::zeus::reimpl::kBuildingTimerTick, &::zeus::reimpl::kGranaryStocksCalculate,    \
    &::zeus::reimpl::kBuildingUnlinkFigure, &::zeus::reimpl::kYearResetCounters, &::zeus::reimpl::kCityCoverageStatsA, \
    &::zeus::reimpl::kCityCoverageStatsB, &::zeus::reimpl::kFormationLegionTotals,                                     \
    &::zeus::reimpl::kLegionDamageDecrease, &::zeus::reimpl::kFormationUpdateDirections,                               \
    &::zeus::reimpl::kFigureUnlinkTarget, &::zeus::reimpl::kCircuitWalk, &::zeus::reimpl::kCircuitCheck,               \
    &::zeus::reimpl::kHouseTaxMonth, &::zeus::reimpl::kTradeIncomeEstimate, &::zeus::reimpl::kCityIncomeEstimate,      \
    &::zeus::reimpl::kHousesMoodChange, &::zeus::reimpl::kHousesRoomRefresh, &::zeus::reimpl::kHousesCulturePoints,    \
    &::zeus::reimpl::kStoragesAccessTotals, &::zeus::reimpl::kHarvestMarkFarms,                                        \
    &::zeus::reimpl::kBuildingDbCounterStep, &::zeus::reimpl::kBuilding50TileSpan,                                     \
    &::zeus::reimpl::kBuilding50RoadRefresh, &::zeus::reimpl::kBuilding50RoadFlag,                                     \
    &::zeus::reimpl::kFoodTotalsRefresh, &::zeus::reimpl::kApolloCanFightMonster, &::zeus::reimpl::kAssistantImage,    \
    &::zeus::reimpl::kAssistantVendorOf, &::zeus::reimpl::kBuildingAddInputGoods,                                      \
    &::zeus::reimpl::kBuildingGoodsTotal, &::zeus::reimpl::kCaravanRecheckStorage, &::zeus::reimpl::kCartCheckArrival, \
    &::zeus::reimpl::kClosestBurningRuin, &::zeus::reimpl::kClosestHouseWithRoom,                                      \
    &::zeus::reimpl::kClosestIdleSuperintendent, &::zeus::reimpl::kCrossCountryAdvanceX,                               \
    &::zeus::reimpl::kCrossCountryAdvanceY, &::zeus::reimpl::kCrossCountryDelta,                                       \
    &::zeus::reimpl::kCurrentHealthyAtPost, &::zeus::reimpl::kDeliveryMarkBuilding, &::zeus::reimpl::kDonkeyCaravanOf, \
    &::zeus::reimpl::kDonkeyLoadLevel, &::zeus::reimpl::kFigureAdvanceTick, &::zeus::reimpl::kFigureAttackableAt,      \
    &::zeus::reimpl::kFigureBusyOrFlag10, &::zeus::reimpl::kFigureCorpseCountdown,                                     \
    &::zeus::reimpl::kFigureInActiveFormation, &::zeus::reimpl::kFigureIsPoseidon,                                     \
    &::zeus::reimpl::kFigureMarketDistribute, &::zeus::reimpl::kFigureMayAttackMythic,                                 \
    &::zeus::reimpl::kFigureServiceCover4e, &::zeus::reimpl::kFigureServiceCover6c,                                    \
    &::zeus::reimpl::kFigureServiceCover6d, &::zeus::reimpl::kFigureServiceCover6f,                                    \
    &::zeus::reimpl::kFigureServiceCover71, &::zeus::reimpl::kFigureServiceCover77,                                    \
    &::zeus::reimpl::kFigureServiceCover78, &::zeus::reimpl::kFigureServiceReduceF4,                                   \
    &::zeus::reimpl::kFigureServiceReduceRisks, &::zeus::reimpl::kFigureTileHeightUpdate,                              \
    &::zeus::reimpl::kFindKind3bNear, &::zeus::reimpl::kFireFigureAction, &::zeus::reimpl::kFormationResetAction,      \
    &::zeus::reimpl::kGodHostileInPerson, &::zeus::reimpl::kGrowerAddHarvest, &::zeus::reimpl::kGrowerFinishWork,      \
    &::zeus::reimpl::kGrowerReturnHome, &::zeus::reimpl::kGrowerUnload, &::zeus::reimpl::kHerderDepositGoods,          \
    &::zeus::reimpl::kHerderReachedAnimal, &::zeus::reimpl::kHorseImageDirection, &::zeus::reimpl::kHorseTileIsExit,   \
    &::zeus::reimpl::kHouseImageGroup, &::zeus::reimpl::kMissileTargetByPriority, &::zeus::reimpl::kMissileTargetHere, \
    &::zeus::reimpl::kNextOwnedOfKind, &::zeus::reimpl::kPriestFindAnimal, &::zeus::reimpl::kPriestFindStorage,        \
    &::zeus::reimpl::kSentryPickPatrol, &::zeus::reimpl::kShipRecheckStorage, &::zeus::reimpl::kSoldierNearestEnemy,   \
    &::zeus::reimpl::kStoremanFacing, &::zeus::reimpl::kTowerSentryPickTarget, &::zeus::reimpl::kTraderBuyOneLoad,     \
    &::zeus::reimpl::kTraderCanBuyFrom, &::zeus::reimpl::kTraderCanSellInto, &::zeus::reimpl::kTraderCanSellTo,        \
    &::zeus::reimpl::kTraderQuotaReached, &::zeus::reimpl::kTraderRecordBought, &::zeus::reimpl::kTraderRecordSold,    \
    &::zeus::reimpl::kTraderSellOneLoad, &::zeus::reimpl::kVendorCarriesAnything, &::zeus::reimpl::kVendorGoToStorage, \
    &::zeus::reimpl::kVendorLoadsFromCounters, &::zeus::reimpl::kVendorLoadsFromGranary,                               \
    &::zeus::reimpl::kVendorLoadsFromStorage, &::zeus::reimpl::kVendorReleaseCarrier,                                  \
    &::zeus::reimpl::kFigureChainLeader, &::zeus::reimpl::kFigureRingTarget, &::zeus::reimpl::kFigureCountType,        \
    &::zeus::reimpl::kFigureCountThree, &::zeus::reimpl::kMilitaryTotals, &::zeus::reimpl::kModelStageIndex,           \
    &::zeus::reimpl::kModelIsTopPart, &::zeus::reimpl::kModelWorkersCap, &::zeus::reimpl::kModelLayerShownA,           \
    &::zeus::reimpl::kModelLayerShownB, &::zeus::reimpl::kGotoTargetCtor, &::zeus::reimpl::kBldSlotTile,               \
    &::zeus::reimpl::kHarvestMonthsRefresh, &::zeus::reimpl::kPopulationRequestYearly,                                 \
    &::zeus::reimpl::kPopulationMoodChange, &::zeus::reimpl::kBuildingGoodsBelow,                                      \
    &::zeus::reimpl::kBuildingGoodsTotal5, &::zeus::reimpl::kBuildingClass3Level,                                      \
    &::zeus::reimpl::kMarketMissingFoods, &::zeus::reimpl::kMarketMissingGoods,                                        \
    &::zeus::reimpl::kMarketMissingArmament, &::zeus::reimpl::kMarketArmamentSource,                                   \
    &::zeus::reimpl::kMonumentGoodsFlag, &::zeus::reimpl::kCommonAgoraTargetCtor,                                      \
    &::zeus::reimpl::kGrandAgoraTargetCtor, &::zeus::reimpl::kAdventureMonumentSlot,                                   \
    &::zeus::reimpl::kFigureChainLeaderOf, &::zeus::reimpl::kSoldierNextHouse,                                         \
    &::zeus::reimpl::kFigureStartAttackBuilding, &::zeus::reimpl::kMonsterReleaseFighters,                             \
    &::zeus::reimpl::kResourceTileFindNearest, &::zeus::reimpl::kResourceTileFindNearestIn,                            \
    &::zeus::reimpl::kResourceTileExists, &::zeus::reimpl::kDesirabilityUpdateTerrain,                                 \
    &::zeus::reimpl::kFloodReach13d, &::zeus::reimpl::kNearestRingTile,                                                \
    &::zeus::reimpl::kObjectiveMonumentsLocate, &::zeus::reimpl::kArmiesRecount,                                       \
    &::zeus::reimpl::kLaborAvailableRecalc, &::zeus::reimpl::kArmyMoraleLossOnDeath,                                   \
    &::zeus::reimpl::kMonsterStatsLoad,                                                                                \
    &::zeus::reimpl::kFigureRouteRemove, &::zeus::reimpl::kFigureRouteNextDirection,                                   \
    &::zeus::reimpl::kCrossCountryMove, &::zeus::reimpl::kFigurePlaceAt, &::zeus::reimpl::kTileHeadsDropDead,          \
    &::zeus::reimpl::kFigureDestNearTile, &::zeus::reimpl::kFigureDropTargetLinks,                                     \
    &::zeus::reimpl::kFigureAttackNearTarget, &::zeus::reimpl::kMonsterNearestFigure,                                  \
    &::zeus::reimpl::kMonsterNearestTile, &::zeus::reimpl::kHeroNearestGod,                                            \
    &::zeus::reimpl::kHeroNearestMonsterExcept, &::zeus::reimpl::kHeroNearestMonsterOf,                                \
    &::zeus::reimpl::kHeroFindOtherTarget, &::zeus::reimpl::kHeroTargetKinds5And1,                                     \
    &::zeus::reimpl::kPriestChooseErrand, &::zeus::reimpl::kPriestAltarReserve, &::zeus::reimpl::kPriestAltarWait,     \
    &::zeus::reimpl::kPriestAltarRelease, &::zeus::reimpl::kBuildingAltarPart,                                         \
    &::zeus::reimpl::kCarrierGoNextBuilding, &::zeus::reimpl::kCarrierGoFirstBuilding,                                 \
    &::zeus::reimpl::kFigureTurnBackIfFlag, &::zeus::reimpl::kSuperintendentSeekFire,                                  \
    &::zeus::reimpl::kSuperintendentSeekIntruder, &::zeus::reimpl::kVendorGoHome,                                      \
    &::zeus::reimpl::kVendorHomeOrDone, &::zeus::reimpl::kVendorHomeOrDoneB, &::zeus::reimpl::kFindFreeKind33,         \
    &::zeus::reimpl::kWalkerAcceptsBuilding, &::zeus::reimpl::kHunterGoOwnedAnimal,                                    \
    &::zeus::reimpl::kHunterGoReadyAnimal, &::zeus::reimpl::kFigureGoHomeWithAction,                                   \
    &::zeus::reimpl::kCompaniesTimersUpdate, &::zeus::reimpl::kGodTurnSoldiersBack,                                    \
    &::zeus::reimpl::kFigureNibbleAdd,                                                                                 \
    &::zeus::reimpl::kEnemyRouteGridUpdate,                                                                            \
    &::zeus::reimpl::kGodDeliverPendingGoods,                                                                          \
    &::zeus::reimpl::kMonumentsTick, &::zeus::reimpl::kMonumentPartIs5Or6d, &::zeus::reimpl::kSanctuaryEntrancePart,   \
    &::zeus::reimpl::kSanctuaryAltarRoadTile, &::zeus::reimpl::kCitySoldiersCount,                                     \
    &::zeus::reimpl::kIndustryDayCount, &::zeus::reimpl::kFarmOnFertileGround,                                         \
    &::zeus::reimpl::kBuildingOnFertileGround, &::zeus::reimpl::kIncomingGoodsCount,                                   \
    &::zeus::reimpl::kStorageFindGoodToSend, &::zeus::reimpl::kGoodsReceiverExists,                                    \
    &::zeus::reimpl::kWorkshopReceiverExists, &::zeus::reimpl::kStorageCanSendGood,                                    \
    &::zeus::reimpl::kMarketFindSupply, &::zeus::reimpl::kAgoraMainOf,                                                 \
    &::zeus::reimpl::kRouteMaskUpdate,                                                                                 \
    &::zeus::reimpl::kImmigrantCartCreate,                                                                             \
    &::zeus::reimpl::kImmigrantFamilyCreate,                                                                           \
    &::zeus::reimpl::kHousesSendImmigrants,                                                                            \
    &::zeus::reimpl::kHomelessCreate,                                                                                  \
    &::zeus::reimpl::kHousesEvictOvercrowded,                                                                          \
    &::zeus::reimpl::kHousesSpawnRandomWalkers,                                                                        \
    &::zeus::reimpl::kVendorTakeFoodSlot,                                                                              \
    &::zeus::reimpl::kVendorTakeGoodsSlot,                                                                             \
    &::zeus::reimpl::kVendorTakeArmamentSlot,                                                                          \
    &::zeus::reimpl::kVendorCreateArmsCarriers,                                                                        \
    &::zeus::reimpl::kVendorTakeArms,                                                                                  \
    &::zeus::reimpl::kVendorCreateGoodsCarriers,                                                                       \
    &::zeus::reimpl::kVendorCreateArmamentCarriers,                                                                    \
    &::zeus::reimpl::kVendorCreateFoodCarriers,                                                                        \
    &::zeus::reimpl::kVendorTakeFood,                                                                                  \
    &::zeus::reimpl::kVendorTakeGoods,                                                                                 \
    &::zeus::reimpl::kVendorTakeArmament,                                                                              \
    &::zeus::reimpl::kBibliothekeSendScholar,                                                                          \
    &::zeus::reimpl::kObservatorySendAstronomer,                                                                       \
    &::zeus::reimpl::kUniversitySendTrainees,                                                                          \
    &::zeus::reimpl::kLaboratorySendInventor,                                                                          \
    &::zeus::reimpl::kInventorsWorkshopSendTrainee,                                                                    \
    &::zeus::reimpl::kMuseumSendCurator,                                                                               \
    &::zeus::reimpl::kCorralSendCart,                                                                                  \
    &::zeus::reimpl::kChariotFactorySendBuyer,                                                                         \
    &::zeus::reimpl::kFormationHerdSpawn,                                                                              \
    &::zeus::reimpl::kFormationUpdateAll,                                                                              \
    &::zeus::reimpl::kHerdAnimalsBreedAndCull,                                                                         \
    &::zeus::reimpl::kSanctuarySpawnPriest,                                                                            \
    &::zeus::reimpl::kPriestCollectOffering,                                                                           \
    &::zeus::reimpl::kFigureLaunchMissile,                                                                             \
    &::zeus::reimpl::kCartTrainCreate,                                                                                 \
    &::zeus::reimpl::kEffectShootAtBuilding,                                                                           \
    &::zeus::reimpl::kCompanyCreateForBuilding, &::zeus::reimpl::kCompanyRemove,

// They read or write a table that moves, but no number of theirs passes the game's own count: the companies' table,
// which gets no more records, or record 0 of the figures. Each takes the table's place where it uses it, and was
// compared in the running game with the tables moved and their old places unreadable.
#define ZEUS_LARGER_SAME_COUNTS                                                                                        \
    &::zeus::reimpl::kArmiesMoraleDay, &::zeus::reimpl::kLegionMaxFiguresSet, &::zeus::reimpl::kCompanyEventCity,      \
    &::zeus::reimpl::kCanLaunchMissile, &::zeus::reimpl::kArmyMoraleAdd,

// They name no moved table, and neither does the original's code: what they read and write lies in tables that stay
// (an index that is not checked goes through core/hook/site.h AtFixed) or where a pointer their caller hands them
// leads. Some call functions that do reach a moved table: the game's own, whose code the move changed, or a
// registration of the first group.
#define ZEUS_LARGER_APART                                                                                              \
    &::zeus::reimpl::kRandomGenerateNext,                                                                              \
    &::zeus::reimpl::kCalcGeneralDirection, &::zeus::reimpl::kCalcMissileShooterDirection,                             \
    &::zeus::reimpl::kCalcMissileDirection, &::zeus::reimpl::kDesirabilityAddRect, &::zeus::reimpl::kFigureTrailMark,  \
    &::zeus::reimpl::kBuildingPairRoadAccessTile, &::zeus::reimpl::kBuildingPairHasRoadAccess,                         \
    &::zeus::reimpl::kHouseResetDayCounters, &::zeus::reimpl::kCityResetPairIfValid,                                   \
    &::zeus::reimpl::kDayResetScratch, &::zeus::reimpl::kCityWarningCheckFood,                                         \
    &::zeus::reimpl::kCityWarningCheckUnrest, &::zeus::reimpl::kCityWarningCheckHygiene,                               \
    &::zeus::reimpl::kCityWarningCheckPopularity, &::zeus::reimpl::kCityCanImportGoods,                                \
    &::zeus::reimpl::kFinancePayImport, &::zeus::reimpl::kPopulationAddHomeless, &::zeus::reimpl::kAmbientCountsShift, \
    &::zeus::reimpl::kTileNeighborsHaveFlags, &::zeus::reimpl::kTileNeighborsMatchFlags,                               \
    &::zeus::reimpl::kTileNeighborsCount, &::zeus::reimpl::kFootprintTileWithFlaggedNeighbors,                         \
    &::zeus::reimpl::kMapPointInside, &::zeus::reimpl::kDesirabilityClass, &::zeus::reimpl::kCityFindByKey,            \
    &::zeus::reimpl::kFinanceYearEstimate, &::zeus::reimpl::kFinanceTotals, &::zeus::reimpl::kFinanceCapAt7,           \
    &::zeus::reimpl::kRatingLowest, &::zeus::reimpl::kRatingCountBelow, &::zeus::reimpl::kRatingUpdate,                \
    &::zeus::reimpl::kCountersBumpPair, &::zeus::reimpl::kConst25, &::zeus::reimpl::kPercent25OfPopulation,            \
    &::zeus::reimpl::kTypeIs33, &::zeus::reimpl::kTypeIs33Or3b, &::zeus::reimpl::kImageGroupRemap,                     \
    &::zeus::reimpl::kModeValue56f0d0, &::zeus::reimpl::kMapPointInsideMargin, &::zeus::reimpl::kTerrainHeightStep,    \
    &::zeus::reimpl::kImageForKindA, &::zeus::reimpl::kImageForKindB, &::zeus::reimpl::kFootprintTilesClear,           \
    &::zeus::reimpl::kForeignCityCheck, &::zeus::reimpl::kPopulationAddNoting, &::zeus::reimpl::kPopulationRemoveCall, \
    &::zeus::reimpl::kPopulationRemove, &::zeus::reimpl::kTerrainAllows, &::zeus::reimpl::kTypeCategory,               \
    &::zeus::reimpl::kRouteFloodReachesA, &::zeus::reimpl::kRouteFloodCall, &::zeus::reimpl::kRouteFloodReachesB,      \
    &::zeus::reimpl::kRouteFloodReachesC, &::zeus::reimpl::kTileTwoBitField, &::zeus::reimpl::kClearTwoCnt,            \
    &::zeus::reimpl::kMovementClassInSet, &::zeus::reimpl::kCartImageGroup, &::zeus::reimpl::kHouseImageGroupLevel,    \
    &::zeus::reimpl::kRouteReachRoad, &::zeus::reimpl::kRouteReachMask11c, &::zeus::reimpl::kRouteReachMask15c,        \
    &::zeus::reimpl::kRouteReachMask200, &::zeus::reimpl::kRouteReachMask13c, &::zeus::reimpl::kRouteReachMask12c,     \
    &::zeus::reimpl::kRouteReachMask19c, &::zeus::reimpl::kRouteReachMask10c, &::zeus::reimpl::kRouteReachWalls,       \
    &::zeus::reimpl::kEventKindFlagA, &::zeus::reimpl::kEventKindFlagB, &::zeus::reimpl::kEventKindHasCity,            \
    &::zeus::reimpl::kEventRequestOpen, &::zeus::reimpl::kEventIsOtherLive, &::zeus::reimpl::kEventByNumber,           \
    &::zeus::reimpl::kEventPassesFilter, &::zeus::reimpl::kEventCity, &::zeus::reimpl::kEventDueThisMonth,             \
    &::zeus::reimpl::kEventNotYetDue, &::zeus::reimpl::kEventUnderWay, &::zeus::reimpl::kEventMonthsLeft,              \
    &::zeus::reimpl::kEventOfMessage, &::zeus::reimpl::kEventHasProgress, &::zeus::reimpl::kEventIsHelpRequest,        \
    &::zeus::reimpl::kEventAmount, &::zeus::reimpl::kCityGoodsFlag, &::zeus::reimpl::kCityRecordOpen,                  \
    &::zeus::reimpl::kCityRecordIsActive, &::zeus::reimpl::kCityRecordVisible, &::zeus::reimpl::kCityVisibleOrActive,  \
    &::zeus::reimpl::kCityStrength, &::zeus::reimpl::kCityStrengthThreeFifths, &::zeus::reimpl::kCityThreeSum,         \
    &::zeus::reimpl::kCityListBcHas, &::zeus::reimpl::kCityListC4Has, &::zeus::reimpl::kMapCityListA8Has,              \
    &::zeus::reimpl::kMapCityListBcHas, &::zeus::reimpl::kMapCityListC4Has, &::zeus::reimpl::kMapObjectCity,           \
    &::zeus::reimpl::kGoalEventStateIs10, &::zeus::reimpl::kGoalCityStateIs2, &::zeus::reimpl::kRouteTravelTime,       \
    &::zeus::reimpl::kAdventureGodAt, &::zeus::reimpl::kAdventureMonsterAt, &::zeus::reimpl::kAdventureHeroAt,         \
    &::zeus::reimpl::kGodHostileMonster, &::zeus::reimpl::kGodFriendlyMonster, &::zeus::reimpl::kMonsterHero,          \
    &::zeus::reimpl::kAdventureGodSlot, &::zeus::reimpl::kAdventureMonsterSlot, &::zeus::reimpl::kAdventureHeroSlot,   \
    &::zeus::reimpl::kAdventureMonsterFriendly, &::zeus::reimpl::kAdventureSlotSide,                                   \
    &::zeus::reimpl::kHeroCanBuildHall, &::zeus::reimpl::kBuildMenuHasItem, &::zeus::reimpl::kEnemiesPresent,          \
    &::zeus::reimpl::kBuildingTypeGod, &::zeus::reimpl::kMonsterWalksOnLand, &::zeus::reimpl::kGodCanBuildSanctuary,   \
    &::zeus::reimpl::kClassCostEstimate, &::zeus::reimpl::kMonthStatsRollover, &::zeus::reimpl::kRatingOverallUpdate,  \
    &::zeus::reimpl::kGodsFourSanctuaries, &::zeus::reimpl::kBuilding85CostShare, &::zeus::reimpl::kYearCycleCheck,    \
    &::zeus::reimpl::kCityRatioBelowHalf, &::zeus::reimpl::kTierMonthlyIncome, &::zeus::reimpl::kTierPopularityAdjust, \
    &::zeus::reimpl::kEventIsType1Or1e, &::zeus::reimpl::kEventType1Active, &::zeus::reimpl::kEventField2e,            \
    &::zeus::reimpl::kEventType4Active, &::zeus::reimpl::kGodBaseValue, &::zeus::reimpl::kGodValueByFlag,              \
    &::zeus::reimpl::kMonsterKindFlag, &::zeus::reimpl::kBestOf5Hundreds, &::zeus::reimpl::kFloodReach17d,             \
    &::zeus::reimpl::kFloodFirstListed, &::zeus::reimpl::kFloodFindLast, &::zeus::reimpl::kFloodFindFirst,             \
    &::zeus::reimpl::kFloodAll, &::zeus::reimpl::kRegionLabel, &::zeus::reimpl::kRoadAccess4,                          \
    &::zeus::reimpl::kRoadAccessTwo, &::zeus::reimpl::kPopulationYearAverage, &::zeus::reimpl::kPopulationLeave,       \
    &::zeus::reimpl::kValueTier, &::zeus::reimpl::kList5Has, &::zeus::reimpl::kCitiesYearClear,                        \
    &::zeus::reimpl::kCityAddFavor, &::zeus::reimpl::kCityFavorDrift, &::zeus::reimpl::kCityValueSub,                  \
    &::zeus::reimpl::kCityValueMove, &::zeus::reimpl::kQueuedRecordsAdd, &::zeus::reimpl::kRouteFind,                  \
    &::zeus::reimpl::kEventNextKind4, &::zeus::reimpl::kInvasionEventNext, &::zeus::reimpl::kFigureScratchClear,       \
    &::zeus::reimpl::kTerrainImageContextGet, &::zeus::reimpl::kQueuedRecordInit, &::zeus::reimpl::kEventClearFields,  \
    &::zeus::reimpl::kCityRelation, &::zeus::reimpl::kNodePoolAlloc, &::zeus::reimpl::kTextUpper,                      \
    &::zeus::reimpl::kTradeFlagsPct, &::zeus::reimpl::kSlotRecordCopy, &::zeus::reimpl::kModelLayoutTable,             \
    &::zeus::reimpl::kModelTable5e4, &::zeus::reimpl::kBuildingPartCount, &::zeus::reimpl::kModelTableCcc,             \
    &::zeus::reimpl::kBuildingTypeFarmlike, &::zeus::reimpl::kGodSanctuaryType, &::zeus::reimpl::kIncomeRatioFull,     \
    &::zeus::reimpl::kIncomeRatioPeople, &::zeus::reimpl::kIncomeRatiosRefresh, &::zeus::reimpl::kRoadRegionsRebuild,  \
    &::zeus::reimpl::kCitiesFavorDrift, &::zeus::reimpl::kTierCityFavor, &::zeus::reimpl::kCityCoverageRefresh,        \
    &::zeus::reimpl::kEventSetDefaults, &::zeus::reimpl::kEventNextRequest, &::zeus::reimpl::kEventTravelMonths,       \
    &::zeus::reimpl::kEventMonthsToWarn, &::zeus::reimpl::kEventCityAttitude,                                          \
    &::zeus::reimpl::kEventCityAttitudeClass, &::zeus::reimpl::kEventFillMessage, &::zeus::reimpl::kEventMessageTitle, \
    &::zeus::reimpl::kEventMessageFirst, &::zeus::reimpl::kMonumentKindHasVariant,                                     \
    &::zeus::reimpl::kTileNeighborsGrowthAtMost, &::zeus::reimpl::kBuildingTypeIsAgora,                                \
    &::zeus::reimpl::kNbrSameHeight, &::zeus::reimpl::kEnemyRouteFlood, &::zeus::reimpl::kEnemyRouteFloodCall,         \
    &::zeus::reimpl::kEnemyRouteGridRebuild, &::zeus::reimpl::kEnemyRouteGridRebuildJump,                              \
    &::zeus::reimpl::kEventMessageFill, &::zeus::reimpl::kResourceTradeStateDrop,                                      \
    &::zeus::reimpl::kFootprintHasTerrain, &::zeus::reimpl::kFootprintIsFertile,                                       \
    &::zeus::reimpl::kStoragesRoomForGood,                                                                             \
    &::zeus::reimpl::kRouteMaskRebuild,

// The matched functions (matched/), in the builds that have them (replaced_list.h).
#if defined(ZEUS_MATCHED)
#define ZEUS_LARGER_FUNCTIONS_MATCHED                                                                                  \
    &::zeus::reimpl::kBuildingCheckFigure, &::zeus::reimpl::kFigureCountOfBuilding,                                    \
    &::zeus::reimpl::kFormationFirstLiving, &::zeus::reimpl::kWorkshopProgressFull,
#define ZEUS_LARGER_APART_MATCHED                                                                                      \
    &::zeus::reimpl::kCountNonzeroPair, &::zeus::reimpl::kCopyClrEf81,                                                 \
    &::zeus::reimpl::kSlotPickUsed, &::zeus::reimpl::kTileSlopeExt,                                                    \
    &::zeus::reimpl::kPayWages, &::zeus::reimpl::kYearWagesRoll, &::zeus::reimpl::kYearRollPair,                       \
    &::zeus::reimpl::kYearRollE4, &::zeus::reimpl::kYearRollB1a8, &::zeus::reimpl::kYearRollAef4,                      \
    &::zeus::reimpl::kYearTotals, &::zeus::reimpl::kPopRecordMonth, &::zeus::reimpl::kGovernMonths,                    \
    &::zeus::reimpl::kTickCycles, &::zeus::reimpl::kRingFreeTile, &::zeus::reimpl::kSpaceLayers,                       \
    &::zeus::reimpl::kYearRollBlock, &::zeus::reimpl::kTileNbInvert, &::zeus::reimpl::kTileNbNormalize,                \
    &::zeus::reimpl::kMsgDelaysDec, &::zeus::reimpl::kFigTrailDecay,
#else
#define ZEUS_LARGER_FUNCTIONS_MATCHED
#define ZEUS_LARGER_APART_MATCHED
#endif

// What core/reimpl gets.
#define ZEUS_LARGER_LIST                                                                                               \
    ZEUS_LARGER_FUNCTIONS ZEUS_LARGER_SAME_COUNTS ZEUS_LARGER_APART ZEUS_LARGER_FUNCTIONS_MATCHED                       \
    ZEUS_LARGER_APART_MATCHED

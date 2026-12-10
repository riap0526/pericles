// The helpers of the trade caravan and the trade ship of Zeus.exe 2.1.4.0 (the figures of kinds 19 and 20), our own
// implementation (core/reimpl): whether a foreign city imports a good, whether a storage building takes or gives a
// good to the trader, buying and selling one load, paying for an import, the trader's record, and the check of the
// storage building a caravan or a ship goes to. Without the environment variables core/reimpl reads, none of this
// runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/day_slot_helpers.h"

namespace zeus::reimpl {

// The fields of a figure record these functions read (from kFigureRecords; kFigureRecBuilding5e in agora_vendor.h is
// the storage building the trader goes to).
constexpr DWORD kFigureRecType = 0x0a;    // byte: 0x13 for the caravan
constexpr DWORD kFigureRecCity = 0x6e;    // byte: the foreign city the trader comes from
constexpr DWORD kFigureRecBought = 0x6f;  // byte, unsigned: the loads bought
constexpr DWORD kFigureRecSold = 0x74;    // word, signed: the loads sold
constexpr DWORD kFigureRecTrader = 0x7f;  // byte: the trader record

// The fields of a building record these functions read (besides those in building_queries.h, storage_goods.h,
// day_slot_helpers.h and building_day.h).
constexpr DWORD kBuildingWord20 = 0x20;      // word, signed: above 0 for a storage building a trader goes to
constexpr DWORD kBuildingRoadX = 0x26;       // word, signed: a road tile next to the building
constexpr DWORD kBuildingRoadY = 0x28;       // word, signed
constexpr DWORD kBuildingHasRoad = 0x44;     // byte: 1 when that road tile is set
constexpr DWORD kBuildingFacing = 0xac;      // byte: which side a dock faces (0 .. 3)

// The fields of a storage record (kStorages, kStorageSize in building_day.h) besides those in storage_goods.h.
constexpr DWORD kStorageEmptyAll = 0x09;    // byte: the record trades nothing with a caravan while it is not 0
constexpr DWORD kStorageImportGood = 0x2e;  // byte: the good a trader sells next (1 .. 22)
constexpr DWORD kStorageImportGood2 = 0x2f; // byte: the second one
constexpr DWORD kStorageExportGood = 0x30;  // byte: the good a trader buys next

// The trader records: 100 of 0x58 bytes, a figure's record at its byte kFigureRecTrader.
constexpr DWORD kTraders = 0x8f9860;
constexpr DWORD kTraderSize = 0x58;
constexpr DWORD kTraderCount = 100;
constexpr DWORD kTraderBought = 0x00;      // dword: loads bought
constexpr DWORD kTraderSold = 0x04;        // dword: loads sold
constexpr DWORD kTraderBoughtGoods = 0x08; // byte per good
constexpr DWORD kTraderSoldGoods = 0x2c;   // byte per good
constexpr DWORD kTraderBoughtValue = 0x50; // dword
constexpr DWORD kTraderSoldValue = 0x54;   // dword
constexpr DWORD kTraderGoods = 0x24;       // the two byte arrays' length (up to the next field)

// The foreign cities: 22 of 0x23c bytes; a byte per good of each from +0x18, +0x3c, +0x60 and +0x84.
constexpr DWORD kEmpireCities = 0x8fbac0;
constexpr DWORD kEmpireCitySize = 0x23c;
constexpr DWORD kEmpireCityCount = 22;
constexpr DWORD kEmpireCityImports = 0x3c; // byte per good: not 0 when the city sells it to us
constexpr DWORD kEmpireCityQuota = 0x60;   // byte per good: how much a year
constexpr DWORD kEmpireCityTraded = 0x84;  // byte per good: how much so far

// The city's money and what trade adds to it this year (dwords, signed).
constexpr DWORD kTreasury = kCityPairGuard; // 0xfe6a64
constexpr DWORD kExportIncome = 0xfe96bc;
constexpr DWORD kImportExpense = 0xfe96c4;
// The price of each good: a dword per good from good 0.
constexpr DWORD kGoodsPrice = 0x65b9b0;
// The ship's own rotating good (in the saved game) and a dword that must be above 0 for a ship to check its dock.
constexpr DWORD kShipImportGood = 0xfeaeec;
constexpr DWORD kShipTradeOn = 0x782cec;
// Two arrays of 22 dwords (goods 1 .. 22) the check of the storage building fills: whether the trader's city buys
// the good from us and sells it to us (not in the saved game).
constexpr DWORD kExportable = 0x1607ddc;
constexpr DWORD kImportable = 0x1607d4c;
constexpr DWORD kTradeGoods = 22;

// 0x5b8e00 (building, figure, good, mode, unused): al = 0 when the trader may still trade the good at the storage
// building (the limit of its storage record is above what the trader bought, or with mode 7 sold, times a load),
// else 1 (also when the main building is not of type 0x3d or 0x3e). The rest of eax is a product the original leaves.
int __cdecl TraderQuotaReached(int building, int figure, int good, int mode, int unused);
// 0x5b8ee0 (figure, building, good, city): al = 1 when the building takes a load of the good from the trader.
int __cdecl TraderCanSellTo(int figure, int building, int good, int city);
// 0x5b9930 (city, good): 1 when the money is above -2000 and the city sells the good to us below its quota, else 0.
int __cdecl CityCanImportGoods(int city, int good);
// 0x5b9610 (figure, building, city): 1 when the trader can buy a load at the storage building, else 0.
int __cdecl TraderCanBuyFrom(int figure, int building, int city);
// 0x5b9810 (building, city): the good of the load bought (taken out, paid for), or 0.
int __cdecl TraderBuyOneLoad(int building, int city);
// 0x5b9990 (figure, building, city): 1 when the trader can sell a load into the storage building, else 0.
int __cdecl TraderCanSellInto(int figure, int building, int city);
// 0x5b9bd0 (building, city): the good of the load sold (put in, paid for), or 0.
int __cdecl TraderSellOneLoad(int building, int city);
// 0x5b9da0 (unused, good): the city pays the good's price for an import; eax is the price.
int __cdecl FinancePayImport(int unused, int good);
// 0x5b9e40, 0x5b9e90 (figure, good): the trader's record of a load sold or bought; eax is the record's offset.
int __cdecl TraderRecordSold(int figure, int good);
int __cdecl TraderRecordBought(int figure, int good);
// 0x5b8f90, 0x5ba3a0 (figure, unused, unused, city, unused): the storage building the caravan or ship goes to when
// it is still one to trade with (and the road tile in 0xf13944, 0xf13940), else 0.
int __cdecl CaravanRecheckStorage(int figure, int unused1, int unused2, int city, int unused3);
int __cdecl ShipRecheckStorage(int figure, int unused1, int unused2, int city, int unused3);

// Still the original's (called through its address).
extern const core::site::Site kCityCanExportSite; // 0x5b92e0 (city, good): 1 when the city buys the good from us

extern const core::reimpl::Replaced kTraderQuotaReached;
extern const core::reimpl::Replaced kTraderCanSellTo;
extern const core::reimpl::Replaced kCityCanImportGoods;
extern const core::reimpl::Replaced kTraderCanBuyFrom;
extern const core::reimpl::Replaced kTraderBuyOneLoad;
extern const core::reimpl::Replaced kTraderCanSellInto;
extern const core::reimpl::Replaced kTraderSellOneLoad;
extern const core::reimpl::Replaced kFinancePayImport;
extern const core::reimpl::Replaced kTraderRecordSold;
extern const core::reimpl::Replaced kTraderRecordBought;
extern const core::reimpl::Replaced kCaravanRecheckStorage;
extern const core::reimpl::Replaced kShipRecheckStorage;

} // namespace zeus::reimpl

// How the replaced functions that make figures of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) read and write the game's memory: one access of
// the original's width each, and the records counted from where their table is now. For implementation files only.
#pragma once

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl::records {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

// At an address that may lie in a table that moves (a record's, from the functions below), or in none.
inline u8 Byte(u32 address) { return *core::site::At<volatile u8>(address); }
inline u16 Word(u32 address) { return *core::site::At<volatile u16>(address); }
inline u32 Dword(u32 address) { return *core::site::At<volatile u32>(address); }
inline s32 SignedByte(u32 address) { return *core::site::At<volatile s8>(address); }
inline s32 SignedWord(u32 address) { return *core::site::At<volatile s16>(address); }
inline void SetByte(u32 address, u32 v) { *core::site::At<volatile u8>(address) = static_cast<u8>(v); }
inline void SetWord(u32 address, u32 v) { *core::site::At<volatile u16>(address) = static_cast<u16>(v); }
inline void SetDword(u32 address, u32 v) { *core::site::At<volatile u32>(address) = v; }

// At the address itself: a table that stays, indexed by a number nobody checks.
inline u8 FixedByte(u32 address) { return *core::site::AtFixed<volatile u8>(address); }
inline u16 FixedWord(u32 address) { return *core::site::AtFixed<volatile u16>(address); }
inline u32 FixedDword(u32 address) { return *core::site::AtFixed<volatile u32>(address); }
inline s32 FixedSignedWord(u32 address) { return *core::site::AtFixed<volatile s16>(address); }
inline void SetFixedByte(u32 address, u32 v) { *core::site::AtFixed<volatile u8>(address) = static_cast<u8>(v); }
inline void SetFixedWord(u32 address, u32 v) { *core::site::AtFixed<volatile u16>(address) = static_cast<u16>(v); }
inline void SetFixedDword(u32 address, u32 v) { *core::site::AtFixed<volatile u32>(address) = v; }

constexpr s32 S(u32 v) { return static_cast<s32>(v); }
constexpr u32 U(s32 v) { return static_cast<u32>(v); }

// eax after a move into al alone. The barrier: this compiler may otherwise make one zero-extending load of the two and
// lose the high bytes.
inline u32 WithLow(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

// The start of a record, whatever its number: the original does not check it.
inline u32 BuildingAt(s32 n) { return ::zeus::kBuildingTable.Start() + U(n) * ::zeus::kBuildingTable.size; }
inline u32 FigureAt(s32 n) { return ::zeus::kFigureTable.Start() + U(n) * ::zeus::kFigureTable.size; }
inline u32 CompanyAt(s32 n) { return ::zeus::kArmyTable.Start() + U(n) * ::zeus::kArmyTable.size; }

// Declared memory: a field of every record.
constexpr core::reimpl::Region BuildingField(DWORD offset, DWORD bytes)
{
    return {::zeus::kBuildingTable.address + offset, bytes, ::zeus::kBuildingTable.size, ::zeus::kBuildingTable.count};
}
constexpr core::reimpl::Region CompanyField(DWORD offset, DWORD bytes)
{
    return {::zeus::kArmyTable.address + offset, bytes, ::zeus::kArmyTable.size, ::zeus::kArmyTable.count};
}

} // namespace zeus::reimpl::records

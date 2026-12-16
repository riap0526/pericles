// What the offline tests of the small queries share (test_event_queries, test_adventure_queries): a copy of the game's
// address range (core::site::g_imageShift) whose callees are jumps to fakes; one call of ours against one of a second
// model on the same memory, which is read-only meanwhile (none of these functions writes anything: a store would
// end the test); the callees' calls, their arguments and order; the branch marks reached; the registrations.
//
// A model is the function written a second way, from what the disassembly means. A fake callee records the call and
// answers with the callee's own model. Where a registration compares only al, its fake puts junk in the rest of eax:
// a caller that looked at it would differ.
#pragma once

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>
#include <vector>

// The parts of the DLL core/reimpl links to that these tests do not use.
namespace core::output { // core/platform/exe_identity
void SetNoticeFromFirstFrame(const char *, unsigned) {}
} // namespace core::output
namespace core::diag::autorun { // the script's side of the parameter scan
void SetScanHooks(const ScanHooks &) {}
} // namespace core::diag::autorun
extern "C" const wchar_t *core_files_folder(void) // core/platform/files (only the real Attach uses it)
{
    return L".\\";
}

namespace query_test {

namespace ri = core::reimpl;
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;

inline int g_failed = 0;
inline void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The copy of the game's range: from the image's base to past everything these functions read.
constexpr DWORD kLow = 0x400000, kHigh = 0x1100000, kSize = kHigh - kLow;
inline u8 *g_memory = nullptr;

inline u8 *Mem(u32 address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08x, outside its copy of the game's range\n",
                    static_cast<unsigned>(address));
        std::exit(1);
    }
    return g_memory + (address - kLow);
}
template <typename T> T Rd(u32 address)
{
    T v;
    std::memcpy(&v, Mem(address), sizeof(T));
    return v;
}
template <typename T> void Wr(u32 address, T v)
{
    std::memcpy(Mem(address), &v, sizeof(T));
}
// A 32-bit value the compiler knows nothing about. Without it clang 23.1.3 may turn "the high bytes of a register, the
// low byte from a table it indexes" into one movzx and lose the high bytes (its x86 pass fixup-byte-word-insts).
inline u32 Opaque(u32 v)
{
    __asm__("" : "+r"(v));
    return v;
}
inline u32 AlIn(u32 eax, u32 al)
{
    return (eax & 0xffffff00u) | Opaque(al & 0xffu);
}
inline void *Self(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
inline u32 Where(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}

// this for a function that does not read it.
constexpr u32 kNoSelf = 0x00000bad;

struct Call {
    u32 who, self;
    int a, b;
    bool operator==(const Call &o) const
    {
        return who == o.who && self == o.self && a == o.a && b == o.b;
    }
};
inline std::vector<Call> g_calls;

struct Entry {
    const ri::Replaced *reg;
    int (*ours)(u32 self, int a, int b);
    int (*model)(u32 self, int a, int b);
    // As the disassembly gives them.
    const char *name;
    DWORD address;
    ri::Conv conv;
    int args;
    ri::Kind kind;
    u32 mask;
    int marks;
};
inline std::vector<std::vector<long>> g_marks;
inline bool g_marksOutOfRange = false;

inline void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}
inline void ReadOnly(bool on)
{
    DWORD old = 0;
    if (!VirtualProtect(g_memory, kSize, on ? PAGE_EXECUTE_READ : PAGE_EXECUTE_READWRITE, &old)) {
        std::printf("FAIL the copy's protection could not be changed\n");
        std::exit(1);
    }
}
inline void Begin(std::size_t functions)
{
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        std::exit(1);
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    g_marks.assign(functions, {});
}

// One call of ours and one of the model; want, when given, is the whole of the compared bits of eax as a literal.
inline bool Against(const std::vector<Entry> &all, std::size_t f, u32 self, int a, int b, const char *what,
                    const u32 *want = nullptr)
{
    const Entry &e = all[f];
    const std::size_t n = static_cast<std::size_t>(e.reg->branches.count);
    g_calls.clear();
    u32 got;
    {
        ri::BranchProbe probe(static_cast<int>(n));
        got = static_cast<u32>(e.ours(self, a, b));
        g_marks[f].resize(n, 0);
        for (std::size_t k = 0; k < n; ++k) {
            g_marks[f][k] += probe.Count(static_cast<int>(k));
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    g_calls.clear();
    const u32 model = static_cast<u32>(e.model(self, a, b));
    const bool sameCalls = calls == g_calls;
    const u32 mask = e.reg->compare.mask;
    const bool ok = ((got ^ model) & mask) == 0 && sameCalls && (!want || ((got ^ *want) & mask) == 0);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line, "%s: %s(this 0x%x, %d, %d) = 0x%08x (model 0x%08x%s); calls %s",
                      what ? what : "random", e.name, static_cast<unsigned>(self), a, b, static_cast<unsigned>(got),
                      static_cast<unsigned>(model), want && ((got ^ *want) & mask) ? ", not the expected literal" : "",
                      sameCalls ? "as the model's" : "not the model's");
        Check(ok, line);
    }
    return ok;
}

inline std::mt19937 g_rng(0x14e7u);
inline int Rnd(int lo, int hi)
{
    return static_cast<int>(lo + static_cast<int>(g_rng() % static_cast<u32>(hi - lo + 1)));
}
inline int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}
inline bool OneIn(int n)
{
    return Rnd(1, n) == 1;
}
inline void Fill(u32 address, u32 size) // random bytes, many of them small
{
    u8 *p = Mem(address);
    for (u32 i = 0; i < size; ++i) {
        p[i] = static_cast<u8>(OneIn(3) ? Rnd(0, 255) : 0);
    }
}

struct Literal {
    DWORD address;
    u8 first[8];
    std::vector<DWORD> calls; // in the order of their addresses
    std::vector<std::pair<DWORD, DWORD>> writes; // address, size
};
inline bool AsLiteral(const ri::Replaced &r, const std::vector<Literal> &literals)
{
    for (const Literal &l : literals) {
        if (l.address != r.address) {
            continue;
        }
        std::vector<DWORD> calls;
        for (int k = 0; k < r.calls.count; ++k) {
            const ri::Callee &c = r.calls.list[k];
            calls.push_back(c.kind == ri::CalleeKind::kOurs ? c.replaced->address : c.site->address);
        }
        std::sort(calls.begin(), calls.end());
        bool ok = std::memcmp(r.expect, l.first, 8) == 0 && calls == l.calls &&
                  static_cast<std::size_t>(r.impl.writeCount) == l.writes.size();
        for (std::size_t k = 0; ok && k < l.writes.size(); ++k) {
            const ri::Region &w = r.impl.writes[k];
            ok = w.address == l.writes[k].first && w.size == l.writes[k].second && w.count == 1;
        }
        return ok;
    }
    return false;
}
inline void Registrations(const std::vector<Entry> &all, const std::vector<Literal> &literals)
{
    Check(all.size() == literals.size(), "a literal for every registration");
    for (const Entry &e : all) {
        const ri::Replaced &r = *e.reg;
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %d arguments, %s, mask 0x%x, %d marks; its first bytes, callees and memory", e.name,
                      static_cast<unsigned long>(e.address), e.args,
                      e.kind == ri::Kind::kPure ? "pure" : "stateful", static_cast<unsigned>(e.mask), e.marks);
        bool ok = std::strcmp(r.name, e.name) == 0 && r.address == e.address && r.convention.conv == e.conv &&
                  r.convention.args == e.args && r.impl.kind == e.kind && r.compare.mask == e.mask &&
                  r.branches.count == e.marks;
        for (int k = 0; k < r.calls.count; ++k) {
            ok = ok && !(r.calls.list[k].kind == ri::CalleeKind::kTwice && r.impl.kind == ri::Kind::kPure);
        }
        ok = ok && AsLiteral(r, literals);
        Check(ok, line);
    }
}
inline int End(const std::vector<Entry> &all)
{
    for (std::size_t f = 0; f < all.size(); ++f) {
        std::string unreached;
        for (int k = 0; k < all[f].marks; ++k) {
            if (g_marks[f].size() <= static_cast<std::size_t>(k) || g_marks[f][static_cast<std::size_t>(k)] == 0) {
                unreached += " " + std::to_string(k);
            }
        }
        char line[300];
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", all[f].name,
                      all[f].marks, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty(), line);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}

} // namespace query_test

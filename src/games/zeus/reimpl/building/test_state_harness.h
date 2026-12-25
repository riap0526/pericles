// For the offline tests of replaced functions that write the game's memory (building/test_circuit,
// city/test_coverage_refresh), on top of test_query_harness.h: one call of ours and one of a second model from the
// same memory, with the whole of eax, the whole copy of the game's range and the callees' calls (in order, with this
// and every argument) compared, and every byte that changed one the registration declares. (Copying the whole range
// takes most of the time, so most of the random cases compare only the parts the test names, where everything it
// uses lies; the hand-written ones and every tenth of the others the whole of it.) Our implementation gets
// random entry registers (a function that leaves the caller's eax must return exactly that one).
#pragma once

#include "games/zeus/reimpl/test_query_harness.h"

#include <array>
#include <functional>

namespace state_test {

using namespace query_test;

// A callee's call: its address, this (0 for __cdecl) and up to four arguments.
struct Made {
    u32 who, self;
    std::array<u32, 4> args;
    bool operator==(const Made &) const = default;
};
inline std::vector<Made> g_made;
inline void Record(u32 who, u32 self, u32 a = 0, u32 b = 0, u32 c = 0, u32 d = 0)
{
    g_made.push_back({who, self, {a, b, c, d}});
}

inline u32 g_salt = 0;
inline u32 Hash(u32 a, u32 b)
{
    u32 h = (a * 0x9e3779b1u) ^ ((b + 0x7f4a7c15u) * 0x85ebca6bu) ^ (g_salt * 0xc2b2ae35u);
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    return h ^ (h >> 12);
}

struct Function {
    const ri::Replaced *reg;
    // As the disassembly gives them.
    const char *name;
    DWORD address;
    u8 first[8];
    ri::Conv conv;
    int args, marks;
    std::vector<ri::Region> writes; // none: it writes only through its caller's pointers
    std::vector<std::pair<ri::CalleeKind, DWORD>> callees;
};
inline std::vector<Function> g_functions;
inline long g_compared = 0, g_wrong = 0;

inline bool Declared(const Function &f, u32 a, const std::vector<ri::Region> &buffers)
{
    const auto in = [a](const ri::Region &w) {
        if (a < w.address) {
            return false;
        }
        const u32 off = a - w.address;
        return w.count <= 1 ? off < w.size : off / w.stride < w.count && off % w.stride < w.size;
    };
    for (int k = 0; k < f.reg->impl.writeCount; ++k) {
        if (in(f.reg->impl.writes[k])) {
            return true;
        }
    }
    return std::any_of(buffers.begin(), buffers.end(), in);
}

inline std::vector<u8> g_before, g_want;
inline std::vector<std::pair<u32, u32>> g_parts; // [from, to), whole pages
inline const std::vector<std::pair<u32, u32>> kWhole{{kLow, kHigh}};
inline const std::vector<std::pair<u32, u32>> *g_now = &kWhole; // what the present case compares

inline void Keep(std::vector<u8> &v)
{
    v.resize(kSize);
    for (const auto &[from, to] : *g_now) {
        std::memcpy(v.data() + (from - kLow), Mem(from), to - from);
    }
}
inline void PutBack(const std::vector<u8> &v)
{
    for (const auto &[from, to] : *g_now) {
        std::memcpy(Mem(from), v.data() + (from - kLow), to - from);
    }
}

// The first byte that is not the same in the copy and in v (0: none), of those that fail.
template <typename F> u32 FirstDifference(const std::vector<u8> &v, F fails)
{
    for (const auto &[from, to] : *g_now) {
        for (u32 at = from - kLow; at < to - kLow; at += 4096) {
            if (std::memcmp(g_memory + at, v.data() + at, 4096) == 0) {
                continue;
            }
            for (u32 i = at; i < at + 4096; ++i) {
                if (g_memory[i] != v[i] && fails(kLow + i)) {
                    return kLow + i;
                }
            }
        }
    }
    return 0;
}

// what: a hand-written case with its answer in want (a literal); without it a random one, reported only when wrong.
// The memory is left as ours made it.
inline bool Compare(std::size_t f, const std::function<int()> &ours, const std::function<int(u32 eax)> &model,
                    const char *what = nullptr, const u32 *want = nullptr,
                    const std::vector<ri::Region> &buffers = {})
{
    const Function &fn = g_functions[f];
    const ri::EntryRegs entry{static_cast<u32>(g_rng()), static_cast<u32>(g_rng()), static_cast<u32>(g_rng())};
    g_now = what || g_parts.empty() || g_compared % 10 == 0 ? &kWhole : &g_parts;
    Keep(g_before);
    g_made.clear();
    const u32 expected = static_cast<u32>(model(entry.eax));
    const std::vector<Made> calls = g_made;
    Keep(g_want);
    PutBack(g_before);
    g_made.clear();
    u32 got;
    {
        const ri::EntryScope scope(entry);
        ri::BranchProbe probe(fn.reg->branches.count);
        got = static_cast<u32>(ours());
        const std::size_t n = static_cast<std::size_t>(fn.reg->branches.count);
        g_marks[f].resize(n, 0);
        for (std::size_t k = 0; k < n && !what; ++k) { // only the random cases count
            g_marks[f][k] += probe.Count(static_cast<int>(k));
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const u32 differs = FirstDifference(g_want, [](u32) { return true; });
    const u32 undeclared = FirstDifference(g_before, [&](u32 a) { return !Declared(fn, a, buffers); });
    const bool ok = got == expected && differs == 0 && undeclared == 0 && calls == g_made && (!want || got == *want);
    ++g_compared;
    if (!ok) {
        ++g_wrong;
    }
    if (what || (!ok && g_wrong <= 10)) {
        char line[400];
        std::snprintf(line, sizeof line,
                      "%s: %s: eax 0x%08x (model 0x%08x%s); memory %s 0x%x; undeclared 0x%x; %u calls (%s)", fn.name,
                      what ? what : "random", static_cast<unsigned>(got), static_cast<unsigned>(expected),
                      want && got != *want ? ", not the expected literal" : "", differs ? "differs at" : "the same",
                      static_cast<unsigned>(differs), static_cast<unsigned>(undeclared),
                      static_cast<unsigned>(g_made.size()), calls == g_made ? "as the model's" : "not the model's");
        Check(ok, line);
    }
    return ok;
}

inline void CheckRegistrations()
{
    for (const Function &f : g_functions) {
        const ri::Replaced &r = *f.reg;
        bool ok = std::strcmp(r.name, f.name) == 0 && r.address == f.address &&
                  std::memcmp(r.expect, f.first, 8) == 0 && r.convention.conv == f.conv &&
                  r.convention.args == f.args && r.impl.kind == ri::Kind::kStateful && r.compare.mask == 0xffffffffu &&
                  r.compare.edxMask == 0 && r.branches.count == f.marks &&
                  static_cast<std::size_t>(r.impl.writeCount) == f.writes.size() &&
                  static_cast<std::size_t>(r.calls.count) == f.callees.size();
        for (std::size_t k = 0; ok && k < f.writes.size(); ++k) {
            const ri::Region &a = r.impl.writes[k], &b = f.writes[k];
            ok = a.address == b.address && a.size == b.size && a.stride == b.stride && a.count == b.count;
        }
        for (std::size_t k = 0; ok && k < f.callees.size(); ++k) {
            const ri::Callee &c = r.calls.list[k];
            ok = c.kind == f.callees[k].first &&
                 (c.kind == ri::CalleeKind::kOurs ? c.replaced->address : c.site->address) == f.callees[k].second;
            // What a replaced callee declares lies inside what its caller declares.
            for (int w = 0; ok && c.kind == ri::CalleeKind::kOurs && w < c.replaced->impl.writeCount; ++w) {
                const ri::Region &in = c.replaced->impl.writes[w];
                for (DWORD n = 0; ok && n < in.count; ++n) {
                    ok = Declared(f, in.address + n * in.stride, {}) &&
                         Declared(f, in.address + n * in.stride + in.size - 1, {});
                }
            }
        }
        char line[240];
        std::snprintf(
            line, sizeof line,
            "registration: %s 0x%lx, %d arguments, the whole eax, %d marks; its first bytes, callees and memory",
            f.name, static_cast<unsigned long>(f.address), f.args, f.marks);
        Check(ok, line);
    }
}

inline int Finish()
{
    char line[200];
    std::snprintf(line, sizeof line, "%ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);
    std::vector<Entry> all;
    for (const Function &f : g_functions) {
        all.push_back({f.reg, nullptr, nullptr, f.name, f.address, f.conv, f.args, ri::Kind::kStateful, 0xffffffffu,
                       f.marks});
    }
    return End(all);
}

} // namespace state_test

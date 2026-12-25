// See mission_start.h.
#include "games/zeus/mission_start.h"

#include "core/save/autosave.h"
#include "core/save/replace.h"
#include "core/save/svx.h"
#include "core/save/svx_files.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace zeus::mission_start {
namespace {

namespace files = core::save::svx_files;
namespace rp = core::save::replace;

const files::Pair kNames{".sav", files::kSave};

// In the scenario: the year (2 bytes), the money, and the mission's record at +0x644 with its number (+0xc), the way
// its city begins (+0x58) and the adventure's name (+0x5d; the game copies it to 0xf2a992 after a load).
constexpr std::size_t kYearAt = 0, kFundsAt = 0x20, kRecordAt = 0x644, kNumberAt = 0x650, kOpeningAt = 0x69c,
                      kNameAt = 0x6a1;
constexpr int kMostOlder = 10; // the autosaves' setting keeps at most 9; one more in case that changes

template <typename T> T At(const unsigned char *from, std::size_t offset)
{
    T v{};
    std::memcpy(&v, from + offset, sizeof(v));
    return v;
}

// The two files a name can be, the one the game would read first.
std::vector<std::string> Both(const std::string &game)
{
    const std::string first = files::Pick(game, "", kNames), ours = files::OursName(game, kNames);
    std::vector<std::string> out{first};
    out.push_back(first == game ? ours : game);
    return out;
}

std::string Older(const std::string &replay, int n)
{
    return files::Stem(replay, kNames) + "-old" + std::to_string(n) + kNames.game;
}

} // namespace

Mission Read(const unsigned char *scenario)
{
    Mission m;
    m.year = At<std::int16_t>(scenario, kYearAt);
    m.funds = At<std::int32_t>(scenario, kFundsAt);
    m.record = At<std::int32_t>(scenario, kRecordAt);
    m.number = At<std::int32_t>(scenario, kNumberAt);
    m.opening = At<std::int32_t>(scenario, kOpeningAt);
    const char *name = reinterpret_cast<const char *>(scenario + kNameAt);
    m.adventure.assign(name, strnlen(name, kScenarioSize - kNameAt));
    return m;
}

bool Same(const Mission &playing, const Mission &other)
{
    if (playing.adventure.empty() || _stricmp(playing.adventure.c_str(), other.adventure.c_str()) != 0 ||
        playing.number != other.number || playing.record != other.record || playing.opening != other.opening) {
        return false;
    }
    return playing.opening == kOwnMap || (playing.year == other.year && playing.funds == other.funds);
}

std::string KeptName(const Mission &m)
{
    // The letters and digits of the adventure's name are for a person who looks into the folder; the checksum of the
    // whole name keeps two adventures apart whose names differ in other characters only.
    std::string shown;
    for (const char c : m.adventure) {
        const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (plain && shown.size() < 24) {
            shown += c;
        }
    }
    std::string lower = m.adventure;
    for (char &c : lower) { // the game compares names so
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + 0x20);
        }
    }
    const std::uint32_t sum =
        core::save::svx::Crc32(reinterpret_cast<const unsigned char *>(lower.data()), lower.size());
    char tail[80];
    std::snprintf(tail, sizeof(tail), "_%d_%d_%d_%08lx%s", m.number, m.year, m.funds, static_cast<unsigned long>(sum),
                  files::kLinkedCity);
    return "start_" + shown + tail;
}

Found Find(const std::string &folder, const std::string &replay, const Mission &playing, Read_fn read)
{
    Found f;
    // named: the file's name says it is of this mission, or it is the start the game itself would read, so when it
    // cannot be read that is the reason to give.
    const auto look = [&](const std::string &path, bool named) {
        File file;
        if (!read(path, &file)) {
            return false;
        }
        const bool known = file.scenario.size() == kScenarioSize;
        if (known && !Same(playing, Read(file.scenario.data()))) {
            return false;
        }
        if (file.refusal || !known) {
            if ((named || known) && !f.refusal) {
                f.refusal = file.refusal;
            }
            return false;
        }
        f.found = true;
        f.path = path;
        f.file = std::move(file);
        f.refusal = nullptr;
        return true;
    };
    const std::vector<std::string> now = Both(folder + replay);
    if (look(now[0], true)) {
        f.current = true;
        return f;
    }
    if (look(now[1], false)) {
        return f;
    }
    if (playing.opening != kOwnMap && look(folder + KeptName(playing), true)) {
        f.kept = true;
        return f;
    }
    for (int n = 1; n <= kMostOlder; ++n) {
        for (const std::string &path : Both(folder + Older(replay, n))) {
            if (look(path, false)) {
                return f;
            }
        }
    }
    return f;
}

bool Keep(const std::string &folder, const Mission &m, const File &file, std::string *why)
{
    return rp::Write(folder + KeptName(m), file.bytes, false, why);
}

bool PutInPlace(const std::string &folder, const std::string &replay, const File &file, int keep, std::string *path,
                std::string *why)
{
    namespace as = core::save::autosave;
    const std::string game = folder + replay, ours = files::OursName(game, kNames);
    const std::string target = file.ours ? ours : game, other = file.ours ? game : ours;
    std::string rotated;
    // As when a mission begins, older copies that cannot be kept do not stop it.
    const as::Rotated r = as::Rotate(game, keep, &rotated);
    if (!rp::Write(target, file.bytes, false, why)) {
        return false;
    }
    if (r == as::Rotated::Failed) {
        *why = "older starts not kept: " + rotated;
    }
    if (rp::Exists(other)) {
        DeleteFileA(other.c_str()); // else it could be the newer of the two and read instead
    }
    *path = target;
    return true;
}

} // namespace zeus::mission_start

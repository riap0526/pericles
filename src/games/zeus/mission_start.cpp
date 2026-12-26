// See mission_start.h.
#include "games/zeus/mission_start.h"

#include "core/save/autosave.h"
#include "core/save/replace.h"
#include "core/save/svx_files.h"

#include <cstdint>
#include <cstring>

namespace zeus::mission_start {
namespace {

namespace files = core::save::svx_files;
namespace start = core::save::mission_start;
namespace rp = core::save::replace;

const files::Pair kNames{".sav", files::kSave};

// In the scenario: the year (2 bytes), the money, and the mission's record at +0x644 with its number (+0xc), the way
// its city begins (+0x58) and the adventure's name (+0x5d; the game copies it to 0xf2a992 after a load).
constexpr std::size_t kYearAt = 0, kFundsAt = 0x20, kRecordAt = 0x644, kNumberAt = 0x650, kOpeningAt = 0x69c,
                      kNameAt = 0x6a1;

template <typename T> T At(const unsigned char *from, std::size_t offset)
{
    T v{};
    std::memcpy(&v, from + offset, sizeof(v));
    return v;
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
    return start::KeptName(m.adventure, "_" + std::to_string(m.number) + "_" + std::to_string(m.year) + "_" +
                                            std::to_string(m.funds));
}

Found Find(const std::string &folder, const std::string &replay, const Mission &playing, Read_fn read)
{
    return start::Find(start::Wanted(
        folder, replay, playing.opening != kOwnMap ? KeptName(playing) : std::string(),
        [&playing](const std::vector<unsigned char> &scenario) { return Same(playing, Read(scenario.data())); }, read));
}

bool Keep(const std::string &folder, const Mission &m, const File &file, std::string *why)
{
    return start::Keep(folder, KeptName(m), file, why);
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

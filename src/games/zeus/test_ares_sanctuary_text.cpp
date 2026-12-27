// Offline test of games/zeus/ares_sanctuary_text on a copy of the game's address range with a fake lang_get_string
// (0x507bf0) and the bytes Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) has at the call; one child process per scenario (no
// game, no DLL).
//
//   sites     other bytes in the game (here always, the image is moved): the call as it was
//   call      the call goes to ours, and only its 5 bytes changed; run as the game does, it gives the longer text
//   off       the setting off: the game's own pointer
//   others    another god, another text of Ares, another group: the game's own pointer
//   words     the game's text, a space, our sentence; a translation as UTF-8 and as the game's own bytes
//   changes   the setting switched while the window is open: from the next drawing on
//   room      a text that leaves no room for ours: the game's own; the longest that does
//   paragraph the window's 2000 bytes hold all of it, put together as the window does: the longest that fits, one more
//   nothing   no text or an empty one from the game: handed on
//   fault     a fault while joining: the game's own text, from then on too
#include "core/diag/guard.h"
#include "core/lang/convert.h"
#include "core/log.h"
#include "games/zeus/ares_defends.h"
#include "games/zeus/ares_sanctuary_text.h"
#include "games/zeus/options_text.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {
bool g_active = true;
}

namespace zeus::ares_defends {
bool Active()
{
    return g_active;
}
} // namespace zeus::ares_defends

namespace zeus::options_text {
const core::lang::Str kAresFightsInvaders{"t.ares", "He fights."};
}

namespace {

using zeus::At;
using zeus::g_imageShift;
using zeus::ares_sanctuary_text::TextForTest;

int g_failures = 0;

void Check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++g_failures;
    }
}

constexpr DWORD kImageBase = 0x400000, kImageSize = 0x1211000, aCall = 0x582634;
const BYTE kBytes[] = {0xe8, 0xb7, 0x55, 0xf8, 0xff, 0x8b, 0xf8, 0x83, 0xc9};
constexpr int kGroup = 132, kIndex = 85;

const char *g_game = "The game's.", *g_does = "Does.", *g_prayer = "Prayer.";
int g_calls = 0, g_group = 0, g_index = 0; // the last one asked for, and how often that kind of text was

const char *__cdecl FakeLang(int group, int index)
{
    g_group = group;
    g_index = index;
    if (group == kGroup && index == 5 + 0x42) {
        return g_does;
    }
    if (group == kGroup && index == 5 + 0x5e) {
        return g_prayer;
    }
    ++g_calls;
    return g_game;
}

void Setup()
{
    BYTE *block = static_cast<BYTE *>(VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE,
                                                   PAGE_EXECUTE_READWRITE));
    if (!block) {
        std::printf("cannot allocate the game's address range\n");
        ExitProcess(3);
    }
    g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    BYTE *p = At<BYTE>(0x507bf0);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(&FakeLang) - reinterpret_cast<DWORD>(p + 5);
    std::memcpy(At<BYTE>(aCall), kBytes, sizeof(kBytes));
}

void Sites()
{
    zeus::ares_sanctuary_text::Attach();
    Check(std::memcmp(At<BYTE>(aCall), kBytes, 5) == 0, "other bytes there: the call as it was");
}

void Call()
{
    Check(zeus::ares_sanctuary_text::RedirectForTest(), "the call can be changed");
    const BYTE *at = At<BYTE>(aCall);
    Check(at[0] == 0xe8 && std::memcmp(at + 1, kBytes + 1, 4) != 0, "the call goes elsewhere");
    Check(std::memcmp(at + 5, kBytes + 5, sizeof(kBytes) - 5) == 0, "what follows it is as it was");
    using Lang_fn = const char *(__cdecl *)(int, int);
    const DWORD to = reinterpret_cast<DWORD>(at + 5) + *reinterpret_cast<const DWORD *>(at + 1);
    Check(std::strcmp(reinterpret_cast<Lang_fn>(to)(kGroup, kIndex), "The game's. He fights.") == 0, "it gives both");
    Check(g_calls == 1 && g_group == kGroup && g_index == kIndex, "the game's text once, and as the last one asked for");
}

void Off()
{
    g_active = false;
    Check(TextForTest(kGroup, kIndex) == g_game && g_calls == 1, "the game's own pointer");
}

void Others()
{
    for (int god = 0; god < 14; ++god) {
        if (god != 5) {
            Check(TextForTest(kGroup, god + 0x50) == g_game, "another god");
        }
    }
    Check(TextForTest(kGroup, 5 + 0x42) == g_does && TextForTest(kGroup, 5 + 0x5e) == g_prayer, "his other texts");
    Check(TextForTest(kGroup + 1, kIndex) == g_game, "another group");
    Check(g_index == kIndex && g_group == kGroup + 1, "asked for as it was");
}

const char *Translated(const core::lang::Str &)
{
    return "\xe4\xbb\x96\xe4\xbd\x9c\xe6\x88\xb0"; // three Chinese characters
}

const char *Accented(const core::lang::Str &)
{
    return "\xc3\x89l lucha"; // an E with an acute accent, UTF-8
}

void Words()
{
    Check(std::strcmp(TextForTest(kGroup, kIndex), "The game's. He fights.") == 0, "a space between the two");
    Check(std::strcmp(TextForTest(kGroup, kIndex), "The game's. He fights.") == 0, "the same again, not longer");
    core::lang::g_lookup = &Accented;
    Check(std::strcmp(TextForTest(kGroup, kIndex), "The game's. \xc9l lucha") == 0, "in the game's own bytes");
    core::lang::g_lookup = &Translated;
    const std::string text = TextForTest(kGroup, kIndex);
    Check(text.rfind("The game's. ", 0) == 0 && text == std::string("The game's. ") + core::lang::ForGame(Translated(
              zeus::options_text::kAresFightsInvaders)).Get(), "a translation as the game's functions get it");
}

void Changes()
{
    g_active = false;
    Check(TextForTest(kGroup, kIndex) == g_game, "off");
    g_active = true;
    Check(std::strcmp(TextForTest(kGroup, kIndex), "The game's. He fights.") == 0, "on");
    g_active = false;
    Check(TextForTest(kGroup, kIndex) == g_game, "off again");
}

void Room()
{
    const size_t ours = std::strlen(" He fights.");
    const std::string fits(1000 - 1 - ours, 'x'), over(1000 - ours, 'x');
    g_game = fits.c_str();
    Check(TextForTest(kGroup, kIndex) == fits + " He fights.", "the longest that leaves room");
    g_game = over.c_str();
    Check(TextForTest(kGroup, kIndex) == g_game, "one more: the game's own, not a part of ours");
}

// The window's own work: the three texts with a space after the first two.
size_t Paragraph()
{
    std::string all = TextForTest(kGroup, 5 + 0x42);
    all += std::string(" ") + TextForTest(kGroup, kIndex) + " " + TextForTest(kGroup, 5 + 0x5e);
    return all.size() + 1;
}

void WholeParagraph()
{
    const std::string joined = "The game's. He fights.";
    const size_t rest = 2000 - 1 - 2 - joined.size();
    const std::string does(rest / 2, 'd'), prayer(rest - rest / 2, 'p');
    g_does = does.c_str();
    g_prayer = prayer.c_str();
    Check(TextForTest(kGroup, kIndex) == joined && Paragraph() == 2000, "the longest that fits, to the last byte");
    const std::string doesMore = does + "d", prayerMore = prayer + "p";
    g_does = doesMore.c_str();
    Check(TextForTest(kGroup, kIndex) == g_game, "the first text one longer: the game's own");
    g_does = does.c_str();
    g_prayer = prayerMore.c_str();
    Check(TextForTest(kGroup, kIndex) == g_game, "the third text one longer: the game's own");
    g_does = g_prayer = nullptr;
    Check(TextForTest(kGroup, kIndex) == joined, "without the other two");
}

void Nothing()
{
    g_game = nullptr;
    Check(TextForTest(kGroup, kIndex) == nullptr, "no text");
    g_game = "";
    Check(TextForTest(kGroup, kIndex) == g_game, "an empty one");
    g_game = "Text.";
    Check(std::strcmp(TextForTest(kGroup, kIndex), "Text. He fights.") == 0, "with one again: as before");
}

const char *Faults(const core::lang::Str &)
{
    return reinterpret_cast<const char *>(1);
}

void Fault()
{
    core::lang::g_lookup = &Faults;
    Check(TextForTest(kGroup, kIndex) == g_game, "the game's own after the fault");
    core::lang::g_lookup = nullptr;
    Check(TextForTest(kGroup, kIndex) == g_game, "and from then on");
}

struct Scenario {
    const char *name;
    void (*run)();
};

const Scenario kScenarios[] = {
    {"sites", &Sites},     {"call", &Call}, {"off", &Off},         {"others", &Others}, {"words", &Words},
    {"changes", &Changes}, {"room", &Room}, {"paragraph", &WholeParagraph}, {"nothing", &Nothing}, {"fault", &Fault},
};

} // namespace

int main(int argc, char **argv)
{
    if (argc >= 2) {
        for (const Scenario &s : kScenarios) {
            if (std::strcmp(argv[1], s.name) == 0) {
                DeleteFileA("test_ares_sanctuary_text.log");
                core_log_open(GetModuleHandleW(nullptr), "test_ares_sanctuary_text.log");
                core::diag::InstallExceptionLog();
                Setup();
                s.run();
                return g_failures ? 1 : 0;
            }
        }
        std::printf("unknown scenario %s\n", argv[1]);
        return 2;
    }
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    int failed = 0;
    for (const Scenario &s : kScenarios) {
        std::printf("%s\n", s.name);
        std::fflush(stdout);
        char cmd[MAX_PATH + 64];
        std::snprintf(cmd, sizeof(cmd), "\"%s\" %s", self, s.name);
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        DWORD code = 99;
        if (CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 30000);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        if (code != 0) {
            std::printf("  scenario %s FAILED (exit code %lu)\n", s.name, code);
            ++failed;
        }
    }
    std::printf("RESULT: %s (%d scenario(s) failed)\n", failed ? "FAIL" : "PASS", failed);
    return failed ? 1 : 0;
}

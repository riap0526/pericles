// Offline test of games/zeus/home_city (not the game): the real detour on a copy of the game's address range, with fakes
// of the game's OK (0x4214f0, no arguments, ret), of the parent city's writer and of the message box. A fault switches the
// feature off: in a process of its own.
#include "games/zeus/game_menu.h"
#include "games/zeus/home_city.h"
#include "games/zeus/options_text.h"
#include "games/zeus/save_svx.h"

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/log.h"
#include "core/lang/strings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using zeus::At;
using zeus::save_svx::HomeCity;

namespace {
bool g_menuAvailable = true, g_automatic = false, g_boxFaults = false, g_colony = true;
HomeCity g_home = HomeCity::Safe;
std::string g_order; // what was called: w the city written again, b the box, o the game's OK, f the city forgotten
std::vector<std::string> g_boxes;
constexpr DWORD kImageBase = 0x400000, kImageSize = 0x1300000, aScreen = 0xf2a6dd, aRedraw = 0xf2a6ce;
int g_failures = 0;
} // namespace

namespace zeus::game_menu {
bool Available()
{
    return g_menuAvailable;
}
bool ShowMessage(const char *title, const core::options::NamedText &text)
{
    g_order += 'b';
    g_boxes.push_back(std::string(title) + "|" + text.Whole());
    *At<unsigned char>(aScreen) = 0x09; // the box's own screen
    if (g_boxFaults) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    *At<unsigned char>(aScreen) = 0x35;
    return true;
}
} // namespace zeus::game_menu

namespace zeus::save_svx {
HomeCity SaveHomeAgain()
{
    g_order += 'w';
    return g_home;
}
void ForgetHome()
{
    g_order += 'f';
}
bool ColonyIsNext()
{
    return g_colony;
}
} // namespace zeus::save_svx

namespace zeus::options_text {
const core::lang::Str kHomeCityNotSaved{"t.home", "Not saved."}, kHomeCityStillNotSaved{"t.still", "Still not."},
    kHomeCityNeedsRestart{"t.restart", "Restart."}, kEpisodeCant{"t.cant", "Not this one."},
    kHomeCityNotKeptTitle{"t.kept", "Not kept."};
}

namespace core::diag::autorun {
bool Requested()
{
    return g_automatic;
}
} // namespace core::diag::autorun

namespace {

void Check(bool ok, const char *what)
{
    std::printf("  %-90s %s\n", what, ok ? "ok" : "FAILED");
    g_failures += ok ? 0 : 1;
}

void __cdecl FakeOk()
{
    g_order += 'o';
    *At<unsigned char>(aScreen) = 0x01;
}

void Setup()
{
    BYTE *block =
        static_cast<BYTE *>(VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!block) {
        std::exit(3);
    }
    zeus::g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    BYTE *p = At<BYTE>(0x4214f0);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(&FakeOk) - reinterpret_cast<DWORD>(p + 5);
}

// The player presses OK on that screen: what was called, in order.
std::string Press(HomeCity home, bool colony, unsigned char screen = 0x35)
{
    g_home = home;
    g_colony = colony;
    g_order.clear();
    g_boxes.clear();
    *At<unsigned char>(aScreen) = screen;
    *At<char>(aRedraw) = 0;
    int n = 0;
    const zeus::Detour *d = zeus::home_city::Detours(&n);
    if (n != 1 || d[0].site->address != 0x4214f0) {
        std::exit(3);
    }
    reinterpret_cast<void(__cdecl *)()>(d[0].detour)();
    return g_order;
}

bool Stays()
{
    return *At<unsigned char>(aScreen) == 0x35 && *At<char>(aRedraw) == 1;
}

bool Said(const core::lang::Str &title, const core::lang::Str &text)
{
    return g_boxes.size() == 1 && g_boxes[0] == std::string(title.english) + "|" + text.english;
}

void Cases()
{
    Check(Press(HomeCity::Safe, true) == "wof", "saved, a colony next: it begins, no box");
    Check(Press(HomeCity::NotSaved, false) == "wof", "not saved, the same city goes on: it begins, no box");
    Check(Press(HomeCity::NeedsRestart, false) == "wbof" && Said(zeus::options_text::kHomeCityNotKeptTitle, zeus::options_text::kHomeCityNeedsRestart),
          "... nothing can be saved before a restart: the box says that, and it begins");
    Check(Press(HomeCity::NotSaved, true) == "wb" && Stays() && Said(zeus::options_text::kEpisodeCant, zeus::options_text::kHomeCityNotSaved),
          "not saved, a colony next: it does not begin, the box says why");
    for (int i = 0; i < 2; ++i) {
        Check(Press(HomeCity::NotSaved, true) == "wb" && Stays() &&
                  Said(zeus::options_text::kEpisodeCant, zeus::options_text::kHomeCityStillNotSaved),
              "... pressed again: written again, and the box says what else can be done");
    }
    Check(Press(HomeCity::Safe, true) == "wof", "... and once it could be written: it begins");
    Check(Press(HomeCity::NotSaved, true) == "wb" && Said(zeus::options_text::kEpisodeCant, zeus::options_text::kHomeCityNotSaved),
          "... another mission: the first words again");
    Check(Press(HomeCity::NeedsRestart, true) == "wb" && Stays() && Said(zeus::options_text::kEpisodeCant, zeus::options_text::kHomeCityNeedsRestart),
          "it cannot be saved before a restart: the box says that");
    for (unsigned char screen : {0x01, 0x22, 0x2d, 0x34, 0x36}) {
        Check(Press(HomeCity::NotSaved, true, screen) == "o", "the OK of another screen: the game's own");
    }
    g_automatic = true;
    Check(Press(HomeCity::NotSaved, true) == "w" && Stays(), "an automatic run: held too, no box");
    SetEnvironmentVariableA("IMPRESSIONS_HOME_CITY_BOX", "show");
    Check(Press(HomeCity::NotSaved, true) == "wb" && Stays(), "... unless it asks for one");
    SetEnvironmentVariableA("IMPRESSIONS_HOME_CITY_BOX", nullptr);
    g_automatic = false;
    g_menuAvailable = false;
    Check(Press(HomeCity::NotSaved, true) == "wof", "without the game menu's box: the mission begins as in the game");
    g_menuAvailable = true;
    g_boxFaults = true;
    Check(Press(HomeCity::NotSaved, true) == "wbof" && *At<unsigned char>(aScreen) == 0x01,
          "a fault in the box: the mission begins as in the game");
    g_boxFaults = false;
    Check(Press(HomeCity::NotSaved, true) == "wof", "... and from then on, without the box");
    g_automatic = true;
    Check(Press(HomeCity::NotSaved, true) == "wof", "... nor is an automatic run held any more");
    g_automatic = false;
}

void OtherBytes()
{
    zeus::home_city::Attach();
    Check(Press(HomeCity::NotSaved, true) == "wof", "other bytes in the game: nothing is held back");
}

} // namespace

int main(int argc, char **argv)
{
    const bool other = argc > 1 && std::strcmp(argv[1], "--other-bytes") == 0;
    core_log_open(GetModuleHandleW(nullptr), other ? "test_home_city_other.log" : "test_home_city.log");
    core::diag::InstallExceptionLog();
    Setup();
    if (other) {
        OtherBytes();
        return g_failures ? 1 : 0;
    }
    Cases();
    std::fflush(stdout);
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string line = "\"" + std::string(self) + "\" --other-bytes";
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    DWORD code = 99;
    if (CreateProcessA(self, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 60000);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    Check(code == 0, "the run with other bytes");
    std::printf("RESULT: %s (%d failed)\n", g_failures ? "FAIL" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}

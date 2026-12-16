// The save window's preview in Pericles: see save_preview_host.h.
//
// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57): the top panel writes the month as text group 25 and the year as
// group 20's word 0 after the number before the common era, else group 20's word 1 before the number (the stored year,
// nothing added). Its funds and population icons are Zeus_General.sg3's header groups 0x98 and 0x99 (pictures 1004
// and 1005). The city's name is group 21. The adventure's name: save_preview::AdventureName (the game's top panel,
// frame_top_panel 0x58ecd8, draws the stored name as it is).
#include "games/zeus/save_preview_host.h"

#include <windows.h>

#include <string>

#include "core/hook/site.h"
#include "core/log.h"
#include "core/options/save_host.h"
#include "games/zeus/keys.h"
#include "games/zeus/save_preview.h"

namespace zeus::save_preview_host {
namespace {

namespace co = core::options;
namespace sh = core::options::save_host;

constexpr int kCityGroup = 21, kMonthGroup = 25, kEraGroup = 20;
constexpr int kFundsIconGroup = 0x98, kPopulationIconGroup = 0x99;

std::string Text(int group, int index)
{
    const char *s = zeus::keys::GameText(group, index);
    return s ? s : "";
}

uint32_t Read32(uint32_t address)
{
    return *core::site::At<DWORD>(address);
}

void Words(const co::save_preview::Preview &p, std::string *city, std::string *date, std::string *campaign)
{
    *city = p.cityText >= 0 ? Text(kCityGroup, p.cityText) : p.city;
    *date = sh::DateText(Text(kMonthGroup, p.month), p.year, Text(kEraGroup, 0), Text(kEraGroup, 1));
    *campaign = zeus::save_preview::AdventureName(*campaign);
}

} // namespace

void Attach()
{
    if (!sh::Available()) {
        return;
    }
    const std::wstring dir = sh::GameFolder();
    if (dir.empty()) {
        core_log("save window: the game's folder is not known; no previews");
        return;
    }
    sh::AttachPreview(sh::PreviewGame(&zeus::save_preview::Read, zeus::save_preview::MinimapSetup(dir, &Read32), &Words,
                                      L"DATA\\Zeus_General.sg3", kPopulationIconGroup, kFundsIconGroup));
}

} // namespace zeus::save_preview_host

// See before_read.h. Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57.
#include "games/zeus/before_read.h"

#include "games/zeus/site.h"

#include <cstring>

namespace zeus {
namespace {

const Var<unsigned char> kScreen{0xf2a6dd};
const Var<char> kSidebarDialog{0xfa0428};
const Var<char> kRedraw{0xf2a6ce};
const Var<int> kTutorialGroup{0x65e68c}, kTutorialNumber{0x1609e2c}, kAdventureKind{0x6aa4cc};
constexpr DWORD kLastName = 0xf2a324;

} // namespace

BeforeRead::BeforeRead()
    : screen(*kScreen), sidebarDialog(*kSidebarDialog), group(*kTutorialGroup), number(*kTutorialNumber),
      kind(*kAdventureKind)
{
    std::memcpy(lastName, At<char>(kLastName), sizeof(lastName));
}

void BeforeRead::PutBack() const
{
    *kScreen = screen;
    *kSidebarDialog = sidebarDialog;
    *kTutorialGroup = group;
    *kTutorialNumber = number;
    *kAdventureKind = kind;
    std::memcpy(At<char>(kLastName), lastName, sizeof(lastName));
    *kRedraw = 1;
}

} // namespace zeus

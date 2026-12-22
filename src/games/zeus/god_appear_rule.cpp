#include "games/zeus/god_appear_rule.h"

namespace zeus::god_appear {

Turns::One &Turns::At(std::size_t figure)
{
    if (figure >= m_gods.size()) {
        m_gods.resize(figure + 1);
    }
    return m_gods[figure];
}

void Turns::Teleports(std::size_t figure)
{
    At(figure).teleports = true;
}

bool Turns::Before(std::size_t figure, std::uint8_t action)
{
    One &g = At(figure);
    if (action != kAppearAction) {
        g.owed = false; // another god had this figure
    }
    else if (!g.appearing) {
        g.owed = true;
    }
    return g.owed || g.teleports;
}

void Turns::After(std::size_t figure, bool used, std::uint8_t action, bool flag)
{
    One &g = At(figure);
    g.appearing = used && action == kAppearAction;
    g.owed = g.appearing && flag;
    g.teleports = used && !g.appearing && flag;
}

} // namespace zeus::god_appear

#include "Defuse.hpp"

namespace BotCore {

Lines Defuse::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0)
    {
        return {};
    }
    const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(here)];
    return {{Step::Face(mBomb.mX < node.mX), Step::Press(Bot::Btn::eDown), Step::Press(Bot::Btn::eAction), Step::Until(Dead(mBomb.mId)), Step::Press(Bot::Btn::eUp)}};
}

void Defuse::Find(const View& view, Offers& offers)
{
    for (const Bomb& bomb : view.Bombs())
    {
        offers.Add<Defuse>(bomb);
    }
}

} // namespace BotCore

#include "Defuse.hpp"

namespace BotCore {

Lines Defuse::Do(const View& view) const
{
    return Press(view, mBomb, Dead(mBomb.mId));
}

Lines Defuse::Press(const View& view, const Bomb& bomb, const Fact& until)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0)
    {
        return {};
    }
    const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(here)];
    return {{Step::Face(bomb.mX < node.mX), Step::Press(Bot::Btn::eDown), Step::Press(Bot::Btn::eAction), Step::Until(until), Step::Press(Bot::Btn::eUp)}};
}

void Defuse::Find(const View& view, Offers& offers)
{
    for (const Bomb& bomb : view.Bombs())
    {
        if (bomb.mOn)
        {
            offers.Add<Defuse>(bomb);
        }
    }
}

} // namespace BotCore

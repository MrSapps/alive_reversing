#include "Defuse.hpp"

namespace BotCore {

Lines Defuse::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    return here < 0 ? Lines() : Lines{Press(view, mBomb, here, Dead(mBomb.mId))};
}

Line Defuse::Press(const WorldView& view, const Bomb& bomb, Cell beside, const Fact& until)
{
    const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(beside)];
    return {Step::Face(bomb.mX < node.mX), Step::Press(Bot::Btn::eDown), Step::Press(Bot::Btn::eAction), Step::Until(until), Step::Press(Bot::Btn::eUp)};
}

void Defuse::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Bomb& bomb : view.Bombs())
    {
        if (bomb.mOn && !bomb.mTimed)
        {
            offers.Add<Defuse>(bomb);
        }
    }
}

} // namespace BotCore

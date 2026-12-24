#include "TakeThrowable.hpp"
#include "Throw.hpp"

namespace BotCore {

static const std::size_t kCellsLookedAt = 7; // search: the cells of the floor nearest the machine, his own first

Lines TakeThrowable::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    Lines lines;
    for (const Cell cell : Throw::CellsOfHisFloor(view, kCellsLookedAt))
    {
        Line line = {Step::Press(Bot::Btn::eAction), Step::Until(Thrown(Throwing::eLies)), Step::MoveTo(cell), Step::Press(Bot::Btn::eDown), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp)};
        if (cell != here)
        {
            line.push_back(Step::MoveTo(here, Bot::Gait::eRun)); // (it may have rolled to where he can not stay: he takes it and is back)
        }
        lines.push_back(line);
    }
    return lines;
}

std::string TakeThrowable::Text() const
{
    return "Take what machine#" + std::to_string(mGiver.mId) + " gives";
}

void TakeThrowable::Find(const View& view, Offers& offers)
{
    for (const Giver& giver : view.Givers())
    {
        offers.Add<TakeThrowable>(giver);
    }
}

} // namespace BotCore

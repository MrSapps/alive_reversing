#include "TakeThrowable.hpp"
#include "Throw.hpp"

namespace BotCore {

static const std::size_t kCellsLookedAt = 7; // search: the cells of the floor nearest the machine, his own first

Lines TakeThrowable::Do(const View& view) const
{
    Lines lines;
    for (const Cell cell : Throw::CellsOfHisFloor(view, kCellsLookedAt))
    {
        lines.push_back({Step::Press(Bot::Btn::eAction), Step::Until(Thrown(Throwing::eLies)), Step::MoveTo(cell), Step::Press(Bot::Btn::eDown), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp)});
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

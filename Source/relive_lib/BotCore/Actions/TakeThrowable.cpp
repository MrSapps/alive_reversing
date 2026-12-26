#include "TakeThrowable.hpp"
#include "Throw.hpp"

namespace BotCore {

static const std::size_t kCellsLookedAt = 7; // search: the cells of the floor nearest the machine, his own first
static const s32 kGone = 300;                 // search: turns for what is out to be gone before a giver is asked (a fuse, a meal)
static const s32 kComesToRest = 150;         // search: turns for what a sack he flew through dropped to lie still; a jump that missed it fails by then

Lines TakeThrowable::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    Lines lines;
    for (const s32 edge : mGiver.mThrough) // (a sack he flies through: what it gives is picked up on the floor he comes down on)
    {
        const Bot::NavEdge& through = view.Map().Edges()[static_cast<std::size_t>(edge)];
        for (const Cell cell : through.mFrom == here ? Throw::CellsOfFloor(view, through.mTo, kCellsLookedAt) : std::vector<Cell>())
        {
            lines.push_back({Step::Until(Thrown(Throwing::eGiven, false), kGone), Step::Edge(edge), Step::Until(Thrown(Throwing::eLies), kComesToRest), Step::MoveTo(cell), Step::Press(Bot::Btn::eDown), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp)});
        }
    }
    if (!lines.empty())
    {
        return lines;
    }
    for (const Cell cell : Throw::CellsOfHisFloor(view, kCellsLookedAt))
    {
        Line line = {Step::Until(Thrown(Throwing::eGiven, false), kGone), Step::Press(mGiver.mSack ? Bot::Btn::eUp : Bot::Btn::eAction), Step::Until(Thrown(Throwing::eLies)), Step::MoveTo(cell), Step::Press(Bot::Btn::eDown), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp)};
        if (mGiver.mLies)
        {
            line.erase(line.begin(), line.begin() + 2);
        }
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
    return mGiver.mLies ? "Pick up what lies there" : std::string("Take what ") + (mGiver.mSack ? "sack#" : "machine#") + std::to_string(mGiver.mId) + " gives";
}

void TakeThrowable::Find(const View& view, Offers& offers)
{
    for (const Giver& giver : view.Givers())
    {
        offers.Add<TakeThrowable>(giver);
    }
}

} // namespace BotCore

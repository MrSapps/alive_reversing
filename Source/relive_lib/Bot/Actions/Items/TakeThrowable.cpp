#include "TakeThrowable.hpp"
#include "Throw.hpp"
#include "../../Moves/BesideIt.hpp"
#include "../../World/ThrowFacts.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kCellsLookedAt = 7; // search: the cells of the floor nearest the machine, his own first
static const std::size_t kCellsToAShadow = 13; // search: so many cells of his floor are looked at for a shadow
static const s32 kWaitsAtMost = 280;          // search: turns in the shadow between the button and what it gave: a Slig's beat to one side and back
static const s32 kWaitsApart = 40;            // search: turns between two such waits
static const s32 kGone = 300;                 // search: turns for what is out to be gone before a giver is asked (a fuse, a meal)
static const s32 kComesToRest = 150;         // search: turns for what a sack he flew through dropped to lie still; a jump that missed it fails by then

// Where the first one lies (none is eaten: the line has waited until nothing was out before it asks the giver)
static bool WhereItLies(s32& x, s32& y, bool& half)
{
    const std::vector<ThrowFacts::Piece> out = ThrowFacts::Out();
    const ThrowFacts::Piece* piece = ThrowFacts::ToPickUp(out, {});
    if (!piece || !piece->mLies)
    {
        return false;
    }
    x = piece->mX;
    y = piece->mY;
    half = piece->mHalf;
    return true;
}

static Step Beside(const WorldView& view, Bot::Gait gait)
{
    Step beside;
    beside.mKind = Step::Kind::eDriven;
    beside.mDrive = std::make_shared<BesideIt>(view.Map(), WhereItLies, gait);
    return beside;
}

// The nearest cell of his floor that lies in a shadow (-1: none is near)
static Cell NearestShadow(const WorldView& view)
{
    const std::vector<Cell> floor = Throw::CellsOfHisFloor(view, kCellsToAShadow);
    const auto dark = std::find_if(floor.begin(), floor.end(), [&view](Cell cell) { return view.Map().Nodes()[static_cast<std::size_t>(cell)].mHiddenStill; });
    return dark == floor.end() ? -1 : *dark;
}

// The machine stands in the light, and who looks that way looks away for less time than all of it takes: its button, back into the shadow, and out once more for what lies there when he has looked
// and turned away again (Barracks, path 7: "hit the button and run ... sneak back. As soon as the top Slig turns away, sneak to the grenade"). How long he waits in between is asked
Lines TakeThrowable::InTwoGoes(const WorldView& view) const
{
    const Cell shadow = NearestShadow(view);
    Lines lines;
    for (s32 wait = 0; shadow >= 0 && wait <= kWaitsAtMost; wait += kWaitsApart)
    {
        lines.push_back({Step::Until(Thrown(Throwing::eGiven, false), kGone), Step::Press(Bot::Btn::eAction), Step::MoveTo(shadow, Bot::Gait::eSneak), Step::Hold(0, wait), Step::Until(Thrown(Throwing::eLies)), Beside(view, Bot::Gait::eSneak), Step::Press(Bot::Btn::eDown), Step::Press(Bot::Btn::eAction), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp), Step::MoveTo(shadow, Bot::Gait::eSneak)});
    }
    return lines;
}

Lines TakeThrowable::InputToPerform(const WorldView& view) const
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
    if (!mGiver.mLies)
    {
        // (from beside where it came to rest, whichever cell that is: the last of the ways, for what lies where he can not crouch down on it)
        // (with a Slig on the screen it is sneaked to and brought away the same: that is asked first. Barracks, path 1: "sneak to beside the grenade and crouch to pick it up")
        const bool heard = std::any_of(view.Sligs().begin(), view.Sligs().end(), [&](const Sligger& slig) { return slig.mAlive && slig.mAwake && slig.mCamera == view.ScreenOfCell(here); });
        for (const Bot::Gait gait : heard ? std::vector<Bot::Gait>{Bot::Gait::eRun, Bot::Gait::eSneak} : std::vector<Bot::Gait>{Bot::Gait::eRun})
        {
            const bool quiet = gait == Bot::Gait::eSneak;
            lines.insert(quiet ? lines.begin() : lines.end(), {Step::Until(Thrown(Throwing::eGiven, false), kGone), Step::Press(mGiver.mSack ? Bot::Btn::eUp : Bot::Btn::eAction), Step::Until(Thrown(Throwing::eLies)), Beside(view, quiet ? gait : Bot::Gait::eWalk), Step::Press(Bot::Btn::eDown), Step::Press(Bot::Btn::eAction), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp), Step::MoveTo(here, gait)});
        }
        const Lines goes = heard && !mGiver.mSack ? InTwoGoes(view) : Lines();
        lines.insert(lines.end(), goes.begin(), goes.end());
    }
    // (the game: he who crouches down takes what lies where he is, he who is crouched what lies one cell ahead of him. Where he can not stand,
    // under a low ceiling, it is taken so, from the cell beside it)
    for (const Cell cell : mGiver.mAt >= 0 ? Throw::CellsOfHisFloor(view, kCellsLookedAt) : std::vector<Cell>())
    {
        if (cell != mGiver.mAt && view.WayEdges(cell, mGiver.mAt).size() == 1)
        {
            const bool left = view.Map().Nodes()[static_cast<std::size_t>(mGiver.mAt)].mX < view.Map().Nodes()[static_cast<std::size_t>(cell)].mX;
            lines.push_back({Step::Until(Thrown(Throwing::eLies)), Step::MoveTo(cell), Step::Face(left), Step::Press(Bot::Btn::eDown), Step::Press(Bot::Btn::eAction), Step::Until(Thrown(Throwing::eCarries), 1), Step::Press(Bot::Btn::eUp)});
        }
    }
    return lines;
}

Facts TakeThrowable::ExpectedResult() const
{
    Facts changes = {Thrown(Throwing::eCarries), Thrown(Throwing::eGiven)};
    for (s32 number = 1; number <= mGiver.mGives; number++)
    {
        changes.push_back(CarriesSoMany(static_cast<u32>(number)));
    }
    return changes;
}

std::string TakeThrowable::Text() const
{
    return mGiver.mLies ? mGiver.mAt >= 0 ? "Pick up what lies there" : "Pick up what falls there" : std::string("Take what ") + (mGiver.mSack ? "sack#" : "machine#") + std::to_string(mGiver.mId) + " gives";
}

void TakeThrowable::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Giver& giver : view.Givers())
    {
        offers.Add<TakeThrowable>(giver);
    }
}

} // namespace BotCore

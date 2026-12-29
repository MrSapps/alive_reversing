#include "Owner.hpp"
#include <algorithm>
#include <numeric>

// The goals that were given up for now: why, in which world, from how far off, and when each is tried again: in another world, or from much nearer.
namespace BotCore {

static const s32 kNearerBy = 4; // search: a quarter of the way less is nearer
static const s32 kParkedAgain = 3; // search: a goal put off that often since the last one that was reached waits for the next that is

// What the world is now, apart from where Abe stands: a Slig's calm, a switch, who listens or follows, who is dead or rescued
Facts Owner::WorldOf(const WorldView& view)
{
    Facts world;
    for (const Fact& fact : view.Now().Facts())
    {
        if (KindOf(fact) != FactKind::eAt && KindOf(fact) != FactKind::eIn && KindOf(fact) != FactKind::eThrough)
        {
            world.push_back(fact);
        }
    }
    return world;
}

// How far off the Mudokon of a goal is by the map's way to where it hears him (-1: no way, or it is no Mudokon's goal)
s32 Owner::FramesTo(const WorldView& view, const Fact& goal)
{
    const Cell here = view.CellOf(Who::Abe());
    for (const Mudokon& mud : view.Mudokons())
    {
        if (KindOf(goal) == FactKind::eRescued && mud.mId == IdOf(goal) && !mud.mTalkCells.empty() && here >= 0)
        {
            // (by the map alone, not by what the Runner in hand has learned of its ways: two of them would not be held against each other)
            const std::vector<s32> dear = view.DearEdges();
            view.SetDearEdges({});
            const std::vector<s32> way = view.WayEdges(here, mud.mTalkCells[0]);
            view.SetDearEdges(dear);
            // (the frames alone, without what the map adds for a shut trap door or doves on it: that orders ways. A goal is only weighed when it has a plan, and that plan opens it)
            const auto frames = [&view](s32 sum, s32 edge) { return sum + view.Map().Edges()[static_cast<std::size_t>(edge)].mCost; };
            return here == mud.mTalkCells[0] ? 0 : way.empty() ? -1 : std::accumulate(way.begin(), way.end(), 0, frames);
        }
    }
    return -1;
}

static const s32 kNoWayYet = 100000; // search: a Mudokon the map has no way to now comes after those it has one to

// Of the goals of one line the nearest comes first, whatever its plan costs: a way through the whole path does not get past what lies on it. Whoever sets off a rain of
// rocks when it is through comes after all the others, those with no way yet too: from then on the way to them may be the end of him
s32 Owner::FarOff(const WorldView& view, const Goal& goal)
{
    const s32 frames = FramesTo(view, goal.mFact);
    const auto mud = std::find_if(view.Mudokons().begin(), view.Mudokons().end(), [&goal](const Mudokon& m) { return Rescued(m.mId) == goal.mFact; });
    const s32 last = mud != view.Mudokons().end() && mud->mSetsOffRocks ? 2 * kNoWayYet : 0;
    return KindOf(goal.mFact) != FactKind::eRescued ? 0 : last + (frames < 0 ? kNoWayYet : frames);
}

const Owner::Parked* Owner::NearerNow(const WorldView& view) const
{
    for (const Parked& parked : mParked)
    {
        const auto nearest = mNearestGivenUp.find(parked.mGoal);
        const s32 now = FramesTo(view, parked.mGoal.mFact);
        if (mExitGoal && now >= 0 && (nearest == mNearestGivenUp.end() || now * kNearerBy < nearest->second * (kNearerBy - 1)))
        {
            return &parked;
        }
    }
    return nullptr;
}

// The way out waits: the goal is planned again from here
void Owner::TurnBackFor(const Parked& parked)
{
    const Goal goal = parked.mGoal;
    mPort.Log("[core] nearer to " + FactText(goal.mFact) + " now than when it was given up: tried again from here");
    Unpark([&goal](const Goal& g) { return g == goal; });
    mTimesParked.erase(goal);
    mExits.insert(mExits.begin(), mExit);
    mExitGoal = false;
    mCurrent.reset();
}

// A goal not parked, or parked in another world than this: the facts it was parked on are other than they were (no timer)
bool Owner::Eligible(const Goal& goal, const WorldView& view) const
{
    const auto times = mTimesParked.find(goal);
    if (times != mTimesParked.end() && times->second >= kParkedAgain)
    {
        return false;
    }
    const Facts world = WorldOf(view);
    return std::none_of(mParked.begin(), mParked.end(), [&](const Parked& p) { return p.mGoal == goal && p.mWorld == world; });
}

void Owner::Unpark(const std::function<bool(const Goal&)>& done)
{
    mParked.erase(std::remove_if(mParked.begin(), mParked.end(), [&done](const Parked& p) { return done(p.mGoal); }), mParked.end());
}

void Owner::Park(const Goal& goal, const std::string& reason, const WorldView& view)
{
    Unpark([&goal](const Goal& g) { return g == goal; });
    mParked.push_back({goal, reason, WorldOf(view)});
    if (const s32 frames = FramesTo(view, goal.mFact); frames >= 0)
    {
        const auto nearest = mNearestGivenUp.insert({goal, frames}).first;
        nearest->second = std::min(nearest->second, frames);
    }
    mTimesParked[goal]++;
    mPutOff++;
    mPort.Log("[core] goal " + FactText(goal.mFact) + " parked: " + reason);
}

} // namespace BotCore

#include "WayBack.hpp"
#include "View.hpp"
#include "../Bot/NavGraph.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kKept = 8; // search: the worlds kept, each some megabytes

s32 WayBack::PassageOf(const View& view, Cell before, Cell now, bool* blind)
{
    const auto goes = [&view](Cell from, Cell to) {
        const s32 frames = from == to ? 0 : view.WalkFrames(from, to);
        return frames >= 0 && !View::GoesThroughAThing(frames);
    };
    if (before < 0 || now < 0)
    {
        return -1;
    }
    // (the last of the way: it is the one he is shut in by. On a floor he can always turn round)
    const bool back = goes(now, before);
    const std::vector<s32> way = view.WayEdges(before, now);
    // (blind: there is a way back, but a well or a drop took him where he could not look first. Asked for only by who can tell the two apart)
    const auto last = std::find_if(way.rbegin(), way.rend(), [&](s32 at) {
        const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
        return back ? blind && (edge.mWell >= 0 || edge.mKind == Bot::EdgeKind::eFall) : edge.mKind != Bot::EdgeKind::eWalk && !goes(edge.mTo, edge.mFrom);
    });
    if (blind)
    {
        *blind = back;
    }
    return last == way.rend() ? -1 : *last;
}

void WayBack::Note(const View& view, Cell before, Cell now, const std::string& action, const std::function<Bot::Checkpoint()>& world)
{
    bool blind = false;
    const s32 edge = PassageOf(view, before, now, &blind);
    if (!mPassages.empty() && mPassages.back().mAction.empty())
    {
        mPassages.back().mAction = action; // (the first after the door)
    }
    if (edge >= 0)
    {
        mPassages.push_back({edge, blind, action, world()});
        if (mPassages.size() > kKept)
        {
            mPassages.erase(mPassages.begin()); // (the way he came long ago)
        }
    }
}

static const s32 kOwedAtMost = 3; // search: how often he is put back for creatures on one path before a passage is shut after all

bool WayBack::GoBack(BaseMap& map, Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, std::string& what)
{
    if (!Choose(nav, stoppedBy, what))
    {
        return false;
    }
    mLoaded.Load(map);
    mTaken++;
    return true;
}

bool WayBack::Choose(Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, std::string& what)
{
    // (nobody to owe: a passage with a way back is no trap, the one before it may be)
    const bool owes = !stoppedBy.empty() && mTimesOwed < kOwedAtMost;
    // (nor is a door he has done nothing beyond)
    while (!mPassages.empty() && ((!owes && mPassages.back().mBlind) || mPassages.back().mAction.empty()))
    {
        mPassages.pop_back();
    }
    if (mPassages.empty())
    {
        return false;
    }
    const s32 at = mPassages.back().mEdge;
    what = "door he came in by";
    if (at >= 0)
    {
        const Bot::NavEdge& edge = nav.Edges()[static_cast<std::size_t>(at)];
        const Bot::NavNode& from = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
        what = std::string(Bot::EdgeKindName(edge.mKind)) + " at " + std::to_string(from.mX) + "," + std::to_string(from.mY);
    }
    if (!owes)
    {
        nav.Shut(at);
        what += ", which is shut now";
    }
    else
    {
        // (each of them: two that hunt together are not dealt with by feeding one)
        for (const Never::Stopper& stopper : stoppedBy)
        {
            Never owed;
            owed.mAction = mPassages.back().mAction;
            owed.mStoppers = {stopper};
            mOwed.push_back(owed);
        }
        mTimesOwed++;
        what += ": " + mPassages.back().mAction + " owes " + std::to_string(stoppedBy.size()) + " that stopped him beyond it";
    }
    mLoaded = std::move(mPassages.back().mWorld);
    mPassages.pop_back();
    return true;
}

std::vector<Never> WayBack::Begin(BaseMap& map, const View& view)
{
    if (Bot::Checkpoint::CanSave(map))
    {
        Bot::Checkpoint door;
        door.Save(map);
        Begin(std::move(door));
    }
    return Owed(view);
}

std::vector<Never> WayBack::Owed(const View& view)
{
    for (Never& owed : mOwed)
    {
        Never::Stopper& stopper = owed.mStoppers[0];
        stopper.mScreen = stopper.mScreen < 0 ? view.ScreenOfCreature(stopper.mTlv) : stopper.mScreen;
        owed.mStopperId = NumberOfGuids({stopper.mTlv});
    }
    return mOwed;
}

bool WayBack::Loading(BaseMap& map, bool betweenFrames)
{
    return mLoaded.Loading(map, betweenFrames);
}

} // namespace BotCore

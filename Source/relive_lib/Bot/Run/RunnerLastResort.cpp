#include "Runner.hpp"
#include "WayBack.hpp"
#include "Widen.hpp"
#include <algorithm>

// A way that passes and leaves him where every way on that is known is the end of him, at every moment that was looked at. The look asks few starts, so it may be wrong
// (rooms are won that way), but it comes after everything else the action can do: all its ways from later starts too.
namespace BotCore {

// The ways go on at the next width, and this one is kept for when they have all failed (false: it was the widest, or it is that last resort)
bool Runner::PutsItOff(const Action& action)
{
    if (action.WaitsThere() || mStage + 1 >= Widen::Stages())
    {
        return false;
    }
    mLastResorts.insert({action.Text(), {mVariant, mStage, DearEdges()}}); // (the first of them stays)
    mAsk.Log("[core] after " + action.Text() + " every way on is the end of him, at no moment another: put off, its ways from later starts first");
    mLater = 0;
    mMoments = 0;
    NextVariant(0, mVariant + 1);
    ++mStage;
    return true;
}

// Everything else has failed: the way that was put off is played after all
bool Runner::TakesTheLastResort(const Action& action)
{
    const auto last = mLastResorts.find(action.Text());
    if (last == mLastResorts.end())
    {
        return false;
    }
    mAsk.Log("[core] " + action.Text() + ": nothing else is left, the way that was put off is played");
    mVariant = last->second.mVariant;
    mStage = last->second.mStage;
    // (it is that way only among the ways it had then: what was dear to it since would make another one of it)
    const std::vector<s32>& then = last->second.mDear;
    for (DearEdge& dear : mDearEdges)
    {
        if (dear.mInForce && std::find(then.begin(), then.end(), dear.mEdge) == then.end())
        {
            dear.mInForce = false;
            dear.mGoneRound.push_back(action.Text());
        }
    }
    mLater = 0;
    mMoments = 0;
    mCloseUp = -1;
    mNoWayOnAsked = true;
    mLastResorts.erase(last);
    return true;
}

// The way of the line in hand holds an edge he can not go back over (a drop, a well): that edge, else -1
s32 Runner::OneWayEdge(const Action& action, const WorldView& view)
{
    Place place;
    const Cell here = view.CellOf(Who::Abe());
    const bool goes = action.WhoDoes().mKind == Who::Kind::eAbe && action.Destination(place) && !action.WaitsThere() && !TurnsASwitch(action) && !mAsk.OnlyLooks();
    const Cell end = goes && here >= 0 ? action.EndCell(view, mVariant) : -1;
    if (end < 0 || end == here)
    {
        return -1;
    }
    const auto known = mOneWay.find({here, end});
    return known != mOneWay.end() ? known->second : mOneWay[{here, end}] = WayBack::PassageOf(view, here, end);
}

// The line in hand ends beyond a well. What would be the end of him there is not left to be asked again from where he stands then: he can not look first, nor turn round. (Off a ledge he
// sees who is below, and rooms are won by going down to them: the return to Rupture Farms, path 7, Mudomo's vault, path 4)
bool Runner::IsPastAWell(const WorldView& view) const
{
    bool blind = false;
    const s32 edge = mChainWho == Who::Abe() ? WayBack::PassageOf(view, view.CellOf(Who::Abe()), mChainCell, &blind) : -1;
    return edge >= 0 && view.Map().Edges()[static_cast<std::size_t>(edge)].mWell >= 0;
}

// One that slept as the line began ended him: his steps woke it
static bool WokeOne(const WorldView& view, const Bot::Answer& then)
{
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&then](const Hunter& hunter) {
        return hunter.mAsleep && std::any_of(then.mStops.begin(), then.mStops.end(), [&hunter](const Bot::Answer::Stop& stop) { return stop.mByTlv == hunter.mGuid; });
    });
}

// Beyond such an edge every way on is the end of him: softer steps where somebody woke, then another way there comes first, without that edge, then every other action that is of use. With nothing else left it is played all the
// same (BeginStep): the look asks few starts, so it may be wrong
bool Runner::GoesAnotherWayFirst(const Action& action, const Bot::Answer& then, const WorldView& view)
{
    const s32 edge = mChainAction ? -1 : OneWayEdge(action, view);
    if (edge < 0)
    {
        return false;
    }
    NoteStoppers(then, view);
    mLastResorts.insert({action.Text(), {mVariant, mStage, DearEdges()}}); // (the first of them stays)
    mLater = 0;
    mMoments = 0;
    if (WokeOne(view, then) && NextVariant(mVariant + 1, mLines.Of(action, view).size()))
    {
        mAsk.Log("[core] after " + action.Text() + " one that slept until he came ends him: the next gait");
        return true;
    }
    // (the ways without it have been asked already where it is let go for this one: once round is enough)
    const bool wentRound = std::any_of(mDearEdges.begin(), mDearEdges.end(), [&](const DearEdge& dear) { return dear.mEdge == edge && std::find(dear.mGoneRound.begin(), dear.mGoneRound.end(), action.Text()) != dear.mGoneRound.end(); });
    if (!wentRound)
    {
        mDearEdges.push_back({edge, mStoppers.empty() ? Never::Stopper() : mStoppers.front(), false, {}});
    }
    if (!wentRound && AnotherWay(action, view))
    {
        return true;
    }
    mAsk.Log("[core] after " + action.Text() + " there is no way back and every way on is the end of him: the other actions come first");
    mBehindTheOthers.insert(action.Text());
    SayNever(action, then, true);
    return true;
}

} // namespace BotCore

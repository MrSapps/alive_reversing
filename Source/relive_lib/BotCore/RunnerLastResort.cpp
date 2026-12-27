#include "Runner.hpp"
#include "Widen.hpp"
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
    mLastResorts.insert({action.Text(), {mVariant, mStage}}); // (the first of them stays)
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
    mVariant = last->second.first;
    mStage = last->second.second;
    mLater = 0;
    mMoments = 0;
    mCloseUp = -1;
    mNoWayOnAsked = true;
    mLastResorts.erase(last);
    return true;
}

} // namespace BotCore

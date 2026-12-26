#include "Runner.hpp"
#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>

// A line whose end is a matter of the moment is begun later, some times over, and one that was seen to pass from a stop is looked for frame by frame.
namespace BotCore {

static const s32 kMomentsTried = 12; // search: how often a line is begun later
static const s32 kMomentStep = 24; // search: turns between the beginnings of a line when what comes after it is a matter of the moment

// The start of the next of those, after this one (0: that was the last)
s32 Runner::NextMoment(s32 start)
{
    if (mMoments >= kMomentsTried)
    {
        return 0;
    }
    mMoments++;
    return start + kMomentStep;
}

// No line gets past from a later moment: the next one is asked (what stops it comes and goes); after the last it is asked from the first on again, and what comes
// after it then is asked from where he stands. False when it was no later one
bool Runner::NoLaterMoment()
{
    // (it was seen to pass from here at one start, and he is a frame or two later here than the look-ahead was: every start around that one first)
    if (mSeenAt >= 0 && !mFrameByFrame)
    {
        mFrameByFrame = true;
        return true;
    }
    mFrameByFrame = false;
    mSeenAt = -1;
    const bool later = mLater > 0;
    mMoments += later ? 1 : 0;
    mLater = later && mMoments < kMomentsTried ? mLater + kMomentStep : 0;
    return later;
}

static const s32 kFramesAround = 8; // search: to each side of the start it was seen to pass at

Bot::Starts Runner::LaterStarts() const
{
    if (mFrameByFrame)
    {
        return {std::max(0, mSeenAt - kFramesAround), mSeenAt + kFramesAround, 1, 1};
    }
    Bot::Starts starts = Widen::StartsOf(0);
    starts.mFirst += mLater;
    starts.mLast += mLater;
    return starts;
}

// What is asked where a line has ended: the ways on from there, always (a switch is turned for good), or when a Slig is after him there (played on with it, or only
// when a hunter is with him: WayOnFromHere)
std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> Runner::WayOnFromTheEnd(bool always, bool playedOn, bool whenHunted)
{
    return [this, always, playedOn, whenHunted](const Bot::Answer* answer) {
        mWayOn = answer ? std::move(mWayOn) : always || SomebodyIsAfterHim() ? WayOnFromHere(playedOn, whenHunted) : nullptr;
        return mWayOn ? mWayOn->Next(answer) : nullptr;
    };
}

// Every way on from the switch is the end of him, at no moment another: another way of turning it may leave him elsewhere, and a lever is pulled from its other side
// too, out of the way of what the pull lets loose
bool Runner::DoesItOtherwise(const Action& action, const View& view)
{
    const bool way = !mChainAction && NextVariant(mVariant + 1, action.Do(view).size());
    if (!way && !BarCell(action, view, mChainAction ? mChainCell : mAtCell))
    {
        return false;
    }
    mLater = 0;
    mMoments = 0;
    way ? mAsk.Log("[core] " + action.Text() + ": another way of it") : void();
    return true;
}

} // namespace BotCore

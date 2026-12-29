#include "WayBack.hpp"
#include <algorithm>
#include <utility>

// The last line that was played is taken back: after his end, and where it left him alive with nothing to do.
namespace BotCore {

// The world from before that line is the one to load, and the line is a never from where he stood, under each of those (with none: for good). False when no such world is kept
bool WayBack::TakeBackTheLine(const std::vector<Never::Stopper>& under)
{
    const bool passage = !mLine.mHere && !mPassages.empty() && mPassages.back().mTook.mAction == mLine.mAction;
    if (mLine.mAction.empty() || !(mLine.mHere || passage))
    {
        return false;
    }
    Never never;
    never.mAction = mLine.mAction;
    never.mWayFrom = mLine.mFrom;
    for (std::size_t i = 0; i < std::max<std::size_t>(under.size(), 1); i++)
    {
        never.mStoppers = under.empty() ? std::vector<Never::Stopper>() : std::vector<Never::Stopper>{under[i]};
        mOwed.push_back(never);
    }
    mLoaded = passage ? std::move(mPassages.back().mWorld) : TakeLine();
    passage ? mPassages.pop_back() : void();
    mLine = {};
    return true;
}

static const s32 kWalledInAtMost = 3; // search: how often on one path a line is taken back for what walled him in

// Walled in is as dead. No passage is the trap, and since the last line began things that hurt have stopped his tries: that line took him where they are all there is.
// It is taken back as the line of his end is (ChooseAfterHisEnd), a never under each of them until one has changed
bool WayBack::ChooseWalledIn(const std::vector<Never::Stopper>& hurtBy, std::string& what)
{
    const bool passage = !mLine.mHere && !mPassages.empty() && mPassages.back().mTook.mAction == mLine.mAction;
    const u32 began = mLine.mHere ? mLine.mWorld.mFrame : passage ? mPassages.back().mWorld.mFrame : 0;
    std::vector<Never::Stopper> since;
    for (const Never::Stopper& by : hurtBy)
    {
        if (by.mHurts > 0 && by.mSaid > began && !by.IsNobody())
        {
            // (as it is known, without the state of the moment: it is keyed anew in the world he is put back to)
            Never::Stopper stopper;
            stopper.mType = by.mType;
            stopper.mGuid = by.mGuid;
            stopper.mTlv = by.mTlv;
            stopper.mSwitch = by.mSwitch;
            stopper.mHurts = 1;
            since.push_back(stopper);
        }
    }
    const std::string line = mLine.mAction;
    if (since.empty() || mWalledIn >= kWalledInAtMost || !TakeBackTheLine(since))
    {
        return false;
    }
    mWalledIn++;
    what = "last line, walled in by " + std::to_string(since.size()) + " that hurt: from there never " + line + " until one of them has changed";
    return true;
}

} // namespace BotCore

#include "PullLever.hpp"

namespace BotCore {

Facts PullLever::Changes() const
{
    Facts changes = {SwitchIs(mLever.mSwitch, mLever.mValueAfterPull)};
    for (const u32 thing : mLever.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

// Face it from where he stands (the side the game lets him pull from), press the action key, and the switch has the value the lever sets
Lines PullLever::Do(const View& view) const
{
    const Cell here = view.CellOf(mWho);
    bool faceLeft = false;
    for (const Lever::Stand& stand : mLever.mStands)
    {
        if (stand.mCell == here)
        {
            faceLeft = stand.mFaceLeft;
        }
    }
    return {{Step::Face(faceLeft), Step::Press(Bot::Btn::eAction), Step::Until(SwitchIs(mLever.mSwitch, mLever.mValueAfterPull))}};
}

std::string PullLever::Text() const
{
    return "Pull lever#" + std::to_string(mLever.mId);
}

void PullLever::Find(const View& view, Offers& offers)
{
    for (const Lever& lever : view.Levers())
    {
        offers.Add<PullLever>(Who::Abe(), lever);
        for (const Sligger& slig : view.Sligs())
        {
            if (slig.mDrivable)
            {
                offers.Add<PullLever>(Who::Slig(slig.mId), lever);
            }
        }
    }
}

} // namespace BotCore

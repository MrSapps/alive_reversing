#include "ShootBelow.hpp"

namespace BotCore {

Lines ShootBelow::Do(const View&) const
{
    const u32 off = mDrop.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight;
    Lines lines;
    for (const bool left : {!mDrop.mLeft, mDrop.mLeft})
    {
        // (it lets go of the way it walks as soon as it falls, and holds the way it is to face: held on, the first thing it does down there is a step more)
        const u32 turn = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
        lines.push_back({Step::MoveTo(mDrop.mEdge, Bot::Gait::eRun), Step::HoldUntil(off, SligFalls(mSligId)), Step::HoldUntil(turn, SligOnFloorOf(mSligId, mTargetCell)), Step::Face(left), Step::Press(Bot::Btn::eThrow), Step::Until(Dead(mTarget))});
    }
    return lines;
}

std::string ShootBelow::Text() const
{
    return "Drop with Slig#" + std::to_string(mSligId) + " and shoot Slig#" + std::to_string(mTarget);
}

void ShootBelow::Find(const View& view, Offers& offers)
{
    const std::vector<Drop> drops = Drops::Find(view.Map());
    for (const Sligger& held : view.Sligs())
    {
        for (const Sligger& target : view.Sligs())
        {
            if (!held.mDrivable || held.mFloorCell < 0 || target.mId == held.mId || !target.mAlive || target.mFloorCell < 0)
            {
                continue;
            }
            for (const Drop& drop : drops)
            {
                if (drop.mFrom == view.StretchOf(held.mFloorCell) && drop.mTo == view.StretchOf(target.mFloorCell))
                {
                    offers.Add<ShootBelow>(held.mId, target, drop);
                }
            }
        }
    }
}

} // namespace BotCore

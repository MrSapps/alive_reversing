#include "ShootBelow.hpp"

namespace BotCore {

Lines ShootBelow::Do(const View&) const
{
    const auto to = [](bool left) { return static_cast<u32>(left ? Bot::Btn::eLeft : Bot::Btn::eRight); };
    Lines lines;
    for (const bool left : {!mWay.back().mLeft, mWay.back().mLeft})
    {
        Line line;
        for (std::size_t i = 0; i < mWay.size(); i++)
        {
            // (it lets go of the way it walks as soon as it falls, and holds the way it is to face: held on, the first thing it does down there is a step more)
            const bool last = i + 1 == mWay.size();
            const Step falls = Step::HoldUntil(to(mWay[i].mLeft), SligFalls(mSligId));
            const Step stands = Step::HoldUntil(to(last ? left : mWay[i + 1].mLeft), SligOnFloorOf(mSligId, last ? mTargetCell : mWay[i].mLands));
            line.insert(line.end(), {Step::MoveTo(mWay[i].mEdge, Bot::Gait::eRun), falls, stands});
        }
        line.insert(line.end(), {Step::Face(left), Step::Press(Bot::Btn::eThrow), Step::Until(Dead(mTarget))});
        lines.push_back(line);
    }
    return lines;
}

std::string ShootBelow::Text() const
{
    return "Drop with Slig#" + std::to_string(mSligId) + " off cell " + std::to_string(mWay.front().mEdge) + " and shoot Slig#" + std::to_string(mTarget);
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
            for (const std::vector<Drop>& way : Drops::WaysDown(drops, view.StretchOf(held.mFloorCell), view.StretchOf(target.mFloorCell)))
            {
                offers.Add<ShootBelow>(held.mId, target, way);
            }
        }
    }
}

} // namespace BotCore

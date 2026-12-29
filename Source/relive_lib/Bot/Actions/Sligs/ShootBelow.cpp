#include "ShootBelow.hpp"

namespace BotCore {

// The Mudokons on the floor of the one it shoots, on that side of where it comes down
std::vector<u32> ShootBelow::InTheWay(const WorldView& view, bool left) const
{
    std::vector<u32> found;
    const Cell lands = mWay.back().mLands;
    for (const Mudokon& mud : view.Mudokons())
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mCell >= 0 && lands >= 0 && view.StretchOf(mud.mCell) == mWay.back().mTo)
        {
            const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
            if ((nodes[static_cast<std::size_t>(mud.mCell)].mX < nodes[static_cast<std::size_t>(lands)].mX) == left)
            {
                found.push_back(mud.mId);
            }
        }
    }
    return found;
}

Lines ShootBelow::InputToPerform(const WorldView& view) const
{
    const auto to = [](bool left) { return static_cast<u32>(left ? Bot::Btn::eLeft : Bot::Btn::eRight); };
    Lines lines, held;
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
        line.push_back(Step::Face(left));
        const std::vector<u32> inTheWay = InTheWay(view, left);
        if (!inTheWay.empty())
        {
            line.push_back(Step::Press(Bot::Btn::eSpeak7)); // ("look out")
        }
        Facts down;
        for (const u32 mud : inTheWay)
        {
            down.push_back(Ducks(mud));
            line.push_back(Step::Until(down.back()));
        }
        // (two of them one behind the other: the first takes the one shot. After all the ways with one the key is held, as in Shoot::Do)
        if (!down.empty())
        {
            held.push_back(line);
            held.back().insert(held.back().end(), {Step::HoldWhile(Bot::Btn::eThrow, down, Dead(mTarget)), Step::Until(Dead(mTarget)), Step::Until(SligOnFloorOf(mSligId, mTargetCell))});
        }
        line.insert(line.end(), {Step::Press(Bot::Btn::eThrow), Step::Until(Dead(mTarget)), Step::Until(SligOnFloorOf(mSligId, mTargetCell))}); // (and it stands again)
        lines.push_back(line);
    }
    lines.insert(lines.end(), held.begin(), held.end());
    return lines;
}

std::string ShootBelow::Text() const
{
    return "Drop with Slig#" + std::to_string(mSligId) + " off cell " + std::to_string(mWay.front().mEdge) + " and shoot Slig#" + std::to_string(mTarget);
}

void ShootBelow::Find(const WorldView& view, PossibleActions& offers)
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
                // (it walks to each end it steps off, as its Go does: a wall it can not pass on the floor between is no way of it)
                bool walks = true;
                for (std::size_t i = 0; i < way.size(); i++)
                {
                    const Cell from = i == 0 ? held.mFloorCell : way[i - 1].mLands;
                    walks = walks && view.ByWalksAlone(from, way[i].mEdge);
                }
                if (walks)
                {
                    offers.Add<ShootBelow>(held.mId, target, way);
                }
            }
        }
    }
}

} // namespace BotCore

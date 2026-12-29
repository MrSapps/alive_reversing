#include "Shoot.hpp"
#include "../../World/GameSide.hpp"
#include <algorithm>

namespace BotCore {

// The living Mudokons on the floor between the two cells
std::vector<u32> Shoot::Between(const WorldView& view, Cell from, Cell to) const
{
    const Bot::NavNode& a = view.Map().Nodes()[static_cast<std::size_t>(from)];
    const Bot::NavNode& b = view.Map().Nodes()[static_cast<std::size_t>(to)];
    std::vector<u32> found;
    for (const Mudokon& mud : view.Mudokons())
    {
        if (mud.mAlive && mud.mCell >= 0)
        {
            const Bot::NavNode& at = view.Map().Nodes()[static_cast<std::size_t>(mud.mCell)];
            if (at.mLine == b.mLine && at.mHalf == b.mHalf && at.mX >= std::min(a.mX, b.mX) && at.mX <= std::max(a.mX, b.mX))
            {
                found.push_back(mud.mId);
            }
        }
    }
    return found;
}

// Face where it is from where he stands, shoot, and the proof is its death
Lines Shoot::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Slig(mSligId));
    std::vector<std::pair<u32, Cell>> targets; // (the cell it stands in, or while it walks or its screen is not loaded the one of its floor)
    for (const Sligger& slig : view.Sligs())
    {
        targets.push_back({slig.mId, slig.mCell >= 0 ? slig.mCell : slig.mFloorCell});
    }
    for (const Hunter& hunter : view.Hunters())
    {
        targets.push_back({hunter.mId, hunter.mCell});
    }
    for (const auto& [id, there] : targets)
    {
        if (id == mTarget && there >= 0 && here >= 0)
        {
            const bool left = view.Map().Nodes()[static_cast<std::size_t>(there)].mX < view.Map().Nodes()[static_cast<std::size_t>(here)].mX;
            // (every line ends when it stands again: in its shot it is in no cell, and nothing is planned from there)
            const Step stands = Step::Until(SligOnFloorOf(mSligId, here));
            const Line shot = {Step::Face(left), Step::Press(Bot::Btn::eThrow), Step::Until(Dead(mTarget)), stands};
            const auto calledAndShot = [&](bool side) { return Line{Step::Press(Bot::Btn::eSpeak2), Step::Face(side), Step::HoldUntil(Bot::Btn::eThrow, Dead(mTarget)), stands}; };
            if (mCalled)
            {
                return {calledAndShot(left), calledAndShot(!left)};
            }
            const std::vector<u32> inTheWay = Between(view, here, there);
            if (inTheWay.empty())
            {
                // (where the shot does not reach, a hunter that hears the Slig is set on it: "here boy", and once it is there "get him"; whether it comes and kills the game says)
                // (a hunter the shot does not reach on its own floor, behind a wall, is called out as one of another floor is)
                // (the first shot only wakes a Slig that sleeps: the key is held until it is dead)
                Lines lines = mHunter ? Lines{shot, calledAndShot(left), calledAndShot(!left)} : Lines{shot, {Step::Face(left), Step::HoldUntil(Bot::Btn::eThrow, Dead(mTarget)), stands}};
                for (const Hunter& h : view.Hunters())
                {
                    if (!mHunter && !h.mEatsMeat && !h.mAsleep && h.mCell >= 0)
                    {
                        lines.push_back({Step::Press(Bot::Btn::eSpeak2), Step::Face(left), Step::Until(Heels(h.mId)), Step::Press(Bot::GameSide::Now().SligGetHimKey()), Step::Until(Dead(mTarget)), stands});
                    }
                }
                return lines;
            }
            // "look out" (the Slig's word for it), each of them seen to duck, the shot
            Line warned = {Step::Face(left), Step::Press(Bot::Btn::eSpeak7)};
            Facts down;
            for (const u32 mud : inTheWay)
            {
                down.push_back(Ducks(mud));
                warned.push_back(Step::Until(down.back()));
            }
            // (two of them one behind the other: the first takes the one shot. The key is held until the one behind it is dead, and let go when one of those in the way gets up. The
            // last of the ways)
            Line held = warned;
            held.insert(held.end(), {Step::HoldWhile(Bot::Btn::eThrow, down, Dead(mTarget)), Step::Until(Dead(mTarget)), stands});
            warned.insert(warned.end(), shot.begin() + 1, shot.end());
            return {warned, shot, held};
        }
    }
    return {};
}

std::string Shoot::Text() const
{
    return (mHunter ? "Shoot hunter#" : "Shoot Slig#") + std::to_string(mTarget) + " with Slig#" + std::to_string(mSligId);
}

void Shoot::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Sligger& held : view.Sligs())
    {
        if (!held.mDrivable)
        {
            continue;
        }
        for (const Sligger& target : view.Sligs())
        {
            if (target.mId != held.mId && target.mAlive && target.mFloorCell >= 0)
            {
                offers.Add<Shoot>(held.mId, target.mId, target.StopperKey());
            }
        }
        for (const Hunter& hunter : view.Hunters())
        {
            if (!hunter.mEatsMeat && hunter.mCell >= 0)
            {
                // (one on a floor it does not walk to is called to it, whatever lift or drop would bring the Slig there)
                const std::vector<Cell> from = view.CellsOf({PlaceKind::eShootFrom, hunter.mId});
                const bool walks = held.mFloorCell >= 0 && std::any_of(from.begin(), from.end(), [&](Cell cell) { return view.ByWalksAlone(held.mFloorCell, cell); });
                offers.Add<Shoot>(held.mId, hunter.mId, NumberOfGuid(hunter.mGuid), true, !walks);
            }
        }
    }
}

} // namespace BotCore

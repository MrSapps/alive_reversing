#include "Shoot.hpp"

namespace BotCore {

// Face where it is from where he stands, shoot, and the proof is its death
Lines Shoot::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Slig(mSligId));
    for (const Sligger& slig : view.Sligs())
    {
        // (the cell it stands in, or while it walks or its screen is not loaded the one of its floor)
        const Cell there = slig.mCell >= 0 ? slig.mCell : slig.mFloorCell;
        if (slig.mId == mTarget && there >= 0 && here >= 0)
        {
            const bool left = view.Map().Nodes()[static_cast<std::size_t>(there)].mX < view.Map().Nodes()[static_cast<std::size_t>(here)].mX;
            return {{Step::Face(left), Step::Press(Bot::Btn::eThrow), Step::Until(Dead(mTarget))}};
        }
    }
    return {};
}

std::string Shoot::Text() const
{
    return "Shoot Slig#" + std::to_string(mTarget) + " with Slig#" + std::to_string(mSligId);
}

void Shoot::Find(const View& view, Offers& offers)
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
    }
}

} // namespace BotCore

#include "Rescue.hpp"
#include "../../Moves/Line.hpp"

namespace BotCore {

Facts Rescue::Needs() const
{
    return {In(Who::Abe(), mChant), BirdsAt(mPortal), StandsBy(mMud, mPortal)};
}

// It is through, and the game sets its switch: an electric wall goes off, a door opens
Facts Rescue::Changes() const
{
    Facts changes = {Rescued(mMud)};
    if (mSwitch != 0)
    {
        changes.push_back(SwitchIs(mSwitch, 1));
    }
    for (const u32 thing : mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

Lines Rescue::Do(const View&) const
{
    return {{Step::HoldUntil(Bot::Btn::eChant, Rescued(mMud))}};
}

Facts Rescue::Keeps(const View&) const
{
    return {BirdsAt(mPortal)};
}

Facts Rescue::Ends(const View&) const
{
    return {Rescued(mMud)};
}

s32 Rescue::Cost(const Bot::NavGraph&) const
{
    return mChant.mKind == PlaceKind::eChantFar ? 2 * kRoughCost : kRoughCost;
}

std::string Rescue::Text() const
{
    return "Rescue Mudokon#" + std::to_string(mMud) + " via portal#" + std::to_string(mPortal) + (mChant.mKind == PlaceKind::eChantFar ? " from another floor" : "");
}

void Rescue::Find(const View& view, Offers& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const Portal& portal : view.Portals())
        {
            if (mud.mAlive && !mud.mRescuedNow)
            {
                offers.Add<Rescue>(mud, Place{PlaceKind::eChant, portal.mId});
                offers.Add<Rescue>(mud, Place{PlaceKind::eChantFar, portal.mId});
            }
        }
    }
}

} // namespace BotCore

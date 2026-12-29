#include "TakeOver.hpp"
#include <algorithm>

namespace BotCore {

// The chant, held until the game says the pad is the Slig's
Lines TakeOver::InputToPerform(const WorldView&) const
{
    return {{Step::HoldUntil(Bot::Btn::eChant, Holds(mId))}};
}

std::string TakeOver::Text() const
{
    return "Take over Slig#" + std::to_string(mId);
}

void TakeOver::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Sligger& slig : view.Sligs())
    {
        // (a sleeping one too: the chant wakes it, and the game says whether it is his then)
        if (slig.mAlive && !slig.mHeld)
        {
            std::vector<u32> others;
            for (const Sligger& other : view.Sligs())
            {
                if (other.mId != slig.mId)
                {
                    others.push_back(other.mId);
                }
            }
            // (nor a Glukkon that is on the screen: the game takes that one before any Slig)
            for (const Glukkon& glukkon : view.Glukkons().mAll)
            {
                others.push_back(glukkon.mId);
            }
            const bool byALever = std::any_of(view.Levers().begin(), view.Levers().end(), [&slig](const Lever& lever) { return lever.mSwitch == slig.mMadeBy; });
            offers.Add<TakeOver>(slig.mId, slig.StopperKey(), others, byALever ? slig.mMadeBy : 0);
        }
    }
}

// The key held until the pad is his again, then until the Slig is dead (the world sees it so only once the pad is his)
Lines Leave::InputToPerform(const WorldView&) const
{
    return {{Step::HoldUntil(Bot::Btn::eChant, Fact{Holds(mId).mKey, 0}), Step::Until(mComesAgain ? HeStands() : Dead(mId))}};
}

std::string Leave::Text() const
{
    return "Leave Slig#" + std::to_string(mId);
}

void Leave::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Sligger& slig : view.Sligs())
    {
        if (slig.mDrivable)
        {
            offers.Add<Leave>(slig.mId, slig.StopperKey(), slig.mBehind, slig.mComesAgain);
        }
    }
}

} // namespace BotCore

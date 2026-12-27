#include "KnockDown.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kGone = 300;       // search: turns for what is out to be gone before the sack is asked (it gives none while a piece is about)
static const s32 kSameFloor = 5;    // packing: the pixels the heights of one floor are apart over its screens
static const s32 kTooFar = 1536;    // search: further off than that from him a Paramite does not move (Paramite::VUpdate): it is not on its way to anything he does here

Lines KnockDown::Do(const View&) const
{
    return {{Step::Until(Thrown(Throwing::eGiven, false), kGone), Step::Press(Bot::Btn::eUp), Step::Until(Eats(mEater.mId))}};
}

std::string KnockDown::Text() const
{
    return "Knock down for Paramite#" + std::to_string(mEater.mId) + " what sack#" + std::to_string(mSack) + " gives";
}

// The floor under a ledge: the nearest below it, by its height (-1: there is none)
static s32 HeightBelow(const Bot::NavGraph& map, const Bot::NavNode& ledge)
{
    s32 below = -1;
    for (const Bot::NavNode& node : map.Nodes())
    {
        const bool under = !node.mRide && node.mHalf == ledge.mHalf && node.mY > ledge.mY + kSameFloor && std::abs(node.mX - ledge.mX) <= Bot::NavGraph::GridStep(ledge.mHalf);
        below = under && (below < 0 || node.mY < below) ? node.mY : below;
    }
    return below;
}

void KnockDown::Find(const View& view, Offers& offers)
{
    for (const Giver& giver : view.Givers())
    {
        if (!giver.mSack || giver.mLies || giver.mStands.empty())
        {
            continue;
        }
        const Bot::NavNode& ledge = view.Map().Nodes()[static_cast<std::size_t>(giver.mStands[0])];
        const s32 below = HeightBelow(view.Map(), ledge);
        for (const Target& target : view.Targets())
        {
            if (target.mEats && target.mHalf == ledge.mHalf && below >= 0 && std::abs(target.mY - below) <= kSameFloor && std::abs(target.mX - ledge.mX) <= kTooFar)
            {
                offers.Add<KnockDown>(giver.mId, target);
            }
        }
    }
}

} // namespace BotCore

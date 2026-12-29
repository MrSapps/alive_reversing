#include "KnockDown.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kGone = 300;       // search: turns for what is out to be gone before the sack is asked (it gives none while a piece is about)
static const s32 kSameFloor = 5;    // packing: the pixels the heights of one floor are apart over its screens
static const s32 kTooFar = 1536;    // search: further off than that from him a Paramite does not move (Paramite::VUpdate): it is not on its way to anything he does here

static const s32 kComesToRest = 150; // search: turns for what fell to lie still
static const s32 kTimesDearer = 6;   // search: dearer than to take it from the floor he stands on, from each cell there

Facts KnockDown::Preconditions() const
{
    if (mSack == 0)
    {
        return {Thrown(Throwing::eCarries, false), Thrown(Throwing::eGiven)};
    }
    Facts needs = {In(Who::Abe(), {PlaceKind::eGiver, mSack})};
    if (mGives > 0)
    {
        needs.insert(needs.end(), {Thrown(Throwing::eCarries, false), Thrown(Throwing::eGiven, false)});
    }
    return needs;
}

Facts KnockDown::ExpectedResult() const
{
    if (mGives == 0)
    {
        return {Changed(mEater.mStopKey), Thrown(Throwing::eGiven)};
    }
    Facts changes = ComesLater();
    changes.push_back(Thrown(Throwing::eLies));
    return changes;
}

// (he has it once he has gone to where it lies: that place the game shows when it is there)
Facts KnockDown::ComesLater() const
{
    Facts later;
    for (s32 number = 1; number <= mGives; number++)
    {
        later.push_back(CarriesSoMany(static_cast<u32>(number)));
    }
    mGives > 0 ? later.push_back(Thrown(Throwing::eCarries)) : void();
    return later;
}

s32 KnockDown::Cost(const Bot::NavGraph&) const
{
    return mGives > 0 ? kTimesDearer * kRoughCost : kRoughCost;
}

Lines KnockDown::InputToPerform(const WorldView&) const
{
    if (mSack == 0)
    {
        return {{Step::Until(Thrown(Throwing::eLies), kComesToRest)}};
    }
    return {{Step::Until(Thrown(Throwing::eGiven, false), kGone), Step::Press(Bot::Btn::eUp), mGives > 0 ? Step::Until(Thrown(Throwing::eLies), kComesToRest) : Step::Until(Eats(mEater.mId))}};
}

std::string KnockDown::Text() const
{
    if (mSack == 0)
    {
        return "Wait for what falls to lie still";
    }
    if (mGives > 0)
    {
        return "Knock down what sack#" + std::to_string(mSack) + " gives, wherever it falls";
    }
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

void KnockDown::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Giver& giver : view.Givers())
    {
        // (a sack he flew through has given already: it falls, and may come to lie elsewhere than about him)
        giver.mLies && giver.mAt < 0 ? offers.Add<KnockDown>(0u, giver.mGives) : void();
        if (!giver.mSack || giver.mLies || giver.mStands.empty())
        {
            continue;
        }
        offers.Add<KnockDown>(giver.mId, giver.mGives);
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

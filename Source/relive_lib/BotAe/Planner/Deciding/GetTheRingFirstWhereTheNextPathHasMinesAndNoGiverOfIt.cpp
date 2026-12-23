#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Leaving.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO: with no ring, a giver of it here and the way out into a path that has mines and no giver of its own: the ring
// is got first.
std::optional<bool> Bot::GetTheRingFirstWhereTheNextPathHasMinesAndNoGiverOfIt(Replanning& re, Leaving& leaving)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& rideOut = re.mRideOut;
    const Goap::Plan& endGame = re.mEndGame;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    const Goap::Plan& plan = *leaving.mPlan;

    // (AO: with no grenades, and a boom machine here: stocked up first. Zulag 3's doors 2 and 3 want them and have
    // none to be had safely on the way in: "Enter the door on the right and stock up on grenades", path 9's)
    // (and with no rocks, a sack of rocks hopped into off a floor's end here (Domain's RockSackThing), whose sack
    // never runs out: the Stock Yards' way back, path 4 on into path 3, whose own sack is back past its Slog and
    // whose bird portal has mines by it: "make sure to go back and reload your rock supply. You'll want 2 rocks
    // before you continue")
    // (and with fewer than such a sack gives, which it does only to one who has none: the one left spent first where
    // the plan has a use for it, and the sack hopped into again. The Stock Yards' way back: one of its two rocks
    // gone on the flying mines, he came into path 3 with one, and its bird portal wants two)
    // (up to what the sack gives at a time, which is all it can: it gives only while no rock is in his hands or out of
    // them (World::mThrowablesOut), so the rock it gave is picked up before it is hopped into again, and one in hand
    // is thrown down off the floor's end first, which helps only if that one is lost. "You'll want 2 rocks before you
    // continue": the sack's two. A hop with its rock still lying below gave nothing, and he hopped on for ever.)
    // (and, as a last resort, a plain sack of rocks, with none in hand)
    // (AO: with no ring, a giver of it here and the way out into a path not yet done that has mines and no giver of its
    // own: the ring got first, as it is kept over the paths of a level (Abe::VScreenChanged lets it go only between
    // levels). The Rupture Farms return's path 18 into path 16, the giver of 365 by the way out: "Get some more Spirit
    // Rings and return to clear that bomb out of the way", Mine#6022 by #6002, which nothing else there clears.)
    if (!mIsAe && !mWorld.mRing && !mWorld.mShrykull && !endGame.mFound && !rideOut.mFound && mKnow && mLevel.Level() == mAbe.mLevel)
    {
        const NavGraph& nav = mKnow->mNav;
        const DomainStep& last = domain.mSteps[actions[static_cast<std::size_t>(plan.mSteps.back())].mTag];
        const s32 dest = last.mKind == StepKind::eExit && last.mEdge >= 0 && last.mEdge < static_cast<s32>(nav.Exits().size()) ?
                             nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestPath : -1;
        const s32 destLevel = dest >= 0 ? nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestLevel : -1;
        const PathSummary* next = dest >= 0 && dest != mAbe.mPath && (destLevel < 0 || destLevel == mAbe.mLevel) ? mLevel.Summary(dest) : nullptr;
        const s32 fetchKey = (mAbe.mLevel * 1000 + mAbe.mPath) * 1000 + dest;
        bool giver = false;
        for (const Entity& e : mWorld.mEntities)
        {
            giver = giver || (e.mKind == EntityKind::eRingMud && !e.mGone && e.mInputs[0] == 1);
        }
        if (giver && next && next->WantsRingBrought() && mLevel.Mudokons(dest) > 0 &&
            (mRingFetches.count(fetchKey) == 0 || static_cast<s32>(mAbe.mFrame) - mRingFetches[fetchKey] < 5000))
        {
            const std::vector<Goap::Fact> ringOut{{Key::kRing, 1}, {Key::kExited, 1}};
            const Goap::Plan withRing = Goap::Planner::Find(domain.mStart, ringOut, actions);
            if (withRing.mFound && withRing.mSteps.size() > plan.mSteps.size() && withRing.mCost <= plan.mCost + 2000)
            {
                if (mRingFetches.count(fetchKey) == 0)
                {
                    mRingFetches[fetchKey] = static_cast<s32>(mAbe.mFrame);
                    Log("the ring got before leaving for path " + std::to_string(dest) + ", which has mines and no giver of it");
                }
                best = withRing;
                bestGoal = "Get the ring before leaving";
                bestGoalId = GoalId{};
                bestFacts = ringOut;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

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

#include "Replanning.hpp"
#include "Leaving.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// No goal has a plan: take the way out (after stocking up grenades, rocks or a ring where it needs them), or explore
// a switch (to be cut again: see the top).
std::optional<bool> Bot::DecideTheWayOutOrExplore(Replanning& re)
{
    BaseMap& map = re.mMap;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::string& misses = re.mMisses;
    const Goap::Plan& leave = re.mLeave;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    bool& missedSave = re.mMissedSave;
    const bool& keptOn = re.mKeptOn;
    s32& plansFound = re.mPlansFound;
    bool& errandOpen = re.mErrandOpen;

    if (!best.mFound)
    {
        const Goap::Plan& plan = leave;
        // (an errand open is no bar once a door into a path not yet been in has all it wants: NoWayOut)
        // AE, saving them all: in a side trip none of whose Mudokons can be had any more, and none saved in it, the trip is
        // given up from the save before he went in, not left from where he is. The Mudomo vault's path 15: its angry worker
        // given up after its drills had him, the way out from the floor of its bird portal is up a hoist a drill goes over
        // for good once the Fleeches are dead, 10,000 frames waited there.
        const s32 tripKey = mAbe.mLevel * 1000 + mAbe.mPath;
        if (mIsAe && SavesMudokons() && plan.mFound && mSideTrips.count(mAbe.mPath) != 0 && mTripsGivenUp.count(tripKey) == 0 &&
            mTripRescued.count(tripKey) != 0 && mTripRescued[tripKey] == mWorld.mRescued && missedSave &&
            GiveUpTrip(map, "none of its Mudokons can be had now"))
        {
            // (rewound: planned again from there on the next frame)
            return false;
        }
        if (plan.mFound && !plan.mSteps.empty() && (!errandOpen || mNewPathWanted == mAbe.mPath))
        {
            // The parts of this, in the order they run (what each is for: over each part):
            struct Part final
            {
                const char* mName;
                std::optional<bool> (Bot::*mAsk)(Replanning&, Leaving&);
            };
            static const Part kParts[] = {
                // AO, saving them: a way out planned on this visit whose last step is an exit into another level is noted
                // (ShutGoesBack).
                {"NoteThatAWayOutOfTheLevelWasPlanned", &Bot::NoteThatAWayOutOfTheLevelWasPlanned},
                // The way out is the plan: to end the game, to leave riding, or to leave the path.
                {"TakeTheWayOutAsThePlan", &Bot::TakeTheWayOutAsThePlan},
                // AO: with no ring, a giver of it here and the way out into a path that has mines and no giver of its own: the
                // ring is got first.
                {"GetTheRingFirstWhereTheNextPathHasMinesAndNoGiverOfIt", &Bot::GetTheRingFirstWhereTheNextPathHasMinesAndNoGiverOfIt},
                // Notes this path, forgets the stock-up of another, and whether stocking up here has killed him often.
                {"NoteWhereStockingUpHasKilledHim", &Bot::NoteWhereStockingUpHasKilledHim},
                // AO: with no grenades, a boom machine here is stocked up at first; with no rocks, a sack of rocks is hopped
                // into.
                {"StockUpGrenadesOrRocksBeforeLeaving", &Bot::StockUpGrenadesOrRocksBeforeLeaving},
                // AO: with no grenades, a boom machine kept from by a Slig asleep by it: the Slig is got rid of first, and the
                // stock-up comes after that.
                {"TakeOverTheSligAsleepByABoomMachineBeforeLeaving", &Bot::TakeOverTheSligAsleepByABoomMachineBeforeLeaving},
                // AO: with no rocks, where a sack of rocks is: a rock lying about on his screen or the next is picked up first.
                {"PickUpALooseRockBeforeLeavingWhereASackIs", &Bot::PickUpALooseRockBeforeLeavingWhereASackIs},
                // AO: with a rock in hand, a flying mine round the screen of the sack hopped into is blown up first.
                {"BlowUpTheFlyingMineByTheRockSackFirst", &Bot::BlowUpTheFlyingMineByTheRockSackFirst},
            };
            Leaving leaving{re, &plan};
            for (const Part& part : kParts)
            {
                if (const std::optional<bool> done = (this->*part.mAsk)(re, leaving))
                {
                    return *done;
                }
            }
        }
        else
        {
            const s32 decided = NoWayOut(domain, actions, plan, errandOpen, plansFound, best, bestGoal, bestGoalId, bestFacts, misses, missedSave);
            if (decided >= 0)
            {
                return decided != 0;
            }
        }
    }
    else if (!keptOn)
    {
        mExploring = 0;
    }
    return std::nullopt;
}

} // namespace BotAe


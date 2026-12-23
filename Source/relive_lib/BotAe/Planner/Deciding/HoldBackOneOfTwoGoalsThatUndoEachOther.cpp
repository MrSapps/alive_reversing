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
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO, saving them: two goals whose plans undo each other, set out on by turns with nothing changed: one is held back
// until something changes, then given up.
std::optional<bool> Bot::HoldBackOneOfTwoGoalsThatUndoEachOther(Replanning& re)
{
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;

    // (AE, saving them: a Mudokon goal set out on kGoalStartsMax times with not one Mudokon saved meanwhile is given
    // up on in this path, and the next is gone for: it does not come of what is done for it. The Mines' path 5: "Save
    // Mudokon#9000" set out on 943 times in 790,000 frames, each time cut off by the Slig at 3137 the alarm woke, and
    // the run never left the path. Fewer once one is given up there: the next is likely held up by the same.)
    // (FeeCo: nor once all that is left of it is the Mudokon's own rescue, he there: given up on as he led it, its death
    // was not gone back for. FeeCo's path 10, the blind #2008 "set out on 23 times", given up at 1987,880 by its portal,
    // led all the same, and it died, "a Mudokon given up on died (killed 1)", nec/smg35.)
    // (AO, saving them: two goals whose plans undo each other, set out on by turns from the same two cells with nothing changed:
    // put in order, the Save goal of the two held back until something has changed (the other done), and given up on in this
    // path if they come to it again after that. RuptureFarms' path 15 on seed 2: "Save Mudokon#18001" from 6634,791 (the fall
    // to 1174, where it has no plan) and "Stock up on grenades" from 6684,1174 (the hoist back up), 13,865 times each, a27s2.)
    if (!mIsAe && SavesMudokons())
    {
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        const u64 seen = PathEntrySeen();
        if (here != mGoalStartLogPath)
        {
            mGoalStartLog.clear();
            mGoalsHeld.clear();
            mGoalStartLogPath = here;
        }
        if (!mGoalsHeld.empty() && seen != mGoalsHeldSeen)
        {
            Log("something has changed: the " + std::to_string(mGoalsHeld.size()) + " goals held back are gone for again");
            mGoalsHeld.clear();
        }
        GoalStart start;
        start.mGoal = bestGoal;
        start.mId = bestGoalId;
        start.mNode = AbeNode();
        start.mSeen = seen;
        mGoalStartLog.push_back(start);
        if (mGoalStartLog.size() > 8)
        {
            mGoalStartLog.erase(mGoalStartLog.begin());
        }
        if (GoalsPingPong(mGoalStartLog))
        {
            const std::string other = mGoalStartLog[mGoalStartLog.size() - 2].mGoal;
            const std::string hold = GoalToHold(other, mGoalStartLog[mGoalStartLog.size() - 2].mId, bestGoal, bestGoalId);
            const std::string& sooner = hold == other ? bestGoal : other;
            if (hold.empty())
            {
                Log(other + " and " + bestGoal + " undo each other with nothing changed, and neither is a Mudokon's to hold back");
            }
            else if (!mGoalsOrdered.insert({here, hold}).second)
            {
                Log("giving up on " + hold + ": it and " + sooner + " undo each other again, with nothing changed");
                mGoalsGivenUp.insert({here, hold});
            }
            else
            {
                Log(hold + " and " + sooner + " undo each other with nothing changed: " + sooner + " first, the other held back until it is done");
                mGoalsHeld.insert({here, hold});
                mGoalsHeldSeen = seen;
            }
            mGoalStartLog.clear();
        }
    }
    return std::nullopt;
}

} // namespace BotAe

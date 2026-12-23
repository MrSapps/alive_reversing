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
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Sligs/Hide.hpp"
#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../BotHelpers.hpp"
#include "../../World/NavGraphHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "UpdateNotes.hpp"

namespace Bot {

// When the count of Mudokons killed or rescued has changed: say so, and let what a rescue changes (saves, given-up
// ways, side trips) take it.
void Bot::NoteRescuesAndKillsOfMudokons()
{
    if (mWorld.mKilled != mLastKilled || mWorld.mRescued != mLastRescued)
    {
        Log("Mudokons: rescued " + std::to_string(mWorld.mRescued) + " killed " + std::to_string(mWorld.mKilled));
        const s32 tripKey = mAbe.mLevel * 1000 + mAbe.mPath;
        if (mWorld.mRescued > mLastRescued && !mMudGiveUps.empty())
        {
            for (const std::string& action : mMudGiveUps)
            {
                mFailedActions.erase(action);
                mActionDeaths.erase(action);
                mActionMudDeaths.erase(action);
                mMudRetried.insert(action);
                Log(action + ", given up for the Mudokons killed at it, is tried once more: what killed them may be over");
            }
            mMudGiveUps.clear();
        }
        if (mWorld.mKilled > mLastKilled)
        {
            mKillFrame = mAbe.mFrame;
        }
        mLastKilled = mWorld.mKilled;
        mLastRescued = mWorld.mRescued;
    }
}

} // namespace Bot

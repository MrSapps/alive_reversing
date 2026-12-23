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

namespace BotAe {

// When the count of Mudokons killed or rescued has changed: say so, and let what a rescue changes (saves, given-up
// ways, side trips) take it.
void Bot::NoteRescuesAndKillsOfMudokons()
{
    if (mWorld.mKilled != mLastKilled || mWorld.mRescued != mLastRescued)
    {
        Log("Mudokons: rescued " + std::to_string(mWorld.mRescued) + " killed " + std::to_string(mWorld.mKilled));
        // (AE, saving them, Brewery path 20, Zulag 13: a save soon after a rescue. The ones shut away by its slam doors
        // gone for after it, he was shut in by the foot switches the ones following stepped on, stuck, and back to the
        // newest save before the rescue: the start of the path, the 3 saved lost, sy/runs/a_sw.)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mPath == 20 && mWorld.mRescued > mLastRescued && mWorld.mKilled == mLastKilled)
        {
            SaveSoon(150);
        }
        // (AE, saving them, the Brewery: a Mudokon saved is something new, so the uses done over and over in this path count
        // from nought again, and one given up for that is let in again. Zulag 9's path 17: Lever#6002 sw175 for the well up,
        // pulled once a trip, given up on the 6th, and after #2011 #1005 was "can't be had", stuck at 462,2020, s22/brew/z9h84)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery && mWorld.mRescued > mLastRescued)
        {
            const std::string prefix = std::to_string(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + " ";
            for (auto it = mUsesDone.begin(); it != mUsesDone.end();)
            {
                if (it->first.rfind(prefix, 0) != 0)
                {
                    ++it;
                    continue;
                }
                const std::string action = it->first.substr(prefix.size());
                if (it->second >= 6 && mFailedTotal[action] == 6)
                {
                    Log("a Mudokon saved: " + action + " no longer given up for being done over and over");
                    mFailedActions.erase(action);
                    mFailedTotal.erase(action);
                    mFailedWhere.erase(action);
                }
                it = mUsesDone.erase(it);
            }
        }
        // (AE, saving them: a side trip that has saved more than ever before in it starts its deaths over. Given up, it goes back
        // to before he went in, and those saved go with it: the Barracks' path 5, Secret 19's pair saved and then 15 deaths
        // on the hops back by the flying mines, given up at f=480,000 or so in full run smg11, the pair and #14000 lost.)
        const s32 tripKey = mAbe.mLevel * 1000 + mAbe.mPath;
        if (mIsAe && SavesMudokons() && mSideTrips.count(mAbe.mPath) != 0 && mTripsGivenUp.count(tripKey) == 0)
        {
            const auto best = mTripBestRescued.find(tripKey);
            const auto came = mTripRescued.find(tripKey);
            const s32 was = best != mTripBestRescued.end() ? best->second : came != mTripRescued.end() ? came->second : mWorld.mRescued;
            if (mWorld.mRescued > was || best == mTripBestRescued.end())
            {
                if (mWorld.mRescued > was && mTripDeaths[tripKey] > 0)
                {
                    Log("path " + std::to_string(mAbe.mPath) + " is a side trip that has saved " + std::to_string(mWorld.mRescued) + ": its " + std::to_string(mTripDeaths[tripKey]) + " deaths start over");
                    mTripDeaths[tripKey] = 0;
                }
                mTripBestRescued[tripKey] = mWorld.mRescued;
            }
        }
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

} // namespace BotAe

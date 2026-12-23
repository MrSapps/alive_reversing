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

// A rewind was asked for: carry on loading the checkpoint; once it is loaded, take the notes of the gates, lifts and
// locks as it had them and start the task over.
bool Bot::RestoreAfterARewind(BaseMap& map, bool betweenFrames)
{
    if (mRestoring)
    {
        if (mCheckpoints.back().mCheckpoint.Loading(map, betweenFrames))
        {
            return true;
        }
        mRestoring = false;
        // (the gates taken for gone for good are as they were when the checkpoint was made: one that opened
        // after it is shut again, one that was gone by then is gone. Bonewerkz' Executive Office: gone back to
        // before a lever, Director Phleg walked into the slam door that lever opens, over and over. FeeCo's
        // Executive Offices: all of them forgotten, the lever whose switch puts itself back was pulled again
        // after every death.)
        mWorld.mGatesGone = mCheckpoints.back().mGatesGone;
        // (AE, saving them: and the lifts' places as the save had them. One ridden down and put back by the game was still
        // taken for down, and nothing got down without it: Brewery's path 6, every action "a lift is away".)
        if (SavesMudokons())
        {
            mWorld.mLiftsSeen = LiftsAfterRewind(mCheckpoints.back().mLiftsSeen);
        }
        // (and the slap locks taken for slapped: one slapped after the save is whole again. The second Mudomo
        // vault: back before its two locks, he went to the door they open and stood there for good.)
        mWorld.mLocksSlapped = mCheckpoints.back().mLocksSlapped;
        // The task starts over from the world as it was
        mPilotActive = false;
        mReflex.reset();
        if (mAuto)
        {
            mTask.reset();
        }
        mLastPrimFailed.clear();
        mLastPrimNoReaction = false;
    }

    return false;
}

// Between two frames of the game there is nothing to read: a movie is skipped, as a player who has seen it does, and
// the frame is over.
bool Bot::SkipAMovieBetweenFrames(BaseMap& map, bool betweenFrames)
{
    if (!betweenFrames)
    {
        // A movie: skipped, as a player who has seen it does (a tap, so the button is seen to go down)
        if (mAuto && mState == BotState::eRunning && map.GetActiveModal())
        {
            mSkipPulse = !mSkipPulse;
            Input().mAutomationInput = mSkipPulse ? static_cast<u32>(InputCommands::eUnPause_OrConfirm) : 0;
            if (mInputsStarted)
            {
                mInputs.push_back(Input().mAutomationInput | kModalInput);
            }
        }
        return true;
    }

    return false;
}

} // namespace BotAe

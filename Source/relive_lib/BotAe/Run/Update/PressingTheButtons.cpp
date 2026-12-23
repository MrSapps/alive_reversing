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

// The buttons for this frame: the move under way is stepped (held still for a motion detector, or let go on a screen
// change).
void Bot::StepThePilot()
{
    mBits = 0;
    if (mWorld.mBeams.empty())
    {
        mBeamRolling = false;
    }
    if (mPilotActive && mAuto && mAbe.mFrame > mGreeterDashUntil && BeamHolds())
    {
        // (nothing held: walking he stops at the next cell, still he stays still)
        mBeamHeld++;
        if (mBeamHeld == 60)
        {
            Log("keeping still for a motion detector, doing " + mPilot.Current().Text());
        }
        if (BeamRoll())
        {
            mBeamHeld = 0;
            mPilotResult = mPilot.Step(mAbe, mBits);
        }
        else if (mBeamHeld > 900)
        {
            // No move fits between its passes here: what was being done has failed
            Log("the motion detector leaves no time to get on");
            mBeamHeld = 0;
            mPilotActive = false;
            mPilotResult = PilotStatus::eFailed;
            if (mPilotForTask)
            {
                mLastPrimFailed = "a motion detector leaves no time to get on";
                mLastPrimNoReaction = false;
            }
        }
    }
    else if (mPilotActive)
    {
        mBeamHeld = 0;
        mPilotResult = mPilot.Step(mAbe, mBits);
        // (AO: let go while the camera changes, for a dash that wants him standing on the next screen. Run on through the
        // change into the Scrabs' nest's camera 11, he stopped at 7483 for the hoist with the Scrab after him a few frames
        // too near; come onto the screen standing at 7433 and on from there, the Scrab held up at the end of its floor at
        // 6783 and he was up the hoist first. "Keep running to the next room and jump to the ledge.")
        if (mLetGoOnScreenChange && !mIsAe && mAbe.mTransition && !mAbe.mRiding && mPilotResult == PilotStatus::eRunning)
        {
            mBits = 0;
        }
        if (mPilotResult != PilotStatus::eRunning)
        {
            mPilotActive = false;
            mBits = 0;
            if (mPilotForTask && mPilotResult == PilotStatus::eFailed)
            {
                mLastPrimFailed = mPilot.Why();
                mLastPrimNoReaction = mPilot.NoReaction();
            }
        }
    }
}

// Nothing is being done: think what to do (if that took a rewind, the frame is over), and the first buttons go in
// this frame.
bool Bot::ThinkWhenNothingIsBeingDone(BaseMap& map)
{
    if (mState == BotState::eRunning && !mPilotActive && mKnow)
    {
        Think(map);
        if (mRestoring)
        {
            Input().mAutomationInput = 0;
            return true;
        }
        if (mPilotActive && mAuto && BeamHolds())
        {
        }
        else if (mPilotActive)
        {
            // The new Prim's first buttons go in this frame
            mPilotResult = mPilot.Step(mAbe, mBits);
            if (mPilotResult != PilotStatus::eRunning)
            {
                mPilotActive = false;
                mBits = 0;
                if (mPilotResult == PilotStatus::eFailed)
                {
                    mLastPrimFailed = mPilot.Why();
                    mLastPrimNoReaction = mPilot.NoReaction();
                }
            }
        }
    }

    return false;
}

// What the buttons did is checked, and they go in for the game, and into the record of the run.
void Bot::PutTheButtonsIn()
{
    CheckEffects();
    // Only while it is playing (and once more to let go), so a script's own hold isn't overwritten
    const bool driving = mPilotActive || mState == BotState::eRunning;
    if (driving || mWasDriving)
    {
        Input().mAutomationInput = mBits;
    }
    mWasDriving = driving;
    if (mState == BotState::eRunning)
    {
        if (!mInputsStarted)
        {
            mInputsStarted = true;
            mInputsStartFrame = mAbe.mFrame;
        }
        mInputs.push_back(mBits);
    }
}

} // namespace BotAe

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

// For each Scrab: whether it jumps over gaps, how fast it goes, how long it stands at the ends of its beat, and so
// where its beat is.
void Bot::LearnWhatTheScrabsDo()
{
    // On the floor of a Scrab that waits before it strikes, with nothing between: it has seen him
    if (mSeenByScrabAt > mAbe.mFrame)
    {
        // (the run was taken back to before then)
        mSeenByScrabAt = mAbe.mFrame;
    }
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        // (AO: one at a running jump, 100 + Motion_13_RunJumpBegin/14_RunJumpEnd, is after him over the gaps: the
        // Scrabs' nest's)
        // (over a gap at its height: a jump down off a ledge is no chase over gaps, the Scrabanian Temple's path 7)
        if (!mIsAe && !scrab.mPossessed && scrab.mId != 0)
        {
            if (scrab.mMotion == 113 && mScrabJumpFrom.count(scrab.mId) == 0)
            {
                mScrabJumpFrom[scrab.mId] = scrab.mY;
            }
            else if (scrab.mMotion != 113 && scrab.mMotion != 114)
            {
                const auto from = mScrabJumpFrom.find(scrab.mId);
                if (from != mScrabJumpFrom.end())
                {
                    if (std::abs(from->second - scrab.mY) <= 10)
                    {
                        mScrabJumpers.insert(scrab.mId);
                    }
                    mScrabJumpFrom.erase(from);
                }
            }
        }
        // (how long each has stood: at an end of its beat it stands for a time its TLV gives)
        // (Scrab.hpp: 0 stands. A shriek or a howl on the way is no stop.)
        // (and its pace: the steps of a walk are uneven, 1 to 4 pixels a frame in AO's, so over the frames it went)
        std::pair<s32, s32>& pace = mScrabPace[scrab.mId];
        const s32 went = std::abs(scrab.mX - pace.first);
        if (went > 0 && went < 20)
        {
            pace.second = pace.second == 0 ? went * 10 : (pace.second * 7 + went * 10) / 8;
        }
        pace.first = scrab.mX;
        std::pair<s32, u32>& still = mScrabStill[scrab.mId];
        if (still.first != scrab.mX || still.second > mAbe.mFrame || scrab.mMotion != 0)
        {
            // (seen to move: from now on its standing is timed)
            if (still.first != scrab.mX)
            {
                mScrabMoved.insert(scrab.mId);
            }
            still = {scrab.mX, 0};
        }
        else if (still.second == 0 && mScrabMoved.count(scrab.mId))
        {
            still.second = mAbe.mFrame;
        }
        else if (still.second != 0 && mAbe.mFrame - still.second == 8)
        {
            // (a stop on its beat, if it is not after him: where it gave up a chase is no end of it. Its beat
            // lies between the last two places it stopped at: one it has left for another, lured there, is
            // learnt again from its next two stops. Eight frames in: it stands for a frame or two after a
            // shriek on its way as well.)
            if (mSeenByScrabAt == 0 || mAbe.mFrame - mSeenByScrabAt > 330)
            {
                const auto beat = mScrabBeat.find(scrab.mId);
                if (beat == mScrabBeat.end())
                {
                    mScrabBeat[scrab.mId] = {scrab.mX, scrab.mX};
                }
                else if (std::abs(scrab.mX - beat->second.second) > 60)
                {
                    beat->second = {beat->second.second, scrab.mX};
                }
                else
                {
                    beat->second.second = scrab.mX;
                }
            }
        }
    }
}

} // namespace BotAe

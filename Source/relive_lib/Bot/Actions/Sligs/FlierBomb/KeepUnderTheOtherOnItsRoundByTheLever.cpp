#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace Bot {

// One on its round by the lever that faces it: kept out of its height until it has its back to it.
std::optional<TaskStep> FlierBombTask::KeepUnderTheOtherOnItsRoundByTheLever(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& foe = fly.mFoe;

    // (one on its round by the lever that faces it: kept out of its height, under it, until it has its back to
    // it; then on to the lever, which it is left alone for. Zulag 11: waited for at its height, the one on its
    // round over the lever at 1962,1200 shot it.)
    if (foe && lever && !orb && std::abs(foe->mY - lever->mY2) < 90 && foe->mFacingLeft == (bx < foe->mX))
    {
        TaskStep hangStep;
        if (FoeHangStep(fly, *foe, hangStep))
        {
            return hangStep;
        }
        // (AE, saving them, Zulag 2: #2005's on its way to #13000, the one on its round there hung facing it at 2058,341
        // with this one at 1980,328 over the tunnel's floor, no way under it: waited for 600 frames, let be, and gone on
        // into its sight, it was lost in every full run (c70_full, f_s20). A grenade at it from there instead, as kept on
        // from #13000 (from 80: from 2576,302 the grenade met it at 2493,311).)
                // (turned to face it, to throw)
        
        
        if (mFoeSaid != 5)
        {
            mFoeSaid = 5;
            bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " on its round by the lever faces it: under its height until it turns");
        }
        mState = FlierStage::eFindTheWay;
        mLegFrames = 0;
        // (that one held where it is: steered down to under it at 1980,328 it was on the floor there in
        // Motion_19_DownKnockback the whole time, and could never throw, f_z2a)
        
        return SteerTo(fly, bx, std::max(by, foe->mY + 70));
    }
    return std::nullopt;
}

} // namespace Bot

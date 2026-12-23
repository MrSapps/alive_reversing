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

namespace BotAe {

// Off every Slig's level now, the next leg is not begun while it leads onto the level of one that faces this way.
std::optional<TaskStep> FlierBombTask::WaitForASligsBackBeforeTheNextLeg(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& tx = fly.mTx;
    const s32& ty = fly.mTy;

    // Off every Slig's level now, the next leg is not begun while it leads onto the level of one that faces
    // this way: it waits where it is for its back
    if (!SeenAt(fly, by) && mHeld < 600)
    {
        bool onto = false;
        s32 first = 0;
        for (s32 k = 1; k <= 10 && !onto; k++)
        {
            onto = SeenAt(fly, by + (ty - by) * k / 10);
            first = k;
        }
        if (onto)
        {
            if (mHeld++ == 0)
            {
                bot.Log("a Slig faces this way on the level the way goes through: waiting at " + std::to_string(bx) + "," + std::to_string(by) + " for its back");
            }
            // (as near its level as it can wait unseen, less what it drifts: from far off the way through
            // that level takes longer than a Slig that walks a short beat has its back turned. The Barracks'
            // path 7: from 170 under, 60 frames, and the Slig at 837,620 was round again after 60)
            mSawFace = true;
            mBackWait = 0;
            const s32 near = first - 2;
            if (near >= 1 && std::abs(ty - by) * near / 10 >= 12)
            {
                return SteerTo(fly, bx + (tx - bx) * near / 10, by + (ty - by) * near / 10);
            }
            return SteerTo(fly, bx, by);
        }
        // One on a level the leg goes through that has its back this way, and for how long is not known: it
        // may be about to turn (the one at 837,620 stands 36 frames, and the way down past it took 40).
        // Waited for until it has faced this way and turned its back again: then all of that time is ahead.
        s32 back = 0;
        for (s32 k = 1; k <= 10 && back == 0; k++)
        {
            back = BackAt(fly, by + (ty - by) * k / 10) ? k : 0;
        }
        if (back != 0 && !mSawFace && mBackWait < 400)
        {
            if (mBackWait++ == 0)
            {
                bot.Log("a Slig has its back this way on the level the way goes through: waiting at " + std::to_string(bx) + "," + std::to_string(by) + " until it has turned round and back");
            }
            const s32 near = back - 2;
            if (near >= 1 && std::abs(ty - by) * near / 10 >= 12)
            {
                return SteerTo(fly, bx + (tx - bx) * near / 10, by + (ty - by) * near / 10);
            }
            return SteerTo(fly, bx, by);
        }
        if (back == 0)
        {
            mSawFace = false;
            mBackWait = 0;
        }
    }
    mHeld = 0;
    return std::nullopt;
}

} // namespace BotAe

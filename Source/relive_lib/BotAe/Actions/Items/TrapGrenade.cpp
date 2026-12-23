#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "BlowMine.hpp"
#include "TrapGrenade.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

TaskStep TrapGrenadeTask::Next(Bot& bot, const std::string&)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* e = world.Find(mSlig);
    const Entity* lever = world.Find(mLever);
    if (!e || e->mGone)
    {
        bot.Log("the Slig under the trap door is dead");
        return TaskStep::Done();
    }
    if (!lever)
    {
        return TaskStep::Failed("no lever for the trap door");
    }
    mFrames += 2;
    if (mFrames > 4000)
    {
        return TaskStep::Failed("the grenade never got the Slig");
    }
    const s32 trapX = (mTrapX1 + mTrapX2) / 2;
    const bool toTrapLeft = trapX < abe.mX;
    // (it: the one about nearest where the map has it)
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mPossessed && std::abs(s.mX - (e->mLive ? e->mLiveX : e->CentreX())) <= 400 && (!slig || std::abs(s.mX - e->mLiveX) < std::abs(slig->mX - e->mLiveX)))
        {
            slig = &s;
        }
    }
    // (not between the two presses of the throw: let go there, it was no throw)
    if (!abe.Settled() && mPhase != 1)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 0)
    {
        // (facing the trap door)
        if (abe.mFacingLeft != toTrapLeft)
        {
            return TaskStep::Do(Prim::Wait(4, toTrapLeft ? Btn::eLeft : Btn::eRight));
        }
        if (!slig)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        if (slig->mAsleep)
        {
            if (mWaits++ % 30 == 0)
            {
                bot.Log("waking the Slig at " + std::to_string(slig->mX) + " under the trap door: hello");
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak1));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        // (thrown as it comes to the end of its beat nearer the door, going there: it stops there a while, turns and
        // walks back in under the door as the grenade, on the door and dropped, is about to go off (90 frames less a
        // little, Grenade.cpp))
        const s32 lo = slig->mBeatMax > slig->mBeatMin ? slig->mBeatMin : slig->mX - 100;
        const s32 hi = slig->mBeatMax > slig->mBeatMin ? slig->mBeatMax : slig->mX + 100;
        const bool nearLo = std::abs(trapX - lo) <= std::abs(trapX - hi);
        const bool going = nearLo ? slig->mFacingLeft : !slig->mFacingLeft;
        const bool atEnd = nearLo ? slig->mX <= lo + 30 : slig->mX >= hi - 30;
        if (!(going && atEnd && slig->mMotion == 2))
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        bot.Log("the Slig at " + std::to_string(slig->mX) + " is near the end of its beat: the grenade onto the trap door");
        mPhase = 1;
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(static_cast<ThrowSpot::Kind>(mKind), abe.mFacingLeft)));
    }
    if (mPhase == 2)
    {
        // (on the door, even as it settles: the lever at once, the turn and the pull taking some 24 frames of the fuse. Waited
        // for it to settle, it went off on the door. Or not seen there after a while: pulled all the same.)
        bool on = false;
        for (const RockAt& g : world.mRocksFlying)
        {
            on = on || (g.mX >= mTrapX1 - 6 && g.mX <= mTrapX2 + 6 && std::abs(g.mY - abe.mY) <= 12);
        }
        if (!on && mWaits++ < 60)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        bool faceLeft = false;
        Domain::UseNode(nav, *lever, &faceLeft);
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Wait(4, faceLeft ? Btn::eLeft : Btn::eRight));
        }
        bot.Log("the trap door opened under the grenade");
        mPhase = 3;
        mWaits = 0;
        return TaskStep::Do(Prim::Press(Btn::eAction));
    }
    // (and waited for it to go off)
    if (mWaits++ < 90)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    return TaskStep::Failed("the grenade went off and the Slig lived");
}

} // namespace BotAe

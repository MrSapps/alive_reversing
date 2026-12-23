#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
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

namespace BotAe {

// An open gate across his floor, every Slig of that floor on its far side: the lever that shuts it is pulled at once,
// with no Slig to take over.
std::optional<TaskStep> ClearSligTask::LeaveALeverToItsOwnTaskWhenItsGateWouldShutOnTheSligs(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity*& entity = clearing.mEntity;

    // The lever of an open gate across his floor, with every Slig of that floor on the gate's far side: pulled at
    // once, it shuts the gate on them. (He has come down beside it for that, GoToTask.)
    if (entity && entity->mKind == EntityKind::eLever)
    {
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mStartClosed || f.mSwitch != entity->mSwitch || f.mSwitch <= 1 || f.mHalf != abe.mHalfScale || std::abs(f.mY1 - abe.mY) > 30 || world.Switch(f.mSwitch) != 0)
            {
                continue;
            }
            const s32 gateX = (f.mX1 + f.mX2) / 2;
            bool beyond = (entity->CentreX() - gateX) * (abe.mX - gateX) > 0;
            for (const SligAt& slig : world.mSligs)
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == abe.mHalfScale && std::abs(slig.mY - abe.mY) <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5))
                {
                    beyond = beyond && (slig.mX - gateX) * (abe.mX - gateX) < 0;
                }
            }
            if (beyond)
            {
                return mInner->Next(bot, lastFailed);
            }
        }
    }
    return std::nullopt;
}

// Where the thing to be done is (or where Abe is, in an ambush), which screen that is on, and which Slig, if any, Abe
// is in now.
std::optional<TaskStep> ClearSligTask::NoteWhereTheThingIsAndWhichSligIsAbe(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity*& entity = clearing.mEntity;

    clearing.mX = !entity ? abe.mX : entity->mLive ? entity->mLiveX : entity->CentreX();
    const s32& x = clearing.mX;
    clearing.mY = !entity ? abe.mY : entity->mLive ? entity->mLiveY : entity->mY2;
    const s32& y = clearing.mY;
    clearing.mCam = nav.CameraOf(x, y - 5);

    clearing.mMe = nullptr;
    const SligAt*& me = clearing.mMe;
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mPossessed)
        {
            me = &slig;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

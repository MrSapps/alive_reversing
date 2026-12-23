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

// Finds the Slig that watches the thing, if there is one.
std::optional<TaskStep> ClearSligTask::FindTheSligThatWatchesTheThing(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& entity = clearing.mEntity;
    const s32& x = clearing.mX;
    const s32& y = clearing.mY;

    clearing.mSlig = mAmbush ? nullptr : Watcher(nav, world, x, y, entity->mHalf);
    return std::nullopt;
}

// Behind the Slig's back: its beat is known, and if it cannot see the thing before he has been there and done with
// it, it is not counted as watching.
std::optional<TaskStep> ClearSligTask::CountOnTheSligNotSeeingHimWhenItsBackIsTurnedLongEnough(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity*& entity = clearing.mEntity;
    const s32& x = clearing.mX;
    const s32& y = clearing.mY;
    const s32& cam = clearing.mCam;
    const SligAt*& slig = clearing.mSlig;

    if (mPhase == Phase::eTheTaskItself && slig)
    {
        // Behind its back: its beat is known, and it can't be where it sees the thing before Abe has got there
        // and done with it
        s32 camX1 = x;
        s32 camX2 = x;
        while (camX1 > x - 2000 && nav.CameraOf(camX1 - 25, y - 5) == cam)
        {
            camX1 -= 25;
        }
        while (camX2 < x + 2000 && nav.CameraOf(camX2 + 25, y - 5) == cam)
        {
            camX2 += 25;
        }
        s32 left = 100000;
        for (const SligAt& other : world.mSligs)
        {
            if (!other.mAsleep && !other.mPossessed && other.mHalf == entity->mHalf && std::abs(other.mY - y) <= 45 && std::abs(nav.AlongX(other.mX, other.mHalf) - nav.AlongX(x, other.mHalf)) < 450)
            {
                left = std::min(left, Domain::FramesUntilSees(nav, other, x, camX1 - 25, camX2 + 25));
            }
        }
        s32 need = std::abs(abe.mX - x) * 10 / (entity->mHalf ? 12 : 24) + 40;
        // (and out of its sight again after, where there is somewhere near to be: at a run, and 40 for the climb
        // or the jump up. The Barracks' path 9: its three locks one after the other left him at the last of
        // them as the Slig came back.)
        if (bot.IsAe() && !mBehind)
        {
            const s32 use = Domain::UseNode(nav, *entity, nullptr);
            const s32 haven = use >= 0 ? Haven(nav, bot.EdgeCostFn(false, false, true), use) : -1;
            if (haven >= 0)
            {
                need += std::abs(nav.Nodes()[haven].mX - x) * 10 / (entity->mHalf ? 30 : 60) + 40;
            }
        }
        if (std::abs(abe.mY - y) <= 45 && abe.mHalfScale == entity->mHalf && left >= need)
        {
            if (!mBehind)
            {
                mBehind = true;
                bot.Log("the Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " can't see " + mInner->Name() + " for " + std::to_string(left) + " frames, " + std::to_string(need) + " are needed: behind its back");
            }
            slig = nullptr;
        }
        else if (mBehind)
        {
            // (begun: seen through)
            slig = nullptr;
        }
    }
    return std::nullopt;
}

// Unseen (the power to go unseen is used): the Slig watches nothing.
std::optional<TaskStep> ClearSligTask::IgnoreTheSligWhileHeIsUnseen(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const SligAt*& slig = clearing.mSlig;

    // Unseen it watches nothing
    // (and with the power used for this very thing: for as long as it lasts)
    if (mPhase == Phase::eTheTaskItself && world.mInvisible && (mPerch == 0 || mPerch == 5))
    {
        slig = nullptr;
    }
    return std::nullopt;
}

} // namespace BotAe

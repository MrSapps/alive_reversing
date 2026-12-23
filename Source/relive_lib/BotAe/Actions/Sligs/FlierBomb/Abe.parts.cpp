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

// It was Abe's a moment ago and is gone: how it was lost and who got it, the hop it was lost on, the look for
// another.
std::optional<TaskStep> FlierBombTask::NoteTheFlyingSligLostAndWhoGotIt(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const Entity*& orb = fly.mOrb;

    // Abe: before it is his, or after it is gone
    if (mPhase == 2 || mPhase == 3)
    {
        if (mPhase == 3 && mOrb && orb && bot.SavesMudokons() && !mOrbStillSaid)
        {
            mOrbStillSaid = true;
            bot.Log("burst and SecurityOrb#" + std::to_string(mOrb) + " is still there");
        }
        // (gone on its way to an orb after what it was for was done: done, as it would have been had it been burst
        // there. The Barracks' path 14: got by the flying Slig of the portal's screen, five rewinds running for
        // want of another, and #3006 lost with them.)
        if (mPhase == 2 && mOrbAfter)
        {
            bot.Log("the flying Slig is gone on its way to SecurityOrb#" + std::to_string(mOrb) + ", after what it was for: done once he is himself again");
        }
        else if (mPhase == 2)
        {
            mLost++;
            bot.NoteFlierSeenGone();
            {
                const s32 goneAt = static_cast<s32>(bot.Abe().mFrame);
                std::string killer = "no Slig in its shoot motion nor the other flying Slig after him within 30 frames";
                if (goneAt - mSeenShootAt <= 30)
                {
                    killer = std::string(mSeenShootZ ? "a Slig of the background" : "a Slig") + " at " + std::to_string(mSeenShootX) + "," + std::to_string(mSeenShootY) + " in its shoot motion for " + std::to_string(mSeenShootAt - mSeenShootSince + 1) + " frames, from " + std::to_string(goneAt - mSeenShootSince) + " frames before";
                }
                else if (goneAt - mSeenFoeAt <= 30)
                {
                    killer = std::string("the other flying Slig at ") + std::to_string(mSeenFoeX) + "," + std::to_string(mSeenFoeY) + (mSeenFoeBrain == 3 ? " chasing" : " that had seen him") + ", seen from " + std::to_string(goneAt - mSeenFoeSince) + " frames before";
                }
                bot.Log("the flying Slig is gone: " + std::to_string(mLost) + " lost, last at " + std::to_string(mSeenFlownX) + "," + std::to_string(mSeenFlownY) + " " + std::to_string(goneAt - mSeenFlownAt) + " frames before: " + killer);
            }
            if (mCrossLeg && bot.SavesMudokons())
            {
                bot.NoteFlierLostHop(mCrossFromX, mCrossFromY, mCrossX, mCrossY);
                bot.Log("the hop from " + std::to_string(mCrossFromX) + "," + std::to_string(mCrossFromY) + " to " + std::to_string(mCrossX) + "," + std::to_string(mCrossY) + " lost it: not flown again");
            }
            mLostAt = bot.Abe().mFrame;
            if (bot.SavesMudokons() && mLastFlownSet)
            {
                bot.NoteFlierLostAt(mLastFlownX, mLastFlownY);
            }
        }
        mPhase = 4;
        mAfter = 0;
        mState = FlierStage::eFindTheWay;
        mWay.clear();
    }
    return std::nullopt;
}

// Wait 45 frames after it is gone; done when nothing is left; fail after nine lost.
std::optional<TaskStep> FlierBombTask::WaitAfterItIsGoneAndFinishOrFail(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const bool& nothingLeft = fly.mNothingLeft;

    if (mPhase == 4)
    {
        if (++mAfter < 45 || !bot.Abe().Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 0;
    }
    if (nothingLeft || mOrbAfter)
    {
        return mGivenUp.empty() ? TaskStep::Done() : TaskStep::Failed("the flying Slig's grenades don't get every Slig");
    }
    if (mLost > 8)
    {
        return TaskStep::Failed("nine flying Sligs lost and the Sligs are still there");
    }
    return std::nullopt;
}

// Not at the spot yet: on to it by the way the plan gave, in a hurry when its own flying Slig is by.
std::optional<TaskStep> FlierBombTask::WalkToTheSpotTheFlyingSligIsTakenOverFrom(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const std::string& lastFailed = *fly.mLastFailed;
    const World& world = *fly.mWorld;
    const Entity*& spawner = fly.mSpawner;

    if (bot.AbeNode() != mSpot)
    {
        // (into the stretch of the flying Slig that is to be had: its own, by the spawner)
        for (const Entity& flier : world.mEntities)
        {
            if (spawner && flier.mKind == EntityKind::eFlier && !flier.mGone && flier.mHalf == spawner->mHalf && world.Switch(flier.mSwitch) == 0 &&
                std::abs(flier.CentreX() - spawner->CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner->mY1 + spawner->mY2) / 2) <= 1000)
            {
                bot.LetDanger(flier.mSwitch, bot.Abe().mFrame + 3);
                // (and in a hurry: it throws at where he stops)
                bot.RunFor(20);
                break;
            }
        }
        TaskStep step;
        if (!mGo)
        {
            mGo = GoToNode(mSpot);
        }
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// Hanging from the hoist or crouched: up first; then settled before the chant.
std::optional<TaskStep> FlierBombTask::GetUpFromAHangOrACrouchAndSettle(Flying& fly)
{
    Bot& bot = *fly.mBot;

    // (come up the hoist to it he may hang from it still, out of the flying Slig's sight: up, there is no
    // chanting from a ledge's edge)
    if (bot.Abe().mMove == Move::eHang)
    {
        return TaskStep::Do(Prim::Wait(3, Btn::eUp));
    }
    // (rolled in under something to get here: up, there is no chanting crouched. Terminal 5: "roll left under
    // the crates and stand up".)
    if (bot.Abe().mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!bot.Abe().Settled() && mPhase != 1)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

} // namespace BotAe

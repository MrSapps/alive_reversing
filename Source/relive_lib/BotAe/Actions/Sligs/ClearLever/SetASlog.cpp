#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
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

// AO: none about to set on the other Slig, before one was set: dead. With none to set, the Slig goes for the other
// itself, as without a Slog.
std::optional<TaskStep> ClearSligTask::GiveUpOnASlogThatIsNotAboutToSetOnTheOther(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();

    // (AO: a Slog to set on it, a Slig behind a wall it can't shoot through: "Here boy", along after it to the other's
    // screen, and "Get 'em" with the Slog facing it (Slog::Brain_0_ListeningToSlig; FindAbeMudOrSlig looks the way it
    // faces). "Get 'em" is the third word of the left set in AO (speak 3 here, AO's Input.cpp). Zulag 2's path 10: "possess
    // the Slig and command the Slog to follow you to the right. Have him attack the other Slig", the Slig of 2577 past the
    // tunnel of 2426..2501.)
    // (AO: and none about to set on it any more, before it was set: dead. The Rupture Farms return's path 9: Slog#4002, woken angry by
    // the lock's code said by it, ran at the energy field as it went off and died there; the Slig stood on the other's screen calling
    // it, not firing, for 6000 frames, and Abe walked onto that floor after and was shot there five times over, #5000 and #5001 lost.
    // With none to set, the Slig goes for the other itself, as without a Slog: shot if it can get to it, as before if it can't.)
    if (mSetSlog != 0 && mSetPhase < SetPhase::eSetOnTheOther && !bot.IsAe())
    {
        mNoSlogFrames = SlogAbout(world, me) ? 0 : mNoSlogFrames + 2;
        if (mNoSlogFrames >= kNoSlogFrames)
        {
            bot.Log("no Slog about to set on the other: the Slig goes for it itself");
            mSetSlog = 0;
            mSetPhase = SetPhase::eNotCalledYet;
            mLeverFrames = 0;
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

// Counts the frame; where the other Slig is; the nearest Slog awake on the Slig's floor, or one asleep on its screen.
std::optional<TaskStep> ClearSligTask::FindTheSlogToSetAndTheSligItIsToGet(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& target = stepping.mTarget;
    const SligAt*& targetAt = stepping.mTargetAt;

    mSetFrames += 2;
    mLeverFrames -= 1;
    stepping.mTx = targetAt ? targetAt->mX : target->mLive ? target->mLiveX : target->CentreX();
    stepping.mTy = targetAt ? targetAt->mY : target->mLive ? target->mLiveY : target->mY2;
    stepping.mSlog = nullptr;
    const SlogAt*& slog = stepping.mSlog;
    for (const SlogAt& g : world.mSlogs)
    {
        if (!g.mAsleep && std::abs(g.mY - me.mY) <= 45 && std::abs(g.mX - me.mX) <= 700 && (!slog || std::abs(g.mX - me.mX) < std::abs(slog->mX - me.mX)))
        {
            slog = &g;
        }
    }
    // (none awake, one asleep on his screen, on his floor: called till it wakes, each call 15..22 of the 25 it sleeps
    // through (AO's Slog.cpp, its sleeping brain). Zulag 3's first path, the Slog asleep at 1555.)
    stepping.mSleeper = nullptr;
    const SlogAt*& sleeper = stepping.mSleeper;
    for (const SlogAt& g : slog ? NoneOf<SlogAt>() : world.mSlogs)
    {
        if (g.mAsleep && std::abs(g.mY - me.mY) <= 45 && nav.CameraOf(g.mX, g.mY - 5) == nav.CameraOf(me.mX, me.mY - 5))
        {
            sleeper = &g;
        }
    }
    return std::nullopt;
}

// None awake, one asleep on its screen and floor: called with "Here boy" till it wakes.
std::optional<TaskStep> ClearSligTask::WakeASlogThatSleeps(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const SlogAt*& sleeper = stepping.mSleeper;

    if (sleeper && mSetPhase <= SetPhase::eCalled)
    {
        if (me.mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mWakeCalls++ % 20 == 0)
        {
            bot.Log("the Slig wakes the Slog asleep at " + std::to_string(sleeper->mX) + ": \"Here boy\"");
            mSetPhase = SetPhase::eCalled;
            mSetFrames = 0;
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// Waits for a Slog on this screen (or 600 frames), then calls it: "Here boy".
std::optional<TaskStep> ClearSligTask::CallTheSlogToThisScreen(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const SlogAt*& slog = stepping.mSlog;

    if (mSetPhase == SetPhase::eNotCalledYet)
    {
        const bool seen = slog && nav.CameraOf(slog->mX, slog->mY - 5) == nav.CameraOf(me.mX, me.mY - 5);
        if (seen || mSetFrames > 600)
        {
            bot.Log("the Slig calls the Slog: \"Here boy\"");
            mSetPhase = SetPhase::eCalled;
            mSetFrames = 0;
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// On the other Slig's screen with the Slog by it and facing the other: "Get 'em"; called again now and then while it
// does not.
std::optional<TaskStep> ClearSligTask::SetTheSlogOnTheOtherSlig(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const s32& tx = stepping.mTx;
    const s32& ty = stepping.mTy;
    const SlogAt*& slog = stepping.mSlog;

    if (mSetPhase == SetPhase::eCalled)
    {
        const bool there = nav.CameraOf(me.mX, me.mY - 5) == nav.CameraOf(tx, ty - 5);
        const bool facing = slog && slog->mFacesLeft == (tx < slog->mX) && std::abs(slog->mX - me.mX) <= 150;
        if (there && facing && me.mMotion == 0)
        {
            bot.Log("the Slig sets the Slog at " + std::to_string(slog->mX) + " on the one at " + std::to_string(tx) + ": \"Get 'em\"");
            mSetPhase = SetPhase::eSetOnTheOther;
            mSetFrames = 0;
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak3));
        }
        // (there, and the Slog not yet by it facing the other: stood, and called again now and then)
        if (there && mSetFrames > 300)
        {
            mSetFrames = 0;
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        if (there)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

// The Slog is set on the other Slig: waited for; after 900 frames it is called again.
std::optional<TaskStep> ClearSligTask::WaitForTheSlogToGetTheOtherSlig(Stepping& stepping)
{
    Bot& bot = stepping.mBot;

    if (mSetPhase == SetPhase::eSetOnTheOther)
    {
        if (mSetFrames > 900)
        {
            bot.Log("the Slog never got the other: once more");
            mSetPhase = SetPhase::eCalled;
            mSetFrames = 0;
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: a Slog to set on a Slig behind a wall it cannot shoot through: "Here boy", along after it to the other's
// screen, and "Get 'em" with the Slog facing it.
std::optional<TaskStep> ClearSligTask::SetASlogOnTheOtherSlig(Stepping& stepping)
{
    if (mSetSlog != 0 && mSetPhase < SetPhase::eCalledBack)
    {
        if (const std::optional<TaskStep> outcome = FindTheSlogToSetAndTheSligItIsToGet(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WakeASlogThatSleeps(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = CallTheSlogToThisScreen(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = SetTheSlogOnTheOtherSlig(stepping))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForTheSlogToGetTheOtherSlig(stepping))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

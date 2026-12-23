#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// The hello was said: nothing more until it listens (that takes it a few seconds).
std::optional<TaskStep> RecruitTask::WaitForItToListenAfterTheHello(Talking& talking)
{
    const bool& listening = talking.mListening;

    // Hello, then nothing more until it listens (that takes it a few seconds), then follow me at once
    if (!listening && mSaidHello && mSinceLine < 220)
    {
        mSinceLine += 6;
        return TaskStep::Do(Prim::Wait(6));
    }
    return std::nullopt;
}

// The follow me was said: a wait for it to move.
std::optional<TaskStep> RecruitTask::WaitForItToAnswerTheFollowMe(Talking& talking)
{
    const bool& listening = talking.mListening;

    if (listening && mSaidFollow && mSinceLine < 90)
    {
        mSinceLine += 6;
        return TaskStep::Do(Prim::Wait(6));
    }
    return std::nullopt;
}

// At its work it hears a hello only between strokes (Brain_1_Chisle's first states): ducking from a Slig, or getting
// up, it does not.
std::optional<TaskStep> RecruitTask::WaitForItToBeBetweenStrokesAtItsWork(Talking& talking)
{
    const Entity*& mud = talking.mMud;
    const bool& listening = talking.mListening;

    // At its work it hears a hello only between strokes (Brain_1_Chisle's first states): ducking from a
    // Slig, or getting up, it doesn't
    if (!listening && mud->mState / 100 == 1 && mud->mState % 100 > 2 && mSinceLine < 400)
    {
        mSinceLine += 6;
        return TaskStep::Do(Prim::Wait(6));
    }
    return std::nullopt;
}

// Not a word until the Slig is off the screen with its back to them, for as long as the answer takes.
std::optional<TaskStep> RecruitTask::HoldForTheSligBeforeTheLine(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    TaskStep& step = talking.mStep;
    const bool& listening = talking.mListening;

    // Not a word until the Slig is off the screen with its back to them, for as long as the answer takes
    if (HoldForSlig(bot, *mud, listening ? QuietNeeded::kForTheFollowMeListening : QuietNeeded::kForTheHelloNotListening, mGo, mHeld, step))
    {
        return step;
    }
    return std::nullopt;
}

// AE, saving them: nor while a drill at work is to come down on its way to him in the time it takes (Necrum's Secret
// 11). Said from afar: not done.
std::optional<TaskStep> RecruitTask::WaitForADrillAtWorkToBeUpOnTheMudokonsWayToHim(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const bool& listening = talking.mListening;

    // (AE, saving them: nor while a drill at work is to come down on its way to him in the time it takes. Necrum's
    // path 2, Secret 11: told to follow from 2062,1780, they walked under the drill of 2087..2110 as it came down; "Once
    // the way is clear and the drill raised far enough up")
    if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && !mRemote && std::abs(abe.mY - mud->mLiveY) <= 10 && mSweepHeld < 2000)
    {
        const s32 step2 = NavGraph::GridStep(mud->mHalf);
        const s32 dir = abe.mX > mud->mLiveX ? 1 : -1;
        bool clear = true;
        for (s32 x = mud->mLiveX; clear && (abe.mX - x) * dir > 0; x += dir * step2)
        {
            clear = GoToTask::StandClear(bot.GetWorld(), x, mud->mLiveY, mud->mHalf, listening ? 200 : 300);
        }
        if (!clear)
        {
            if (mSweepHeld == 0)
            {
                bot.Log("a drill is to come down on the Mudokon's way to him: waiting until it is up and out of the way");
            }
            mSweepHeld += 6;
            return TaskStep::Do(Prim::Wait(6));
        }
    }
    return std::nullopt;
}

// AE, saving them: another blind Mudokon that listens hears the follow me too and would walk the way of it on its own
// floor, over the edge: not said.
std::optional<TaskStep> RecruitTask::LeaveTheFollowMeWhereABlindListenerWouldWalkOffItsFloor(Talking& talking)
{
    Bot& bot = talking.mBot;
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const bool& listening = talking.mListening;

    // (AE, saving them, the Brewery: another blind Mudokon that listens hears the follow me too, from anywhere on the
    // screen, and walks the way of it on its own floor, over the edge if it has one. Zulag 7: #3003 left at 1537,1500
    // by the lift's foot heard it from 1737,1420 up top and walked into the shaft, down to the Slogs; that came after
    // the last checkpoint, so every try died again.)
    // (protects Mudokons)
    if (listening && bot.IsAe() && bot.SavesMudokons())
    {
        if (const u32 off = BlindListenerOffFloor(nav, bot.GetWorld(), mMud, abe.mX, abe.mY))
        {
            const Entity* e = bot.GetWorld().Find(off);
            return TaskStep::Failed("blind Mudokon#" + std::to_string(off) + " at " + std::to_string(e->mLiveX) + "," + std::to_string(e->mLiveY) +
                                    " listens on another floor of this screen and would walk off it to the follow me: not said");
        }
    }
    return std::nullopt;
}

// The word itself: hello, or follow me when it listens; given up after forty (eight in AO).
std::optional<TaskStep> RecruitTask::SayTheLine(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const bool& listening = talking.mListening;

    if (++mTalks > (bot.IsAe() ? 40 : 8))
    {
        return TaskStep::Failed("the Mudokon won't follow");
    }
    bot.Log("talk to Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud->mLiveX) + (listening ? ": follow me" : ": hello") + " state " + std::to_string(mud->mState));
    mSinceLine = 0;
    mSaidHello = !listening;
    mSaidFollow = listening;
    // (the timed follow me counts from this hello: one counted on from an earlier one came 43 frames after it, and
    // #12015 set off late and was crushed)
    if (!listening)
    {
        mFallerTalkWaits = 0;
    }
    return TaskStep::Do(Prim::Press(listening ? bot.SpeakFollow() : (mAll ? bot.SpeakAll() : bot.SpeakHello()), 6));
}

} // namespace Bot

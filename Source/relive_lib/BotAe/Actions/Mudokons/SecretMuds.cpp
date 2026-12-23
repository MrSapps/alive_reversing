#include <cmath>
#include "../TaskBase.hpp"
#include "SecretMuds.hpp"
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

bool SecretMudsTask::FetchWaits(bool up, s32 waited, s32& landed)
{
    // up: one of them is still on its floor over his. Down, a few frames more for the landing (one in the air is on no cell, and the
    // plan has none to save); given up after 300 frames
    if (up && waited < 300)
    {
        landed = 0;
        return true;
    }
    return landed++ < 12;
}

SecretMudsTask::~SecretMudsTask() = default;

SecretMudsTask::Words SecretMudsTask::WordsFor(bool followers, bool onHisScreen, bool legTheyMustNotFollow, bool wanted)
{
    // (heard on his screen only, by those that follow and by those at their work: Mudokon::Brain_2 stands up to GameSpeak)
    if (onHisScreen && legTheyMustNotFollow)
    {
        return Words::eWait;
    }
    return !followers && wanted ? Words::eHelloThenFollowMe : Words::eNothing;
}

bool SecretMudsTask::Say(Bot& bot, u32 word, bool faceLeft, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    const s32 now = static_cast<s32>(abe.mFrame);
    if (abe.mMove == Move::eCrouch)
    {
        step = TaskStep::Do(Prim::Press(Btn::eUp));
        return false;
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return false;
    }
    if (mSay == 0)
    {
        if (abe.mFacingLeft != faceLeft)
        {
            step = TaskStep::Do(Prim::Face(faceLeft));
            return false;
        }
        mSay = 1;
        mSaidAt = now;
        step = TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
        return false;
    }
    // (the word too soon after all o' ya went unheeded: 26 frames after it, as GroupSay has it; 12 was too soon, x8)
    if (mSay == 1)
    {
        if (now - mSaidAt < 28)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return false;
        }
        mSay = 2;
        mSaidAt = now;
        step = TaskStep::Do(Prim::Press(word, 6));
        return false;
    }
    if (now - mSaidAt < 18)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return false;
    }
    mSay = 0;
    return true;
}

TaskStep SecretMudsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const s32 now = static_cast<s32>(abe.mFrame);
    if (++mFrames > 1200)
    {
        return TaskStep::Failed("took too long");
    }
    s32 sumX = 0;
    s32 count = 0;
    bool allThere = true;
    for (u32 id : mMuds)
    {
        const Entity* mud = world.Find(id);
        if (!mud || mud->mGone)
        {
            continue;
        }
        const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
        sumX += mx;
        count++;
        allThere = allThere && std::abs(my - mWaitY) <= 12 && std::abs(mx - mWaitX) <= 30;
    }
    if (count == 0 && mMode != Mode::eDrawOff)
    {
        return TaskStep::Done();
    }
    const bool left = count > 0 && sumX / count < abe.mX;
    TaskStep step;
    if (mMode == Mode::eCallDown)
    {
        if (mPhase == 0)
        {
            if (!Say(bot, bot.SpeakFollow(), left, step))
            {
                return step;
            }
            mPhase = 1;
            mSaidAt = now;
            bot.Log("all o' ya, follow me, from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": the secret's Mudokons walk off their floor after him");
        }
        // (they walk off and land a floor down some 100 frames on: measured from the hub's ledge of 787,880, x1)
        return now - mSaidAt < 130 ? TaskStep::Do(Prim::Wait(2)) : TaskStep::Done();
    }
    if (mMode == Mode::eLeadToWait)
    {
        if (mPhase == 0)
        {
            if (!Say(bot, bot.SpeakFollow(), left, step))
            {
                return step;
            }
            bot.Log("all o' ya, follow me: led to " + std::to_string(mWaitX) + "," + std::to_string(mWaitY) + " to wait there");
            mPhase = 1;
            mGo = GoToNode(mStand);
        }
        if (mPhase == 1)
        {
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mPhase = 2;
            mSaidAt = now;
        }
        if (mPhase == 2)
        {
            if (!allThere)
            {
                if (now - mSaidAt < 200)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                return TaskStep::Failed("the Mudokons did not follow him to " + std::to_string(mWaitX) + "," + std::to_string(mWaitY));
            }
            mPhase = 3;
        }
        if (!Say(bot, bot.SpeakWait(), left, step))
        {
            return step;
        }
        bot.Log("all o' ya, wait: the secret's Mudokons wait at " + std::to_string(mWaitX) + "," + std::to_string(mWaitY));
        return TaskStep::Done();
    }
    if (mMode == Mode::eFetch)
    {
        if (mPhase == 0)
        {
            if (!Say(bot, bot.SpeakFollow(), left, step))
            {
                return step;
            }
            bot.Log("all o' ya, follow me, from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": the secret's Mudokons come down after him");
            mPhase = 1;
            mGo = GoToNode(mStand);
            mGo->SetHurry(true);
        }
        if (mPhase == 1)
        {
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mPhase = 2;
            mSaidAt = now;
        }
        // (stood there till they are down: they step off the end only while he is that far on, and he went back to the portal at once
        // with the last of them still up on its floor; the hand run chanted from 787 as they came down)
        bool up = false;
        for (u32 id : mMuds)
        {
            const Entity* mud = world.Find(id);
            up = up || (mud && !mud->mGone && (mud->mLive ? mud->mLiveY : mud->mY2) < abe.mY - 12);
        }
        if (FetchWaits(up, now - mSaidAt, mLanded))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Done();
    }
    if (mMode == Mode::eWaitWhereTheyStand)
    {
        // (no all o' ya: the word alone, and left to be heard, 17 frames in the hand run)
        if (mPhase == 0)
        {
            if (!abe.Settled() || abe.mMove != Move::eIdle)
            {
                return abe.mMove == Move::eCrouch ? TaskStep::Do(Prim::Press(Btn::eUp)) : TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 1;
            mSaidAt = now;
            bot.Log("wait, where they stand: the secret's Mudokons follow him, a drill at work on their way, said from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
        return now - mSaidAt < 17 ? TaskStep::Do(Prim::Wait(1)) : TaskStep::Done();
    }
    // Drawn off: to the cell away from the way out, and a while there
    if (mPhase == 0)
    {
        mPhase = 1;
        if (bot.AbeNode() != mStand)
        {
            mGo = GoToNode(mStand);
        }
    }
    if (mPhase == 1)
    {
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mPhase = 2;
        mSaidAt = now;
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return now - mSaidAt < 20 ? TaskStep::Do(Prim::Wait(2)) : TaskStep::Done();
}

} // namespace BotAe

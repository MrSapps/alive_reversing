#include <cmath>
#include "../TaskBase.hpp"
#include "TrapSlig.hpp"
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

bool TrapSligTask::Find(const NavGraph& nav, const World& world, const SligAt& slig, u32& ring, u32& drill)
{
    for (const Entity& d : world.mEntities)
    {
        // One that comes down when its switch goes on, to the Slig's floor
        if (d.mKind != EntityKind::eDrill || d.mInputs[0] != 2 || d.mHalf != slig.mHalf || d.mY2 < slig.mY - 10 || d.mY1 > slig.mY - 40 || d.mX2 - d.mX1 > d.mY2 - d.mY1)
        {
            continue;
        }
        for (const Entity& r : world.mEntities)
        {
            if ((r.mKind != EntityKind::ePullRing && r.mKind != EntityKind::eLever) || r.mSwitch != d.mSwitch)
            {
                continue;
            }
            const s32 node = Domain::UseNode(nav, r, nullptr);
            if (node >= 0 && std::abs(nav.Nodes()[node].mY - slig.mY) > 45)
            {
                ring = r.mId;
                drill = d.mId;
                return true;
            }
        }
    }
    return false;
}

bool TrapSligTask::CallMudOff(Bot& bot, s32 x1, s32 x2, const SligAt* slig, TaskStep& step)
{
    const World& world = bot.GetWorld();
    const Entity* drill = world.Find(mDrill);
    if (!bot.SavesMudokons() || !drill)
    {
        return false;
    }
    const Entity* mud = mCalled ? world.Find(mCalled) : nullptr;
    for (const Entity& e : world.mEntities)
    {
        const s32 x = e.mLive ? e.mLiveX : e.CentreX();
        const s32 y = e.mLive ? e.mLiveY : e.mY2;
        if (!mud && e.mKind == EntityKind::eMudokon && !e.mGone && e.mBlind && e.mHalf == drill->mHalf && std::abs(y - drill->mY2) <= 45 && x >= x1 - 20 && x <= x2 + 20)
        {
            mud = &e;
        }
    }
    if (!mud || mud->mGone)
    {
        return false;
    }
    mCalled = mud->mId;
    if (++mCallWaits > 3000)
    {
        step = TaskStep::Failed("the blind Mudokon under the drill won't come out from under it");
        return true;
    }
    mSinceLine++;
    const s32 abeX = bot.Abe().mX;
    const s32 mudX = mud->mLive ? mud->mLiveX : mud->CentreX();
    const s32 toward = abeX < mudX ? -1 : 1;
    if (mud->mFollowing)
    {
        // (clear of the drills on Abe's side of them: wait)
        const bool clear = toward < 0 ? mudX < x1 - 21 : mudX > x2 + 21;
        if (clear)
        {
            bot.Log("wait, said to the blind Mudokon at " + std::to_string(mudX) + ": out from under Drill#" + std::to_string(mDrill));
            mSinceLine = 0;
            mCalled = 0;
            step = TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            return true;
        }
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    // (not a word while the Slig is near it: only once it is off past the drills on the far side)
    const bool sligAway = !slig || (toward < 0 ? slig->mX > x2 + 150 : slig->mX < x1 - 150);
    const bool listening = mud->mState / 100 == 4;
    // (at its work it hears a hello only between strokes, as RecruitTask has it)
    const bool stroke = !listening && mud->mState / 100 == 1 && mud->mState % 100 > 2;
    if (!sligAway || stroke || (mSaidHello && !listening && mSinceLine < 220) || (listening && mSinceLine < 30))
    {
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    bot.Log("calling the blind Mudokon at " + std::to_string(mudX) + " out from under Drill#" + std::to_string(mDrill) + (listening ? ": follow me" : ": hello"));
    mSinceLine = 0;
    mSaidHello = !listening;
    step = TaskStep::Do(Prim::Press(listening ? bot.SpeakFollow() : bot.SpeakHello(), 6));
    return true;
}

TaskStep TrapSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* ring = world.Find(mRing);
    const Entity* drill = world.Find(mDrill);
    if (!ring || !drill)
    {
        return TaskStep::Failed("no such entity");
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    // Under any of the drills on that switch
    s32 x1 = drill->mX1;
    s32 x2 = drill->mX2;
    for (const Entity& d : world.mEntities)
    {
        if (d.mKind == EntityKind::eDrill && d.mSwitch == drill->mSwitch && d.mHalf == drill->mHalf && std::abs(d.mY2 - drill->mY2) < 20)
        {
            x1 = std::min(x1, d.mX1);
            x2 = std::max(x2, d.mX2);
        }
    }
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mPossessed && s.mHalf == drill->mHalf && std::abs(s.mY - drill->mY2) <= 45 && std::abs(s.mX - drill->CentreX()) < 900)
        {
            slig = &s;
        }
    }
    const s32 node = Domain::UseNode(nav, *ring, nullptr);
    switch (mPhase)
    {
        case 0:
            if (node < 0)
            {
                return TaskStep::Failed("nowhere to pull from");
            }
            mPhase = 1;
            mGo = GoToNode(node);
            return Next(bot, "");

        case 1: // until it walks in under
        {
            if (CallMudOff(bot, x1, x2, slig, step))
            {
                return step;
            }
            if (!slig)
            {
                // (not about: its screen isn't this one, or it is gone)
                return mPulls > 0 ? TaskStep::Done() : TaskStep::Failed("the Slig isn't about");
            }
            if (bot.Abe().mMove == Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (++mWaits > 1500)
            {
                return TaskStep::Failed("the Slig never came under the drill");
            }
            // Where it will be when the drill gets down to it: the jump to the ring, the pull, the stroke
            const s32 lead = 22;
            const s32 will = slig->mX + (slig->mX - mLastX) * lead;
            const bool moving = mLastX != 0 && slig->mX != mLastX;
            const bool standsUnder = mLastX == slig->mX && slig->mX >= x1 + 2 && slig->mX <= x2 - 2;
            mLastX = slig->mX;
            if ((moving && will >= x1 + 6 && will <= x2 - 6) || standsUnder)
            {
                bot.Log("pulling the ring with the Slig at " + std::to_string(slig->mX));
                mPhase = 2;
                mWaits = 0;
                mPulls++;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            return TaskStep::Do(Prim::Wait(1));
        }

        default: // did it?
            if (++mWaits < 70)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!slig)
            {
                bot.Log("the drill got the Slig");
                return TaskStep::Done();
            }
            if (mPulls >= 6)
            {
                return TaskStep::Failed("the drill kept missing the Slig");
            }
            mPhase = 1;
            mWaits = 0;
            mLastX = 0;
            return Next(bot, "");
    }
}

} // namespace BotAe

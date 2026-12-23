#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "MudLever.hpp"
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

namespace Bot {

TaskStep MudLeverTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* mud = world.Find(mMud);
    const Entity* lever = world.Find(mLever);
    if (!mud || !lever || mud->mGone)
    {
        return TaskStep::Failed("no such Mudokon or lever");
    }
    if (mStart < 0)
    {
        mStart = world.Switch(lever->mSwitch);
    }
    if (world.Switch(lever->mSwitch) != mStart)
    {
        bot.Log("Mudokon#" + std::to_string(mMud) + " has pulled Lever#" + std::to_string(mLever));
        return TaskStep::Done();
    }
    // (within two cells of it: listening, it does what it is told only with him that near, Domain::MudLevers)
    const AbeState& abe = bot.Abe();
    const s32 cell = NavGraph::GridStep(mud->mHalf);
    const s32 mx = mud->CentreX();
    const s32 my = mud->mY2;
    const s32 reach = (mCaged ? 4 : 2) * cell;
    // (from the floor under its ledge: as far down as that, Domain::MudLevers)
    const s32 down = mUnder ? 110 : 70;
    if (std::abs(abe.mX - mx) > reach || std::abs(abe.mY - my) > down)
    {
        if (!mGo)
        {
            const NavGraph* g = &nav;
            mGo = std::make_unique<GoToTask>("to the Mudokon at the lever", [g, mx, my, reach, down](s32 n)
                                             { return std::abs(g->Nodes()[n].mX - mx) <= reach && std::abs(g->Nodes()[n].mY - my) <= down; });
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mGo.reset();
    }
    if (++mFrames > 1200)
    {
        return TaskStep::Failed("the Mudokon would not work the lever");
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (facing it, as RecruitTask does)
    const s32 mudX = mud->mLive ? mud->mLiveX : mud->CentreX();
    if (abe.mFacingLeft != (mudX < abe.mX))
    {
        return TaskStep::Do(Prim::Face(mudX < abe.mX));
    }
    // (listening: work; else hello, now and then, and at its work only between strokes: Brain_1_Chisle)
    // (caged and further off than it hears work from: follow me, and it comes up to the bars, Domain::MudLevers. Stood
    // following him (Brain_4_ListeningToAbe's FollowingIdle_4) it takes work from any way off: the lever beside it is
    // all it looks for. Zulag 9's #6005 stopped at 662 by the bars, 75 from him at 587, s22/brew/z9b72.)
    if (mCaged && mud->mState / 100 == 4 && mud->mState % 100 != 4 && std::abs(abe.mX - mudX) > 2 * cell)
    {
        if (mFrames - mFollowAt > 90)
        {
            mFollowAt = mFrames;
            bot.Log("follow me, said to Mudokon#" + std::to_string(mMud) + " in its cage, to come up to the bars by Lever#" + std::to_string(mLever));
            return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mud->mState / 100 == 4)
    {
        if (mWorkSaid++ % 90 == 0)
        {
            bot.Log("work, said to Mudokon#" + std::to_string(mMud) + " by Lever#" + std::to_string(mLever));
            return TaskStep::Do(Prim::Press(bot.SpeakWork(), 6));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mud->mState / 100 == 1 && mud->mState % 100 > 2)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (one scrubbing on its knees hears it only in the short break between scrubs: Brain_2_CrouchScrub's
    // SmallBreak_1. Said while it scrubbed, Zulag 9's on the sixth level never stood up.)
    if (mud->mState / 100 == 2)
    {
        if (mud->mState % 100 == 1 && mFrames - mHelloAt > 40)
        {
            mHelloAt = mFrames;
            bot.Log("hello, said to Mudokon#" + std::to_string(mMud) + " in a break from scrubbing");
            return TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mFrames % 120 == 1 || mFrames < 3)
    {
        bot.Log("hello, said to Mudokon#" + std::to_string(mMud) + " state " + std::to_string(mud->mState));
        return TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace Bot

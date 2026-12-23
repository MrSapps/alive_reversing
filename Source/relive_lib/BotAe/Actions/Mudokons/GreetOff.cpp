#include <cmath>
#include "../TaskBase.hpp"
#include "GreetOff.hpp"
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

GreetOffTask::~GreetOffTask() = default;

bool GreetOffTask::PressNow(const NavGraph& nav, const SligAt& slig, bool moving, s32 dir, s32 end, s32 cam, const std::vector<SligAt>& all)
{
    if (!moving || slig.mAsleep || slig.mPossessed || slig.mFacingLeft != (dir < 0) || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
    {
        return false;
    }
    const s32 short_ = (end - slig.mX) * dir;
    if (short_ < kShortMin || short_ > kShortMax)
    {
        return false;
    }
    for (const SligAt& other : all)
    {
        if ((other.mId != slig.mId || other.mId == 0) && (&other != &slig) && !other.mAsleep && !other.mPossessed && nav.CameraOf(other.mX, other.mY - 5) == cam)
        {
            return false;
        }
    }
    return true;
}

bool GreetOffTask::Room(const NavGraph& nav, const std::vector<SligAt>& sligs, u32 except, s32 cell, s32 need)
{
    const NavNode& at = nav.Nodes()[cell];
    return BeatWayTask::AwayFrames(nav, sligs, nav.CameraOf(at.mX, at.mY - 5), [&](const SligAt& s)
                                   { return s.mId != except && s.mHalf == at.mHalf && std::abs(s.mY - at.mY) <= 30; }) >= need;
}

TaskStep GreetOffTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const Entity* ent = world.Find(mSlig);
    if (!ent || ent->mGone)
    {
        return TaskStep::Done();
    }
    if (mHome < 0)
    {
        // (where the hoist down from the cell ends, hung under its floor: a try after a death starts the task from anywhere)
        mHome = bot.AbeNode();
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mFrom == mCell && e.mKind == EdgeKind::eHoistDown)
            {
                mHome = e.mTo;
            }
        }
    }
    // (how long each Slig has stood where it is, seen: how far into its pause at the end of its beat, BeatWayTask's tracks)
    std::vector<SligAt> sligs = world.mSligs;
    for (SligAt& s : sligs)
    {
        std::pair<s32, s32>& was = mStoodAt[s.mId];
        if (was.second == 0 || std::abs(was.first - s.mX) > 2)
        {
            was = {s.mX, static_cast<s32>(abe.mFrame)};
        }
        s.mStood = static_cast<s32>(abe.mFrame) - was.second;
    }
    // (a direct way up from the hang under the cell's floor: only then is there one to be timed)
    bool upWay = false;
    for (const NavEdge& e : nav.Edges())
    {
        upWay = upWay || (e.mFrom == mHome && e.mTo == mCell);
    }
    if (mDescend)
    {
        // (the Slig gone, the floor it walked is safe for good, and so are the ways down: off the top floor before the one level with it is
        // back, and where the next step goes from. The Stock Yards, f=2327: the way on west along the top floor met Slig#8006 coming.)
        if (bot.AbeNode() == mHome || mHome < 0 || mWaits > kMaxWaits)
        {
            return TaskStep::Done();
        }
        if (!mGo)
        {
            mGo = GoToNode(mHome);
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        mGo.reset();
        return step.mKind == TaskStep::Kind::eFailed ? TaskStep::Done() : step;
    }
    if (++mWaits > kMaxWaits)
    {
        return TaskStep::Failed("no way to greet the Slig in time");
    }
    if (!mThere)
    {
        if (bot.AbeNode() != mCell)
        {
            // (a greeting up from a hang starts hung there: the crossing before it brought him, timed as any crossing is, and travel is not this
            // task's: from anywhere off the cell's own floor it fails and the crossing is planned again; on that floor the walk to the cell is its own)
            const s32 here = bot.AbeNode();
            if (!mGo && upWay && here != mHome && (here < 0 || nav.Nodes()[here].mLine != nav.Nodes()[mCell].mLine))
            {
                return TaskStep::Failed("not hung under the cell the Slig is greeted from");
            }
            if (!mGo)
            {
                // (up from the hang only with the frames to be up before a Slig level with the cell, or one level with the hang that sees
                // him come up, is on the screen)
                if (upWay && bot.AbeNode() == mHome)
                {
                    const NavNode& to = nav.Nodes()[mCell];
                    const NavNode& from = nav.Nodes()[mHome];
                    const s32 cam = nav.CameraOf(to.mX, to.mY - 5);
                    // (the word is said as the Slig comes by 65 short of its stop, and he is to be down again after it: the Sligs level with the
                    // cell are to stay off its screen for all that, as those level with the hang are for the climb. The Stock Yards, f=1001: up
                    // for a word at 1414 and Slig#8006 back on the top floor at 1452, 38 frames on; the next round has 290 before the word.)
                    const SligAt* target = nullptr;
                    for (const SligAt& s : sligs)
                    {
                        target = s.mId == mSlig ? &s : target;
                    }
                    const s32 end = mDir > 0 ? (ent->mBeatTurnMax > ent->mBeatMin ? ent->mBeatTurnMax : ent->mBeatMax) : ent->mBeatMin;
                    const s32 toWord = target ? BeatWayTask::FramesToReach(nav, *target, end - mDir * ((kShortMin + kShortMax) / 2), mDir) : 0;
                    const s32 away = BeatWayTask::AwayFrames(nav, sligs, cam, [&](const SligAt& s)
                                                             { return s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30; });
                    const s32 awayLow = BeatWayTask::AwayFrames(nav, sligs, nav.CameraOf(from.mX, from.mY - 5), [&](const SligAt& s)
                                                                { return s.mHalf == from.mHalf && std::abs(s.mY - from.mY) <= 30; });
                    if (away < toWord + kAnswerFrames + kLeaveFrames || awayLow < kUpFrames || (target && toWord < kUpFrames + 8))
                    {
                        return TaskStep::Do(Prim::Wait(2));
                    }
                }
                mClimbing = upWay && bot.AbeNode() == mHome;
                mGo = GoToNode(mCell);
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
            if (bot.AbeNode() != mCell)
            {
                return TaskStep::Failed("not at the cell the Slig is greeted from");
            }
        }
        mThere = true;
        mGo.reset();
    }
    // (hung from the cell's floor: up first, he can't speak hung)
    if (abe.mMove == Move::eHang)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp, 3));
    }
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        slig = s.mId == mSlig ? &s : slig;
    }
    if (!slig)
    {
        bot.Log("Slig #" + std::to_string(mSlig) + " is gone");
        return TaskStep::Done();
    }
    const bool moving = slig->mX != mLastX;
    mLastX = slig->mX;
    const s32 end = mDir > 0 ? (ent->mBeatTurnMax > ent->mBeatMin ? ent->mBeatTurnMax : ent->mBeatMax) : ent->mBeatMin;
    if (mSaidAt != 0)
    {
        // (the word said: it walks on off its floor's end, or stands at its stop as always)
        if (std::abs(slig->mY - mStartY) > 40)
        {
            bot.Log("Slig #" + std::to_string(mSlig) + " walked off its floor's end");
            // (got rid of: the plans after it have it dead, as they have one dropped through a trap door)
            bot.FleechKilled(mSlig);
            mDescend = true;
            mGo.reset();
            return Next(bot, lastFailed);
        }
        if (abe.mFrame - mSaidAt < 70)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        bot.Log("Slig #" + std::to_string(mSlig) + " did not answer the word (" + std::to_string(mWords) + "): the next pass");
        mSaidAt = 0;
        if (mWords >= kMaxWords)
        {
            return TaskStep::Failed("the Slig answered none of the words");
        }
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (PressNow(nav, *slig, moving, mDir, end, nav.CameraOf(abe.mX, abe.mY - 5), world.mSligs) && (!upWay || Room(nav, sligs, mSlig, mCell, kAnswerFrames + kLeaveFrames)))
    {
        mSaidAt = abe.mFrame + 1;
        mStartY = slig->mY;
        mWords++;
        bot.Log("hello to Slig #" + std::to_string(mSlig) + " at " + std::to_string(slig->mX) + ", " + std::to_string((end - slig->mX) * mDir) + " short of the end of its beat");
        return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe

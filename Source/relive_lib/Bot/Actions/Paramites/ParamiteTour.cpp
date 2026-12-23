#include <cmath>
#include "../TaskBase.hpp"
#include "ParamiteTour.hpp"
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

ParamiteTourTask::~ParamiteTourTask() = default;

TaskStep ParamiteTourTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const ParamiteAt* me = nullptr;
    for (const ParamiteAt& paramite : world.mParamites)
    {
        me = paramite.mPossessed ? &paramite : me;
    }
    if (++mFrames > 6000)
    {
        return TaskStep::Failed("the Paramite took too long");
    }
    switch (mPhase)
    {
        case 0:
        {
            if (!mGo)
            {
                mGo = GoToNode(mSpot);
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
            mPhase = 1;
            mFrames = 0;
            bot.Log("chanting to take over a Paramite for the rings it can get to");
            return TaskStep::Do(Prim::Wait(2));
        }
        case 1:
            if (me)
            {
                mPhase = 2;
                mFrames = 0;
                return TaskStep::Do(Prim::Wait(4));
            }
            if (mFrames > 400)
            {
                return TaskStep::Failed("no Paramite was taken over");
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        case 2:
        case 3:
        {
            if (!me)
            {
                return TaskStep::Failed("lost the Paramite");
            }
            // (what goes wrong while he is in it: it is let go first, and the step fails if no ring was pulled)
            const auto giveUp = [&](const std::string& why)
            {
                bot.Log("the Paramite's round ends: " + why);
                mPhase = 4;
                mFrames = 0;
                return TaskStep::Do(Prim::Wait(4));
            };
            const s32 cell = NavGraph::GridStep(me->mHalf);
            const u32 left = Btn::eLeft;
            const u32 right = Btn::eRight;
            // (a pull under way, and what a pull sets going: a lift takes a moment)
            const Entity* ring = mRing ? world.Find(mRing) : nullptr;
            if (mPhase == 3 && ring && world.Switch(ring->mSwitch) != mWas)
            {
                mPulled++;
                bot.Log("ring #" + std::to_string(mRing) + " is pulled");
                mDone.push_back(mRing);
                mRing = 0;
                mPhase = 2;
                mWait = 60;
                mLeg = -1;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (mWait > 0)
            {
                mWait--;
                return TaskStep::Do(Prim::Wait(1));
            }
            // On a web (Paramite.hpp: 38 grabs it, 35 hangs, 36 and 37 climb, 39 and 34 step off): up or down it
            // as the leg says, and with no leg up
            if (me->mMotion == 35 || me->mMotion == 36 || me->mMotion == 37)
            {
                // (walked off an end into one on the way down counts as the way down)
                const bool down = mLeg >= 0 && mLegTo >= 0 && nav.Nodes()[mLegTo].mY > me->mY + 12;
                if (++mLegFrames > 900)
                {
                    return giveUp("the Paramite got no further on its web");
                }
                return TaskStep::Do(Prim::Wait(2, down ? Btn::eDown : Btn::eUp));
            }
            if (me->mMotion == 38 || me->mMotion == 39 || me->mMotion == 34 || me->mMotion == 11 || me->mMotion == 17 || me->mMotion == 5 || me->mMotion == 15)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            const s32 at = nav.NodeAt(me->mX, me->mY, me->mHalf, 13);
            // The leg under way
            if (mLeg >= 0 && at != mLegTo)
            {
                if (++mLegFrames > 900)
                {
                    return giveUp("the Paramite got no further on its way");
                }
                const NavNode& to = nav.Nodes()[mLegTo];
                switch (mLeg)
                {
                    case Domain::ParaLeg::eWalk:
                    {
                        const s32 dx = to.mX - me->mX;
                        if (std::abs(to.mY - me->mY) > 30)
                        {
                            // (not on that floor any more: think again)
                            mLeg = -1;
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        if (std::abs(dx) > 8 * cell)
                        {
                            return TaskStep::Do(Prim::Wait(2, (dx > 0 ? right : left) | Btn::eRun));
                        }
                        if (std::abs(dx) > cell + cell / 2)
                        {
                            return TaskStep::Do(Prim::Wait(2, dx > 0 ? right : left));
                        }
                        if (me->mMotion != 0)
                        {
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        if (std::abs(dx) > cell / 2)
                        {
                            return TaskStep::Do(Prim::Wait(2, dx > 0 ? right : left));
                        }
                        mLeg = -1;
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    case Domain::ParaLeg::eWebUp:
                    {
                        // (grabbed from a jump within a cell of it, facing it)
                        const s32 dx = mLegX - me->mX;
                        if (me->mMotion != 0)
                        {
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        // (a web at the very end of its floor: it is a pixel from it there, and that will do)
                        if (dx == 0)
                        {
                            return TaskStep::Do(Prim::Wait(3, Btn::eUp));
                        }
                        if (std::abs(dx) > cell || (dx < 0) != me->mFacesLeft)
                        {
                            return TaskStep::Do(Prim::Wait(2, dx > 0 ? right : left));
                        }
                        return TaskStep::Do(Prim::Wait(3, Btn::eUp));
                    }
                    case Domain::ParaLeg::eWebDown:
                    case Domain::ParaLeg::eFall:
                    {
                        // (it walks off the end into the web and has hold of it; or off the end and down)
                        const s32 toX = mLeg == Domain::ParaLeg::eWebDown ? mLegX : to.mX;
                        const s32 dx = toX - me->mX;
                        if (std::abs(me->mY - to.mY) <= 12)
                        {
                            mLeg = -1;
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        return TaskStep::Do(Prim::Wait(2, dx >= 0 ? right : left));
                    }
                    default:
                    {
                        // A hop: from a stand, facing the way, with no way held
                        const s32 dx = to.mX - me->mX;
                        if (me->mMotion != 0)
                        {
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        if ((dx < 0) != me->mFacesLeft)
                        {
                            return TaskStep::Do(Prim::Wait(1, dx > 0 ? right : left));
                        }
                        if (std::abs(dx) <= cell)
                        {
                            mLeg = -1;
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        // Rocks that fall into the gap: off as one has gone by under its feet (the walkthrough
                        // of the sixth Mudomo vault: "jump across the gaps between falling rocks"). The next is
                        // at least its wait and its fall away, and the hop is over the gap in half its 14 frames.
                        {
                            bool rocks = false;
                            bool gone = false;
                            for (const RockAt& r : world.mFallers)
                            {
                                if (r.mHalf != me->mHalf || r.mX < std::min(me->mX, to.mX) - cell / 2 || r.mX > std::max(me->mX, to.mX) + cell / 2 || std::abs(r.mY - me->mY) > 400)
                                {
                                    continue;
                                }
                                rocks = true;
                                gone = gone || (r.mChasing && r.mY > me->mY + 8 && r.mY < me->mY + 60);
                            }
                            if (rocks && !gone && ++mWaitRock < 600)
                            {
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            mWaitRock = 0;
                        }
                        return TaskStep::Do(Prim::Wait(2, Btn::eHop));
                    }
                }
            }
            mLeg = -1;
            if (me->mMotion != 0)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (at < 0)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // The next ring, and the way to it
            if (!mRing)
            {
                std::vector<u32> tour = Domain::ParamiteTour(nav, world, at);
                if (mOrders)
                {
                    // (not the rings the others are to pull: ParamiteOrdersFrom, worked out once from where it was first)
                    if (!mOrdKnown)
                    {
                        mOrdKnown = true;
                        Domain::ParamiteOrdersFrom(nav, world, mParamite, at, mOrd);
                    }
                    const auto skip = [&](u32 id)
                    {
                        const auto in = [&](const std::vector<u32>& ids) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
                        return in(mDone) || in(mOrd.mWork) || in(mOrd.mFollow);
                    };
                    tour.erase(std::remove_if(tour.begin(), tour.end(), skip), tour.end());
                }
                if (tour.empty() && mClear && !mParked)
                {
                    // (said in turn, a second apart)
                    if (mSay > 0)
                    {
                        const u32 word = mSay == 1 ? Btn::eSpeak1 : mSay == 2 ? Btn::eSpeak2 : Btn::eSpeak3;
                        const bool stay = mSay == 3;
                        mSay = mSay == 1 ? 2 : 0;
                        mWait = 45;
                        mParked = stay;
                        return TaskStep::Do(Prim::Wait(3, word));
                    }
                    s32 next = -1;
                    // Then the other Paramites of these floors: up to each, hello, come on
                    // (not on a floor he leaves by a well: he is on that floor from end to end then, and two
                    // together come for him where one alone keeps off. The second Mudomo vault in the run from the
                    // Mines: the two left together had him wherever he came down, twenty times; in the runs
                    // where the second was never met he walked past each.)
                    bool byWell = false;
                    for (const NavEdge& e : nav.Edges())
                    {
                        byWell = byWell || (e.mKind == EdgeKind::eWell && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[at].mLine);
                    }
                    if (next < 0 && !byWell)
                    {
                        for (const Entity& p : world.mEntities)
                        {
                            if (p.mKind != EntityKind::eParamite || p.mGone || p.mHalf != me->mHalf || p.mId == mParamite || mCalled.count(p.mId) != 0)
                            {
                                continue;
                            }
                            s32 px = p.CentreX();
                            s32 py = p.mY2;
                            bool seen = false;
                            for (const ParamiteAt& live : world.mParamites)
                            {
                                if (live.mId == p.mId && !live.mPossessed)
                                {
                                    px = live.mX;
                                    py = live.mY;
                                    seen = !live.Hidden();
                                }
                            }
                            const s32 on = nav.NodeAt(px, py, p.mHalf, 30);
                            s32 cost = 0;
                            if (on < 0 || !Domain::ParamiteRoute(nav, world, at, on, nullptr, &cost))
                            {
                                mCalled.insert(p.mId);
                                continue;
                            }
                            if (cost <= 5)
                            {
                                mCalled.insert(p.mId);
                                if (seen && std::abs(py - me->mY) <= 20)
                                {
                                    if ((px < me->mX) != me->mFacesLeft)
                                    {
                                        mCalled.erase(p.mId);
                                        return TaskStep::Do(Prim::Wait(1, px < me->mX ? left : right));
                                    }
                                    bot.Log("the Paramite at " + std::to_string(me->mX) + " calls the one at " + std::to_string(px) + " to come with it");
                                    mSay = 1;
                                    return TaskStep::Do(Prim::Wait(1));
                                }
                                continue;
                            }
                            next = on;
                            break;
                        }
                    }
                    // Then to the end of the floor away from the way out, and stay
                    if (next < 0)
                    {
                        s32 ends[2] = {at, at};
                        for (s32 dir = 0; dir < 2; dir++)
                        {
                            for (s32 k = 1; k < 400; k++)
                            {
                                const s32 n = Domain::ParamiteFloor(nav, world, me->mX + (dir ? k : -k) * cell, me->mY, me->mHalf);
                                if (n < 0 || Domain::WallBetween(nav, me->mX, nav.Nodes()[n].mX, me->mY, me->mHalf))
                                {
                                    break;
                                }
                                ends[dir] = n;
                            }
                        }
                        s32 out = nav.Nodes()[at].mX;
                        for (const NavExit& x : nav.Exits())
                        {
                            out = x.mNode >= 0 ? nav.Nodes()[x.mNode].mX : out;
                        }
                        // (a well of this floor is his way off it, whatever exit that leads to: away from that. The
                        // second Mudomo vault: "bring it back right, release", the well out is at 562 and both were
                        // left at 412 beside it, where he died twenty times.)
                        for (const NavEdge& e : nav.Edges())
                        {
                            if (e.mKind == EdgeKind::eWell && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[at].mLine)
                            {
                                out = nav.Nodes()[e.mFrom].mX;
                            }
                        }
                        const s32 park = std::abs(nav.Nodes()[ends[0]].mX - out) > std::abs(nav.Nodes()[ends[1]].mX - out) ? ends[0] : ends[1];
                        if (std::abs(nav.Nodes()[park].mX - me->mX) <= 2 * cell)
                        {
                            bot.Log("the Paramite is at the end of its floor at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + ": stay, and it is let go");
                            mSay = 3;
                            mPulled++;
                            return TaskStep::Do(Prim::Wait(1));
                        }
                        next = park;
                    }
                    std::vector<Domain::ParaLeg> legs;
                    if (!Domain::ParamiteRoute(nav, world, at, next, &legs) || legs.empty())
                    {
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    mLeg = legs[0].mKind;
                    mLegTo = legs[0].mTo;
                    mLegX = legs[0].mX;
                    mLegFrames = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                // AE, saving them: then to the screen of the other Paramites, and what they are told (Domain::ParamiteOrdersFrom,
                // Paramite::Brain_8_ControlledByGameSpeak: "All o' ya" has each on the screen turn to it and listen, "Work" jump
                // up at what is over it, "Follow me" walk toward it to its floor's end; it is back on its round after a pull).
                // Measured in the Mudomo vault's path 14 from the plate at 412,379: the two pulls 60 frames after "Work", the
                // two at 637 30 frames after "Follow me".
                if (tour.empty() && mOrders && mTalk < 10)
                {
                    const auto heardPulled = [&](const std::vector<u32>& ids)
                    {
                        bool all = true;
                        for (const u32 id : ids)
                        {
                            const Entity* r = world.Find(id);
                            all = all && r && world.Switch(r->mSwitch) != 0;
                        }
                        return all;
                    };
                    const auto say = [&](u32 word, s32 next, const char* what)
                    {
                        bot.Log(std::string("the Paramite at ") + std::to_string(me->mX) + "," + std::to_string(me->mY) + " says " + what);
                        mTalk = next;
                        mTalkFrames = 0;
                        mWait = 30;
                        return TaskStep::Do(Prim::Wait(3, word));
                    };
                    mTalkFrames++;
                    switch (mTalk)
                    {
                        case 0:
                            if (mOrd.mTalk < 0 && !Domain::ParamiteOrdersFrom(nav, world, mParamite, at, mOrd))
                            {
                                bot.Log("no Paramites to have pull rings by GameSpeak from here");
                                mTalk = 10;
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            bot.Log("to " + std::to_string(nav.Nodes()[mOrd.mTalk].mX) + "," + std::to_string(nav.Nodes()[mOrd.mTalk].mY) + " to have " + std::to_string(mOrd.mHeard.size()) +
                                    " Paramites pull " + std::to_string(mOrd.mWork.size()) + " rings where they stand and " + std::to_string(mOrd.mFollow.size()) + " where they follow it to");
                            mTalk = 1;
                            mTalkFrames = 0;
                            return TaskStep::Do(Prim::Wait(1));
                        case 1:
                        {
                            if (at != mOrd.mTalk)
                            {
                                std::vector<Domain::ParaLeg> legs;
                                if (mTalkFrames > 1500 || !Domain::ParamiteRoute(nav, world, at, mOrd.mTalk, &legs) || legs.empty())
                                {
                                    return giveUp("no way for the Paramite to where it is to speak");
                                }
                                mLeg = legs[0].mKind;
                                mLegTo = legs[0].mTo;
                                mLegX = legs[0].mX;
                                mLegFrames = 0;
                                static const char* const kLegs[] = {"walk", "web up", "web down", "hop", "drop"};
                                bot.Log(std::string("Paramite: ") + kLegs[mLeg] + " to " + std::to_string(nav.Nodes()[mLegTo].mX) + "," + std::to_string(nav.Nodes()[mLegTo].mY));
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            return say(Btn::eSpeak6, 2, "all of you");
                        }
                        case 2:
                            return say(Btn::eSpeak4, 3, "work");
                        case 3:
                            if (!heardPulled(mOrd.mWork) && mTalkFrames < 240)
                            {
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            bot.Log(heardPulled(mOrd.mWork) ? "the rings over them are pulled" : "the rings over them were not pulled");
                            mPulled += heardPulled(mOrd.mWork) ? static_cast<s32>(mOrd.mWork.size()) : 0;
                            if (mOrd.mFollow.empty())
                            {
                                mTalk = 10;
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            mTalk = 4;
                            mTalkFrames = 0;
                            // (back from their pull: a moment first)
                            mWait = 20;
                            return TaskStep::Do(Prim::Wait(1));
                        case 4:
                            return say(Btn::eSpeak6, 5, "all of you");
                        case 5:
                            mHeardX.clear();
                            mTalkStill = 0;
                            return say(Btn::eSpeak2, 6, "follow me");
                        case 6:
                        {
                            // (until none of them has moved for a while: they stop where their floor ends)
                            std::vector<s32> xs;
                            for (const u32 id : mOrd.mHeard)
                            {
                                s32 x = -1;
                                for (const ParamiteAt& p : world.mParamites)
                                {
                                    x = p.mId == id ? p.mX : x;
                                }
                                xs.push_back(x);
                            }
                            mTalkStill = xs == mHeardX ? mTalkStill + 1 : 0;
                            mHeardX = xs;
                            if ((mTalkStill < 20 || mTalkFrames < 40) && mTalkFrames < 300)
                            {
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            return say(Btn::eSpeak4, 7, "work");
                        }
                        case 7:
                            if (!heardPulled(mOrd.mFollow) && mTalkFrames < 240)
                            {
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            bot.Log(heardPulled(mOrd.mFollow) ? "the rings where they followed it to are pulled" : "the rings where they followed it to were not pulled");
                            mPulled += heardPulled(mOrd.mFollow) ? static_cast<s32>(mOrd.mFollow.size()) : 0;
                            mTalk = 10;
                            return TaskStep::Do(Prim::Wait(1));
                        default:
                            mTalk = 10;
                            return TaskStep::Do(Prim::Wait(1));
                    }
                }
                if (tour.empty())
                {
                    bot.Log(std::to_string(mPulled) + " rings pulled and no more to get to: letting the Paramite go at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
                    mPhase = 4;
                    mFrames = 0;
                    return TaskStep::Do(Prim::Wait(4));
                }
                mRing = tour[0];
                mWas = world.Switch(world.Find(mRing)->mSwitch);
                mPulls = 0;
                bot.Log("the Paramite at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " goes for ring #" + std::to_string(mRing) + " at " + std::to_string(world.Find(mRing)->CentreX()));
            }
            ring = world.Find(mRing);
            const s32 under = Domain::UseNode(nav, *ring, nullptr);
            if (at != under || std::abs(ring->CentreX() - me->mX) > cell / 2)
            {
                std::vector<Domain::ParaLeg> legs;
                if (at == under)
                {
                    // (under it but not straight under)
                    const s32 dx = ring->CentreX() - me->mX;
                    return TaskStep::Do(Prim::Wait(2, dx > 0 ? right : left));
                }
                if (!Domain::ParamiteRoute(nav, world, at, under, &legs) || legs.empty())
                {
                    return giveUp("no way for the Paramite to ring #" + std::to_string(mRing));
                }
                mLeg = legs[0].mKind;
                mLegTo = legs[0].mTo;
                mLegX = legs[0].mX;
                mLegFrames = 0;
                static const char* const kNames[] = {"walk", "web up", "web down", "hop", "drop"};
                bot.Log(std::string("Paramite: ") + kNames[mLeg] + " to " + std::to_string(nav.Nodes()[mLegTo].mX) + "," + std::to_string(nav.Nodes()[mLegTo].mY));
                return TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 3;
            if (++mPulls > 8)
            {
                return giveUp("the Paramite could not pull ring #" + std::to_string(mRing));
            }
            // (up jumps it at the ring; it hangs on a moment and the switch is set as it lets go)
            return TaskStep::Do(Prim::Wait(mPulls % 2 ? 3 : 40, mPulls % 2 ? static_cast<u32>(Btn::eUp) : 0u));
        }
        case 4:
            if (!me)
            {
                mPhase = 5;
                mFrames = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (me->mMotion != 0 && me->mMotion != 29 && mFrames < 60)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return TaskStep::Do(Prim::Wait(me->mMotion == 29 ? 2 : 20, Btn::eChant));
        default:
            if (!bot.Abe().Settled() && mFrames < 200)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return mPulled > 0 ? TaskStep::Done() : TaskStep::Failed("no ring was pulled");
    }
}

} // namespace Bot

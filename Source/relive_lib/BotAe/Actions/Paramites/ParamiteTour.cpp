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

namespace BotAe {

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
            // Fleeches awake on its level that it can walk to: after the nearest, and eaten (down, with no web
            // there, eats what is a cell ahead of it: Paramite.cpp, Motion_40_Eating). The walkthrough of the first
            // Mudomo vault: "running up to them and eating them all by repeatedly pressing down". Left alone they
            // go for him where he stands chanting (measured there: bitten to 69 in 100 by the time it was let go).
            {
                const RockAt* prey = nullptr;
                for (const RockAt& f : world.mFleechesAwake)
                {
                    if (f.mHalf != me->mHalf || std::abs(f.mY - me->mY) > 20 || std::abs(f.mX - me->mX) > 700 || Domain::WallBetween(nav, me->mX, f.mX, me->mY, me->mHalf) || Domain::GateBetween(nav, world, me->mX, f.mX, me->mY, me->mHalf))
                    {
                        continue;
                    }
                    // (not one it stood at the floor's end over and could not eat: the others first. The Mudomo
                    // vault's path 11: at 412 with a Fleech at 412 for 2,250 frames, three more left alive on the
                    // floor he then came down onto.)
                    if (mSkipPreyFor > 0 && std::abs(f.mX - mSkipPreyX) <= 30)
                    {
                        continue;
                    }
                    bool uneatable = false;
                    for (const s32 x : mUneatable)
                    {
                        uneatable = uneatable || std::abs(f.mX - x) <= 30;
                    }
                    if (uneatable)
                    {
                        continue;
                    }
                    // (floor all the way to it)
                    bool floor = true;
                    for (s32 x = std::min(me->mX, f.mX); floor && x <= std::max(me->mX, f.mX); x += cell)
                    {
                        floor = Domain::ParamiteFloor(nav, world, x, me->mY, me->mHalf) >= 0;
                    }
                    // (the one nearest to him where he stands chanting on that floor: those are after him, and
                    // the ones that run from it can wait)
                    const s32 from = std::abs(bot.Abe().mY - me->mY) <= 20 ? bot.Abe().mX : me->mX;
                    if (floor && (!prey || std::abs(f.mX - from) < std::abs(prey->mX - from)))
                    {
                        prey = &f;
                    }
                }
                mSkipPreyFor = std::max(0, mSkipPreyFor - 1);
                const bool onFloor = me->mMotion <= 4 || (me->mMotion >= 7 && me->mMotion <= 10) || me->mMotion == 40;
                if (prey && onFloor && at >= 0 && mHunt < 2500)
                {
                    mHunt++;
                    mLeg = -1;
                    const s32 dx = prey->mX - me->mX;
                    // (walked after and no nearer for 30 turns: it runs from the Paramite at the Paramite's walk, three
                    // cells ahead, the length of the floor. At a run then, where there is the room for one. The Mudomo
                    // vault's path 11: followed so from 562 to 1534, and every Fleech alive when he came down.)
                    mChaseStill = std::abs(dx) + 3 >= mChaseDx ? mChaseStill + 1 : 0;
                    mChaseDx = std::abs(dx);
                    const bool flees = mChaseStill > 30;
                    // (got no nearer in 60 turns, where it stands: that one is left for now. The Mudomo vault's
                    // path 11 in the run from the Mines: held left at 412 against the floor's end for 2,250
                    // frames after one that was said to be at 412, with three more alive along the floor.)
                    if (me->mX == mHuntLastX)
                    {
                        if (++mHuntStill > 60)
                        {
                            mHuntStill = 0;
                            mSkipPreyX = prey->mX;
                            mSkipPreyFor = 900;
                            mUneatable.push_back(prey->mX);
                            bot.Log("the Paramite gets no nearer the Fleech at " + std::to_string(prey->mX) + ": the others first");
                            return TaskStep::Do(Prim::Wait(1));
                        }
                    }
                    else
                    {
                        mHuntStill = 0;
                        mHuntLastX = me->mX;
                    }
                    if (mHunt % 25 == 1)
                    {
                        bot.Log("Paramite at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " motion " + std::to_string(me->mMotion) + " after the Fleech at " + std::to_string(prey->mX) + " (" + std::to_string(mHunt) + ")");
                    }
                    const u32 toward = dx > 0 ? right : left;
                    // (from a run it bites its way through all of them it touches, a frame at a time: Motion_31,
                    // had with the action button while the run is held. One at a time with a few of them at it
                    // costs it its life: each of their hits takes 0.15 of it. Measured in the first Mudomo vault:
                    // eating at four of them against the wall, it was dead in 40 frames.)
                    // (only with floor for six cells past the Fleech: a run is not stopped by the end of a floor,
                    // and it went off the end of the first vault's top floor after one, down two floors to where
                    // there was no way back to its ring. Near an end it walks up and eats.)
                    bool room = true;
                    for (s32 k = 1; room && k <= 6; k++)
                    {
                        const s32 x = prey->mX + (dx > 0 ? k : -k) * cell;
                        // (a wall past it is as good as floor: it stops the run. Against a wall is where they
                        // stand and fight, several at once.)
                        if (Domain::WallBetween(nav, prey->mX, x, me->mY, me->mHalf))
                        {
                            break;
                        }
                        room = Domain::ParamiteFloor(nav, world, x, me->mY, me->mHalf) >= 0;
                    }
                    // (nor with him in the way of the run: what it bites at a run it bites whoever it is. Measured
                    // in the first vault: dead at 1728 with the Fleeches between him and the wall.)
                    {
                        const AbeState& abe = bot.Abe();
                        const s32 lo = std::min(me->mX, prey->mX + (dx > 0 ? 6 : -6) * cell) - cell;
                        const s32 hi = std::max(me->mX, prey->mX + (dx > 0 ? 6 : -6) * cell) + cell;
                        if (abe.mHalfScale == me->mHalf && std::abs(abe.mY - me->mY) <= 40 && abe.mX >= lo && abe.mX <= hi)
                        {
                            room = false;
                        }
                    }
                    const u32 run = room ? static_cast<u32>(Btn::eRun) : 0u;
                    // (and nothing held with the floor's end two cells ahead, four at a run: a Fleech that goes
                    // off the end is not followed)
                    {
                        const bool fast = me->mMotion == 3 || me->mMotion == 9 || me->mMotion == 31;
                        bool edge = false;
                        for (s32 k = 1; k <= (fast ? 5 : 2); k++)
                        {
                            const s32 x = me->mX + (dx > 0 ? k : -k) * cell;
                            if (Domain::WallBetween(nav, me->mX, x, me->mY, me->mHalf))
                            {
                                break;
                            }
                            edge = edge || Domain::ParamiteFloor(nav, world, x, me->mY, me->mHalf) < 0;
                        }
                        if (edge && (dx < 0) == me->mFacesLeft)
                        {
                            if (me->mMotion == 0 && std::abs(dx) <= cell * 7 / 4)
                            {
                                if (++mEatTries > 6)
                                {
                                    mEatTries = 0;
                                    mSkipPreyX = prey->mX;
                                    mSkipPreyFor = 900;
                                    mUneatable.push_back(prey->mX);
                                    return TaskStep::Do(Prim::Wait(1));
                                }
                                return TaskStep::Do(Prim::Wait(12, Btn::eDown));
                            }
                            // (it is let be, and the way gone on with)
                            if (me->mMotion == 0)
                            {
                                mHunt += 50;
                                prey = nullptr;
                            }
                            else
                            {
                                return TaskStep::Do(Prim::Wait(1));
                            }
                        }
                    }
                    if (prey)
                    {
                    if (me->mMotion == 31)
                    {
                        return TaskStep::Do(Prim::Wait(1, room ? toward | run : 0u));
                    }
                    if (me->mMotion != 0 && me->mMotion != 40)
                    {
                        if (std::abs(dx) > cell && (dx < 0) == me->mFacesLeft)
                        {
                            const bool running = me->mMotion == 3 || me->mMotion == 9;
                            if (running && !room)
                            {
                                // (out of the run)
                                return TaskStep::Do(Prim::Wait(1));
                            }
                            const u32 bite = running && std::abs(dx) <= 5 * cell ? static_cast<u32>(Btn::eAction) : 0u;
                            return TaskStep::Do(Prim::Wait(1, toward | (std::abs(dx) > 3 * cell || running || flees ? run : 0u) | bite));
                        }
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    if ((dx < 0) != me->mFacesLeft)
                    {
                        return TaskStep::Do(Prim::Wait(1, toward));
                    }
                    if (std::abs(dx) > cell * 7 / 4)
                    {
                        return TaskStep::Do(Prim::Wait(2, toward | (std::abs(dx) > 3 * cell || flees ? run : 0u)));
                    }
                    return TaskStep::Do(Prim::Wait(12, Btn::eDown));
                    }
                }
            }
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
                        // (at a walk up to Fleeches that sleep: they wake as it comes by, and from a walk it is
                        // stopped among them and eats them where they come down. At a run it was carried on
                        // past them, and they were off to where he stands before it had turned.)
                        bool sleepers = false;
                        for (const RockAt& f : world.mFleechesAsleep)
                        {
                            const s32 ahead = (f.mX - me->mX) * (dx > 0 ? 1 : -1);
                            sleepers = sleepers || (f.mHalf == me->mHalf && std::abs(f.mY - me->mY) < 150 && ahead > -2 * cell && ahead < 14 * cell);
                        }
                        if (std::abs(dx) > 8 * cell && !sleepers)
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
                    // To where each Fleech of these floors is kept, the nearest first: the ones that are there
                    // come at it or run, and are hunted as they are seen
                    s32 next = -1;
                    s32 nextCost = 0;
                    for (const Entity& f : world.mEntities)
                    {
                        if (f.mKind != EntityKind::eFleech || f.mGone || f.mInputs[1] != 0 || f.mHalf != me->mHalf || mBeenTo.count(f.mId) != 0)
                        {
                            continue;
                        }
                        const s32 on = nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30);
                        s32 cost = 0;
                        // (one it can't get to is left: not counted eaten. The second Mudomo vault: the four by the locks,
                        // behind a shut gate from it, were counted eaten, and were awake on the floor he came down onto.)
                        if (on < 0 || !Domain::ParamiteRoute(nav, world, at, on, nullptr, &cost))
                        {
                            continue;
                        }
                        if (cost <= 3)
                        {
                            mBeenTo.insert(f.mId);
                            continue;
                        }
                        if (next < 0 || cost < nextCost)
                        {
                            next = on;
                            nextCost = cost;
                        }
                    }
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
                    // (not while a Fleech of its floor is still alive: to where that one is now, a few times over.
                    // Been to where each is kept is not eaten. The second Mudomo vault in the run from the Mines:
                    // let go with Fleeches left, which were counted eaten and had Abe by the well.)
                    if (next < 0 && mHuntRounds < 4)
                    {
                        const RockAt* left = nullptr;
                        for (const std::vector<RockAt>* list : {&world.mFleechesAwake, &world.mFleechesAsleep})
                        {
                            for (const RockAt& f : *list)
                            {
                                // (not one it could not get at: gone back to against the end of the floor at 412, it was
                                // eaten there, the four by the locks never got to)
                                bool uneatable = false;
                                for (const s32 x : mUneatable)
                                {
                                    uneatable = uneatable || std::abs(f.mX - x) <= 30;
                                }
                                if (!uneatable && f.mHalf == me->mHalf && std::abs(f.mY - me->mY) <= 20 && !Domain::WallBetween(nav, me->mX, f.mX, me->mY, me->mHalf) && (!left || std::abs(f.mX - me->mX) < std::abs(left->mX - me->mX)))
                                {
                                    left = &f;
                                }
                            }
                        }
                        const s32 to = left ? Domain::ParamiteFloor(nav, world, left->mX, me->mY, me->mHalf) : -1;
                        if (to >= 0 && to != at)
                        {
                            mHuntRounds++;
                            bot.Log("a Fleech of its floor is still alive at " + std::to_string(left->mX) + ": after it again");
                            next = to;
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
                            for (const Entity& f : world.mEntities)
                            {
                                if (f.mKind == EntityKind::eFleech && mBeenTo.count(f.mId) != 0)
                                {
                                    bot.FleechKilled(f.mId);
                                }
                            }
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

} // namespace BotAe

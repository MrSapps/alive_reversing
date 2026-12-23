#include <cmath>
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
#include "../Use/Use.hpp"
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

s32 RescueTask::FollowerSetOff(s32 mudX, s32 abeX, bool turns, bool half)
{
    // (it stands while he is two cells from it or less, Mudokon::Brain_10_ListeningToAbe's sub-state 3, and walks after him as
    // soon as he is further: some 2 frames from his press to his first step (10 more for a turn first), 2.8 a frame on, then
    // 1 to 3 frames before it moves. Measured in RuptureFarms' path 15, Secret A: #15016 at 1489, he at 1439 facing it, the
    // walk off to the left pressed at 3025 (en8) and 7318 (en0): it moved at 3039 and 7334.)
    const s32 grid = NavGraph::GridStep(half);
    const s32 gap = std::abs(mudX - abeX);
    const s32 out = std::max(0, 2 * grid + 1 - gap);
    return 2 + (turns ? 10 : 0) + (out * 10 + 27) / 28 + 1;
}

bool RescueTask::SawFlipLever(Bot& bot, const SweepAt& saw)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* mud = world.Find(mMud);
    // The levers that turn the saw's switch: its own, and (AO, saving them) those of a timer trigger that passes theirs on to it,
    // with what they set (RuptureFarms' path 15, Secret A: Lever#15009 of sw12 turns sw13 and sw14 through timer trigger 15008)
    struct Flip
    {
        const Entity* mLever;
        s32 mWant;
        bool mTimed;
    };
    std::vector<Flip> flips;
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind != EntityKind::eLever && e.mKind != EntityKind::ePullRing) || e.mGone)
        {
            continue;
        }
        if (e.mSwitch == saw.mFlipSwitch && (e.mOp == 2 || e.mOp == (saw.mFlipValue ? 0 : 1)))
        {
            flips.push_back({&e, saw.mFlipValue, false});
            continue;
        }
        if (e.mOp != 2 || e.mSwitch <= 1 || !mud || bot.IsAe() || !bot.SavesMudokons() || TimedFlipShuts(nav, world, e.mSwitch, saw.mFlipSwitch, mud->mLiveX, (saw.mX1 + saw.mX2) / 2, mud->mLiveY, mud->mHalf))
        {
            continue;
        }
        for (const Entity& logic : world.mEntities)
        {
            if (logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mInputs[0] == e.mSwitch && logic.mSwitch == saw.mFlipSwitch && (world.Switch(saw.mFlipSwitch) ? 1 : 0) != saw.mFlipValue)
            {
                flips.push_back({&e, world.Switch(e.mSwitch) ? 0 : 1, true});
                break;
            }
        }
    }
    // (the nearest first, by the ways as they are: a timer's lever beside him before a lever of the saw's own switch round the
    // level, which would leave the Mudokon behind)
    std::vector<std::pair<s32, std::size_t>> byCost;
    for (std::size_t i = 0; i < flips.size(); i++)
    {
        const Entity& e = *flips[i].mLever;
        const s32 side = !bot.IsAe() && bot.SavesMudokons() && e.mKind == EntityKind::eLever ? UseTask::SweepFreeSide(nav, world.mSweeps, e, -1) : -1;
        const s32 node = Domain::UseNode(nav, e, nullptr, side);
        std::vector<s32> way;
        s32 total = 0;
        if (node >= 0 && bot.AbeNode() >= 0 && (bot.AbeNode() == node || nav.FindPath(bot.AbeNode(), node, bot.EdgeCostFn(), way, &total)))
        {
            byCost.push_back({bot.AbeNode() == node ? 0 : total, i});
        }
    }
    std::stable_sort(byCost.begin(), byCost.end(), [](const std::pair<s32, std::size_t>& a, const std::pair<s32, std::size_t>& b)
                     { return a.first < b.first; });
    std::vector<Flip> ordered;
    for (const std::pair<s32, std::size_t>& c : byCost)
    {
        ordered.push_back(flips[c.second]);
    }
    for (const Flip& flip : flips)
    {
        bool have = false;
        for (const Flip& o : ordered)
        {
            have = have || o.mLever == flip.mLever;
        }
        if (!have)
        {
            ordered.push_back(flip);
        }
    }
    for (s32 pass = 0; pass < 2; pass++)
    {
        for (const Flip& flip : ordered)
        {
            const Entity& e = *flip.mLever;
            const s32 side = !bot.IsAe() && bot.SavesMudokons() && e.mKind == EntityKind::eLever ? UseTask::SweepFreeSide(nav, world.mSweeps, e, -1) : -1;
            const s32 node = Domain::UseNode(nav, e, nullptr, side);
            std::vector<s32> path;
            // (by the ways as they are; a lever of its own switch then by any way there, banned or not: a way under the saw
            // itself, banned as the lead found no time to get through with the Mudokon after him, is one he rolls under alone)
            bool found = pass == 0 && node >= 0 && bot.AbeNode() >= 0 && (bot.AbeNode() == node || nav.FindPath(bot.AbeNode(), node, bot.EdgeCostFn(), path));
            if (pass == 1 && !flip.mTimed && node >= 0 && bot.AbeNode() >= 0 && nav.FindPath(bot.AbeNode(), node, nullptr, path))
            {
                // (the ways under this saw banned as the lead found no time with it: ways again, its timing to be turned by the lever)
                for (const s32 k : path)
                {
                    const NavEdge& pe = nav.Edges()[static_cast<std::size_t>(k)];
                    const s32 x1 = std::min(nav.Nodes()[pe.mFrom].mX, nav.Nodes()[pe.mTo].mX);
                    const s32 x2 = std::max(nav.Nodes()[pe.mFrom].mX, nav.Nodes()[pe.mTo].mX);
                    if (bot.Banned(k) && x2 >= saw.mX1 - 15 && x1 <= saw.mX2 + 15)
                    {
                        bot.UnbanEdge(k);
                    }
                }
                found = nav.FindPath(bot.AbeNode(), node, bot.EdgeCostFn(), path);
            }
            if (found)
            {
                bot.Log("the saw of " + std::to_string(saw.mX1) + ".." + std::to_string(saw.mX2) + " over Mudokon#" + std::to_string(mMud) + "'s way never rests as switch " + std::to_string(saw.mFlipSwitch) +
                        " is: turned to " + std::to_string(saw.mFlipValue) + " with " + std::string(EntityKindName(e.mKind)) + "#" + std::to_string(e.mId) + (flip.mTimed ? " and its timer" : "") + " first");
                mSawFlips++;
                mDropEdge = -1;
                mDropGo.reset();
                mSawFlip = std::make_unique<UseTask>(e.mId, flip.mWant);
                mSawFlipWait = true;
                return true;
            }
        }
    }
    return false;
}

bool RescueTask::TimedFlipShuts(const NavGraph& nav, const World& world, s32 leverSwitch, s32 flipSwitch, s32 mudX, s32 aheadX, s32 floorY, bool half)
{
    // (the other switches the lever's timer turns with it: a door or wall of one of them across the floor between the Mudokon and
    // where it goes on to, open now, would shut on it)
    for (const Entity& logic : world.mEntities)
    {
        if (logic.mKind != EntityKind::eSwitchLogic || !logic.mHoldOnly || logic.mInputs[0] != leverSwitch || logic.mSwitch <= 1 || logic.mSwitch == flipSwitch)
        {
            continue;
        }
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const s32 fx = (f.mX1 + f.mX2) / 2;
            const bool open = (world.Switch(f.mSwitch) != 0) == f.mStartClosed;
            if (f.mKind == FeatureKind::eBarrier && f.mSwitch == logic.mSwitch && f.mHalf == half && open && fx > std::min(mudX, aheadX) && fx < std::max(mudX, aheadX) && floorY >= f.mY1 - 10 &&
                floorY - (half ? 30 : 60) <= f.mY2)
            {
                return true;
            }
        }
    }
    return false;
}

const SweepAt* RescueTask::GaplessSaw(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half)
{
    // (a Mudokon walks 2.9 a frame (FollowerSwept): under a saw's box of some 24 that is 9 frames, and the saw is down on its
    // head for all but a few of its stroke's: only its rest lets it by)
    static const s32 kFlipRest = 30;
    const s32 tall = half ? 30 : 60;
    for (const SweepAt& sweep : sweeps)
    {
        const s32 rest = sweep.mNextRest >= 0 ? sweep.mNextRest : sweep.mRest;
        const s32 bottom = sweep.mY2 + sweep.mOffset / 256;
        if (sweep.mHalf != half || !sweep.mVertical || sweep.mFlipSwitch <= 1 || rest > 0 || sweep.mFlipRest < kFlipRest || sweep.mX2 < std::min(mudX, toX) ||
            sweep.mX1 > std::max(mudX, toX) || sweep.mY1 > floorY || bottom < floorY - tall)
        {
            continue;
        }
        return &sweep;
    }
    return nullptr;
}

bool RescueTask::PocketBeforeSaw(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32& abeCell, s32& mudCell, const SweepAt** far, s32* pastCell)
{
    abeCell = -1;
    mudCell = -1;
    if (pastCell)
    {
        *pastCell = -1;
    }
    const s32 tall = half ? 30 : 60;
    const s32 dir = toX < mudX ? -1 : 1;
    // (over the floor, by its box: x1..x2 along the way from the Mudokon)
    const auto over = [&](const SweepAt& sweep)
    {
        return sweep.mHalf == half && sweep.mVertical && sweep.mY1 <= floorY && sweep.mY2 + sweep.mOffset / 256 >= floorY - tall && sweep.mX2 >= std::min(mudX, toX) && sweep.mX1 <= std::max(mudX, toX);
    };
    // (how far along the way from the Mudokon its box begins)
    const auto along = [&](const SweepAt& sweep)
    {
        return dir < 0 ? mudX - sweep.mX2 : sweep.mX1 - mudX;
    };
    const SweepAt* gapless = nullptr;
    for (const SweepAt& sweep : sweeps)
    {
        const std::vector<SweepAt> one{sweep};
        if (over(sweep) && along(sweep) > 0 && GaplessSaw(one, mudX, toX, floorY, half) && (!gapless || along(sweep) < along(*gapless)))
        {
            gapless = &sweep;
        }
    }
    if (!gapless)
    {
        return false;
    }
    // Another of its switch nearer to the Mudokon that rests as the switch is and does not the other way: turned now, the
    // Mudokon could not get past that one
    const SweepAt* nearer = nullptr;
    for (const SweepAt& sweep : sweeps)
    {
        const s32 rest = sweep.mNextRest >= 0 ? sweep.mNextRest : sweep.mRest;
        if (&sweep != gapless && over(sweep) && sweep.mFlipSwitch == gapless->mFlipSwitch && along(sweep) > 0 && along(sweep) < along(*gapless) && rest > 0 && sweep.mFlipRest <= 0 &&
            (!nearer || along(sweep) > along(*nearer)))
        {
            nearer = &sweep;
        }
    }
    if (!nearer)
    {
        return false;
    }
    // The cells between the two that nothing comes down on (a meat saw by its middle): his next to the far one, the
    // Mudokon's a cell back (it walks on a cell past where it is told to stop: two cells off, and its stop)
    const auto clear = [&](s32 x)
    {
        for (const SweepAt& sweep : sweeps)
        {
            const s32 margin = sweep.mByMiddle ? 0 : 12;
            if (over(sweep) && x + margin >= sweep.mX1 && x - margin <= sweep.mX2)
            {
                return false;
            }
        }
        return true;
    };
    const s32 lo = dir < 0 ? gapless->mX2 : nearer->mX2;
    const s32 hi = dir < 0 ? nearer->mX1 : gapless->mX1;
    const s32 step = NavGraph::GridStep(half);
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        if (n.mHalf != half || std::abs(n.mY - floorY) > 10 || n.mX <= lo || n.mX >= hi || n.mHazard || !clear(n.mX))
        {
            continue;
        }
        const s32 back = nav.NodeAt(n.mX - dir * step, n.mY, half, 4);
        if (back < 0 || nav.Nodes()[back].mLine != n.mLine || nav.Nodes()[back].mX <= lo || nav.Nodes()[back].mX >= hi || !clear(nav.Nodes()[back].mX))
        {
            continue;
        }
        if (abeCell < 0 || (dir < 0 ? n.mX < nav.Nodes()[abeCell].mX : n.mX > nav.Nodes()[abeCell].mX))
        {
            abeCell = static_cast<s32>(i);
            mudCell = back;
        }
    }
    if (far)
    {
        *far = gapless;
    }
    // (and the first cell past the far saw that nothing comes down on: where he goes once it is turned, ahead of the Mudokon)
    for (std::size_t i = 0; pastCell && abeCell >= 0 && i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        const bool past = dir < 0 ? n.mX < gapless->mX1 && n.mX >= toX : n.mX > gapless->mX2 && n.mX <= toX;
        if (n.mLine == nav.Nodes()[abeCell].mLine && past && !n.mHazard && clear(n.mX) &&
            (*pastCell < 0 || std::abs(n.mX - (gapless->mX1 + gapless->mX2) / 2) < std::abs(nav.Nodes()[*pastCell].mX - (gapless->mX1 + gapless->mX2) / 2)))
        {
            *pastCell = static_cast<s32>(i);
        }
    }
    return abeCell >= 0;
}

bool RescueTask::FollowerSwept(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32 abeX, bool turns)
{
    const s32 first = FollowerSetOff(mudX, abeX, turns, half);
    return FollowerSweptSetOff(sweeps, mudX, toX, floorY, half, first - 1, first + 6);
}

bool RescueTask::FollowerSweptSetOff(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32 earliest, s32 latest)
{
    const s32 dir = toX < mudX ? -1 : 1;
    const s32 span = std::abs(toX - mudX);
    const s32 tall = half ? 30 : 60;
    for (const SweepAt& sweep : sweeps)
    {
        if (sweep.mHalf != half)
        {
            continue;
        }
        const s32 margin = sweep.mByMiddle ? 0 : 12;
        for (s32 setOff = earliest; setOff <= latest; setOff++)
        {
            for (s32 t = setOff; (t - setOff) * 29 <= span * 10 + 29; t++)
            {
                const s32 x = mudX + dir * std::min(span, (t - setOff) * 29 / 10);
                s32 x1 = 0;
                s32 y1 = 0;
                s32 x2 = 0;
                s32 y2 = 0;
                if (sweep.At(t, x1, y1, x2, y2) && x + margin >= x1 && x - margin <= x2 && floorY >= y1 && floorY - tall <= y2)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

s32 RescueTask::SweepFreeWait(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 abeNode, s32 towardX, s32 frames)
{
    if (abeNode < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[static_cast<std::size_t>(abeNode)];
    const s32 tall = at.mHalf ? 30 : 60;
    const auto clear = [&](const NavNode& n)
    {
        for (const SweepAt& sweep : sweeps)
        {
            const s32 margin = sweep.mByMiddle ? 0 : 12;
            if (sweep.mHalf == n.mHalf && sweep.Hits(0, frames, n.mX - margin, n.mY - tall, n.mX + margin, n.mY))
            {
                return false;
            }
        }
        return true;
    };
    if (clear(at))
    {
        return abeNode;
    }
    s32 best = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLine != at.mLine || c.mHalf != at.mHalf || c.mHazard || !clear(c))
        {
            continue;
        }
        if (best < 0)
        {
            best = static_cast<s32>(n);
            continue;
        }
        const NavNode& b = nav.Nodes()[static_cast<std::size_t>(best)];
        const s32 dc = std::abs(c.mX - at.mX);
        const s32 db = std::abs(b.mX - at.mX);
        if (dc < db || (dc == db && std::abs(c.mX - towardX) < std::abs(b.mX - towardX)))
        {
            best = static_cast<s32>(n);
        }
    }
    return best;
}

bool RescueTask::DropSwept(const SweepAt& sweep, s32 endX, s32 endY, s32 landX, s32 landY, bool half)
{
    // (a meat saw grinds only what has its middle in its box, MeatSaw::GrindUpObjects: the Mudokon's middle goes from the end to
    // where it lands, no further. RuptureFarms' path 15, Secret A: #15016 at the end of 1439,798 with the saw of 1447..1473 by it,
    // its way off to the left: a margin of 12 had the saw over its way for good, and "follow me" was never said, 900 frames.)
    const s32 margin = sweep.mByMiddle ? 0 : 12;
    const s32 tall = half ? 30 : 60;
    return sweep.Hits(30, 200, std::min(endX, landX) - margin, endY - tall, std::max(endX, landX) + margin, landY);
}

// AE, saving them: the drills that nothing stops (no switch of theirs is ever flipped: not_interactable, always on) start
// at the top of their stroke when their screen is come to, and are made again there whenever it is come back to
// (Drill::VScreenChanged). The Mudanchee vault's path 2, camera 7 (Secret 15): the drills over the Mudokons of 37,1240
// and 312,1240 were made at 1040 as the lift came onto the screen and were on them some 170 frames later, as he led
// #6000 off the lift at 1140, x/w7c/c3. So, with one of them that close to a Mudokon on his screen that isn't with him,
// and a lift near him with its other stop on another screen: away by it and back, the drills of both screens up again.
bool RescueTask::DrillRide(Bot& bot, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mRide == 3)
    {
        const TaskStep call = mRideCall->Next(bot, "");
        if (call.mKind == TaskStep::Kind::ePrim)
        {
            out = call;
            return true;
        }
        mRideCall.reset();
        mRide = 4;
        mRideGo = GoToNode(mRideTo);
        mRideGo->SetPastScrabs(true);
        bot.Log("called: straight down to the lift's stop at " + std::to_string(nav.Nodes()[mRideTo].mY) + " for them to walk onto");
    }
    if (mRide == 6)
    {
        // (the Mudokons called walk to him on the lift: not ridden away from until they are on it, or they'd step into the
        // empty shaft)
        const NavNode& low = nav.Nodes()[mRideTo];
        bool walking = false;
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mLive && mud.mFollowing && std::abs(mud.mLiveY - low.mY) <= 10 &&
                std::abs(mud.mLiveX - low.mX) > 30)
            {
                walking = true;
            }
        }
        if (walking && ++mRideWait <= 150)
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        bot.Log(walking ? "the Mudokons called aren't on the lift after 150 frames: on" : "the Mudokons called are on the lift");
        mRide = 0;
        return false;
    }
    if (mRide == 4)
    {
        TaskStep step;
        if (!RunGo(mRideGo, bot, "", step))
        {
            out = step;
            return true;
        }
        if (step.mKind != TaskStep::Kind::eFailed && bot.AbeNode() != mRideTo && ++mRides <= 12)
        {
            mRideGo = GoToNode(mRideTo);
            mRideGo->SetPastScrabs(true);
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        bot.Log("down at the lift's stop for the Mudokons called");
        mRide = 6;
        mRideWait = 0;
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (mRide == 0)
    {
        const s32 cur = bot.AbeNode();
        if (mRides >= 4 || cur < 0 || !abe.Settled() || world.mSweeps.empty())
        {
            return false;
        }
        const NavNode& at = nav.Nodes()[cur];
        const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
        // (the nearest lift on his floor, a few cells off at most, that goes off this screen)
        s32 best = -1;
        for (std::size_t e = 0; e < nav.Edges().size(); e++)
        {
            const NavEdge& lift = nav.Edges()[e];
            const NavNode& f = nav.Nodes()[lift.mFrom];
            const NavNode& t = nav.Nodes()[lift.mTo];
            if (lift.mKind != EdgeKind::eLift || f.mHalf != at.mHalf || std::abs(f.mY - at.mY) > 10 || std::abs(f.mX - at.mX) > 4 * NavGraph::GridStep(at.mHalf) ||
                nav.CameraOf(f.mX, f.mY - 5) != cam || nav.CameraOf(t.mX, t.mY - 5) == cam)
            {
                continue;
            }
            if (best < 0 || std::abs(f.mX - at.mX) < std::abs(nav.Nodes()[nav.Edges()[best].mFrom].mX - at.mX) ||
                (f.mX == nav.Nodes()[nav.Edges()[best].mFrom].mX && std::abs(t.mY - f.mY) < std::abs(nav.Nodes()[nav.Edges()[best].mTo].mY - f.mY)))
            {
                best = static_cast<s32>(e);
            }
        }
        if (best < 0)
        {
            return false;
        }
        const NavNode& from = nav.Nodes()[nav.Edges()[best].mFrom];
        // (off the screen in: the walk to the lift at some 2.5 a frame, the grab and the ride's first 30 pixels or so)
        const s32 need = std::abs(from.mX - at.mX) * 2 / 5 + 40;
        // (looked further ahead while the Mudokons may still be called: they take a while to answer and come)
        const s32 ahead = mCalls < 2 ? std::max(need + 30, 240) : need + 30;
        const Entity* close = nullptr;
        s32 when = ahead + 1;
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || mud.mGone || !mud.mLive || mud.mFollowing || nav.CameraOf(mud.mLiveX, mud.mLiveY - 5) != cam)
            {
                continue;
            }
            for (const SweepAt& sweep : world.mSweeps)
            {
                if (!sweep.mVertical || sweep.mHalf != mud.mHalf || nav.CameraOf((sweep.mX1 + sweep.mX2) / 2, sweep.mY2) != cam)
                {
                    continue;
                }
                for (s32 t = 0; t < when; t += 4)
                {
                    s32 x1 = 0;
                    s32 y1 = 0;
                    s32 x2 = 0;
                    s32 y2 = 0;
                    if (sweep.At(t, x1, y1, x2, y2) && mud.mLiveX >= x1 && mud.mLiveX <= x2 && mud.mLiveY - (mud.mHalf ? 20 : 40) <= y2 && mud.mLiveY >= y1)
                    {
                        close = &mud;
                        when = t;
                    }
                }
            }
        }
        if (!close)
        {
            return false;
        }
        // (the guide, Secret 15: "As soon as you reach the first stop, say 'All ya' then 'Follow me' ... Immediately bring the lift
        // down to the bottom before the Mudokons step into the gap in the middle")
        // (the call takes some 70 frames and they answer the follow me some 20 later: called as soon as he is back on the
        // screen by the lift, the drills just put back up, so off the screen and back first unless they are that far off.
        // Not called and then off the screen: off it, they lose attention, Brain_ListeningToAbe_State_4)
        const bool callable = mCalls < 2 && close->mMood == MudMood::eNormal && !close->mBlind && when > 60;
        if (callable && !mFresh && when <= 160 && mRides < 4)
        {
            mRides++;
            mRide = 1;
            mRideFrom = nav.Edges()[best].mFrom;
            mRideTo = nav.Edges()[best].mTo;
            mCallNext = true;
            bot.Log("the drill over Mudokon#" + std::to_string(close->mId) + " is on it within " + std::to_string(when) +
                    " frames: off the screen by the lift to " + std::to_string(nav.Nodes()[mRideTo].mY) + " and back first, then called at once");
            mRideGo = GoToNode(mRideTo);
            mRideGo->SetPastScrabs(true);
        }
        else if (callable)
        {
            s32 low = -1;
            for (const NavEdge& lift : nav.Edges())
            {
                const NavNode& t = nav.Nodes()[lift.mTo];
                if (lift.mKind == EdgeKind::eLift && t.mX == from.mX && nav.CameraOf(t.mX, t.mY - 5) == cam && t.mY > from.mY && (low < 0 || t.mY > nav.Nodes()[low].mY))
                {
                    low = lift.mTo;
                }
            }
            if (low >= 0)
            {
                mCalls++;
                mRide = 3;
                mRideTo = low;
                mFresh = false;
                mCallNext = false;
                // (all o' ya is to them all: said to one he faces, no turn first, which is some 12 frames of the
                // drills' 150)
                const Entity* talkTo = close;
                for (const Entity& mud : world.mEntities)
                {
                    if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mLive && !mud.mFollowing && mud.mMood == MudMood::eNormal && !mud.mBlind &&
                        nav.CameraOf(mud.mLiveX, mud.mLiveY - 5) == cam && std::abs(mud.mLiveY - close->mLiveY) <= 10 && (mud.mLiveX < abe.mX) == abe.mFacingLeft &&
                        (talkTo == close ? (close->mLiveX < abe.mX) != abe.mFacingLeft : false))
                    {
                        talkTo = &mud;
                    }
                }
                mRideCall = std::make_unique<RecruitTask>(talkTo->mId);
                mRideCall->SetRemote(true);
                mRideCall->SetAll(true);
                bot.Log("the drill over Mudokon#" + std::to_string(close->mId) + " at " + std::to_string(close->mLiveX) + "," + std::to_string(close->mLiveY) +
                        " is on it in " + std::to_string(when) + " frames: all o' ya and follow me from here, then down to the lift's stop at " + std::to_string(nav.Nodes()[low].mY) + " for them to come onto");
            }
        }
        if (mRide == 3)
        {
            return DrillRide(bot, out);
        }
        if (mRide == 0 && when > need + 30)
        {
            return false;
        }
        if (mRide == 0)
        {
            mRides++;
            mRide = 1;
            mRideFrom = nav.Edges()[best].mFrom;
            mRideTo = nav.Edges()[best].mTo;
            bot.Log("the drill over Mudokon#" + std::to_string(close->mId) + " at " + std::to_string(close->mLiveX) + "," + std::to_string(close->mLiveY) + " is on it within " + std::to_string(need + 30) +
                    " frames: off the screen by the lift at " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " to " + std::to_string(nav.Nodes()[mRideTo].mY) + " and back, which puts it back up");
            mRideGo = GoToNode(mRideTo);
            mRideGo->SetPastScrabs(true);
        }
    }
    if (mRide == 11)
    {
        const TaskStep call = mRideCall->Next(bot, "");
        if (call.mKind == TaskStep::Kind::ePrim)
        {
            out = call;
            return true;
        }
        mRideCall.reset();
        bot.Log("they follow: off the lift to " + std::to_string(nav.Nodes()[mRidePark].mX));
        mRide = 8;
        mRideGo = GoToNode(mRidePark);
        mRideGo->SetPastScrabs(true);
    }
    if (mRide == 8 || mRide == 9 || mRide == 10)
    {
        TaskStep step;
        if (mRideGo && !RunGo(mRideGo, bot, "", step))
        {
            out = step;
            return true;
        }
        const NavNode& stop = nav.Nodes()[mRideTo];
        bool on = false;
        bool following = false;
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mLive && std::abs(mud.mLiveY - stop.mY) <= 10 && nav.CameraOf(mud.mLiveX, mud.mLiveY - 5) == nav.CameraOf(stop.mX, stop.mY - 5))
            {
                on = on || (mud.mFollowing && std::abs(mud.mLiveX - stop.mX) <= 45);
                following = following || mud.mFollowing;
            }
        }
        if (mRide == 8)
        {
            // (they come off the lift after him)
            mRideGo.reset();
            if ((on || !abe.Settled()) && ++mRideWait <= 120)
            {
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            bot.Log("wait, to the Mudokons by him");
            mRide = 9;
            mRideWait = 0;
            out = TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            return true;
        }
        if (mRide == 9)
        {
            if (following && ++mRideWait <= 60)
            {
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            bot.Log(following ? "they still follow after 60 frames: back onto the lift all the same" : "they wait: back onto the lift");
            mRide = 10;
            mRideGo = GoToNode(mRideTo);
            mRideGo->SetPastScrabs(true);
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mRideGo.reset();
        mRide = 2;
        Prim back = Prim::Lift(nav.Nodes()[mRideFrom].mY);
        back.mKeen = true;
        out = TaskStep::Do(back);
        return true;
    }
    if (mRide == 2 && !mRideGo)
    {
        if (!abe.Settled() || std::abs(abe.mY - nav.Nodes()[mRideFrom].mY) > 3)
        {
            mRideGo = GoToNode(mRideFrom);
            mRideGo->SetPastScrabs(true);
        }
        else
        {
            bot.Log("back by the lift: the drills of this screen are at the top again");
            mRide = 0;
            mFresh = true;
            return DrillRide(bot, out);
        }
    }
    TaskStep step;
    if (!RunGo(mRideGo, bot, "", step))
    {
        out = step;
        return true;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        mRide = 0;
        return false;
    }
    const s32 want = mRide == 1 ? mRideTo : mRideFrom;
    if (bot.AbeNode() != want)
    {
        if (++mRides > 12)
        {
            mRide = 0;
            return false;
        }
        mRideGo = GoToNode(want);
        mRideGo->SetPastScrabs(true);
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (mRide == 1 && !mParked && mCallNext)
    {
        // (the guide, Secret 15: "have them stand OFF the lift, and take it down": the Mudokons with him are left here,
        // off the screen below, where they don't hear the call (Mudokon::LastGameSpeak). On it they answer it first and
        // each answer waits its turn among all that listen, 0 to 18 frames more a Mudokon (MudResponseDelay):
        // x/d, v3, the last of the two below walked some 10 frames too late.)
        const NavNode& stop = nav.Nodes()[mRideTo];
        // (they rode down with him following and were at their work again on the lift by the time it stopped, x/d v6: told
        // all o' ya and follow me first)
        s32 riders = 0;
        const Entity* idle = nullptr;
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mLive && std::abs(mud.mLiveY - abe.mY) <= 10 && std::abs(mud.mLiveX - stop.mX) <= 40)
            {
                riders++;
                idle = mud.mFollowing || idle ? idle : &mud;
            }
        }
        s32 park = -1;
        for (std::size_t n = 0; riders > 0 && n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            const s32 off = std::abs(c.mX - stop.mX);
            bool swept = false;
            for (const SweepAt& sweep : world.mSweeps)
            {
                swept = swept || (sweep.mVertical && c.mX >= sweep.mX1 - 15 && c.mX <= sweep.mX2 + 15);
            }
            // (and not toward a Scrab on the floor, shut in or not: the Mudanchee vault's path 2 at 1000, x/d v7)
            for (const ScrabAt& scrab : world.mScrabs)
            {
                swept = swept || (scrab.mHalf == stop.mHalf && std::abs(scrab.mY - stop.mY) <= 20 && (scrab.mX - stop.mX) * (c.mX - stop.mX) > 0);
            }
            if (c.mRide || c.mHazard || c.mHalf != stop.mHalf || std::abs(c.mY - stop.mY) > 10 || off < 60 || off > 125 || swept ||
                nav.CameraOf(c.mX, c.mY - 5) != nav.CameraOf(stop.mX, stop.mY - 5) || nav.AtScreenEdge(static_cast<s32>(n)))
            {
                continue;
            }
            // (as far off the lift as the floor goes clear of the drills: they stop a cell or so short of him)
            if (park < 0 || off > std::abs(nav.Nodes()[park].mX - stop.mX))
            {
                park = static_cast<s32>(n);
            }
        }
        if (riders > 0 && park < 0)
        {
            bot.Log(std::to_string(riders) + " Mudokons with him on the lift, and nowhere off it here to leave them");
        }
        mParked = riders > 0;
        if (park >= 0)
        {
            bot.Log(std::to_string(riders) + " Mudokons with him on the lift: left at " + std::to_string(nav.Nodes()[park].mX) + "," + std::to_string(nav.Nodes()[park].mY) +
                    " with a wait, off the lift, so they don't hear the call below");
            mRide = 8;
            mRideWait = 0;
            mRidePark = park;
            mRideGo = GoToNode(park);
            mRideGo->SetPastScrabs(true);
            if (idle)
            {
                mRide = 11;
                mRideGo.reset();
                mRideCall = std::make_unique<RecruitTask>(idle->mId);
                mRideCall->SetAll(true);
            }
        }
    }
    if (mRide == 11)
    {
        return DrillRide(bot, out);
    }
    if (mRide == 1)
    {
        // (back down by the rope let go of 20 short of the stop, which it comes to by itself: not carried past it and
        // back, some 15 frames)
        mRide = 2;
        mRideGo.reset();
        Prim back = Prim::Lift(nav.Nodes()[mRideFrom].mY);
        back.mKeen = true;
        out = TaskStep::Do(back);
        return true;
    }
    bot.Log("back by the lift: the drills of this screen are at the top again");
    mRide = 0;
    mFresh = true;
    return DrillRide(bot, out);
}

} // namespace BotAe

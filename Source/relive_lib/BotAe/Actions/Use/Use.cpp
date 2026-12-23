#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "../Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Moves/Table.hpp"
#include "Use.hpp"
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

s32 UseTask::SweepFreeSide(const NavGraph& nav, const std::vector<SweepAt>& sweeps, const Entity& lever, s32 side)
{
    const s32 here = Domain::UseNode(nav, lever, nullptr, side);
    const s32 there = Domain::UseNode(nav, lever, nullptr, -side);
    if (here < 0 || there < 0 || here == there)
    {
        return side;
    }
    // (a saw's stroke and rest are some 75 frames: one that comes down on the cell at all within 200)
    return SweptUseCell(nav, sweeps, here, 200) && !SweptUseCell(nav, sweeps, there, 200) ? -side : side;
}

bool UseTask::SweptUseCell(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 node, s32 frames)
{
    if (node < 0)
    {
        return false;
    }
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    const s32 tall = n.mHalf ? 30 : 60;
    for (const SweepAt& sweep : sweeps)
    {
        const s32 margin = sweep.mByMiddle ? 0 : 12;
        if (sweep.mHalf == n.mHalf && sweep.Hits(0, frames, n.mX - margin, n.mY - tall, n.mX + margin, n.mY))
        {
            return true;
        }
    }
    return false;
}

s32 UseTask::ClockOwed(const World& world, s32 sw, s32 want)
{
    s32 owed = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == sw && e.mInputs[5] > 0 && world.Switch(sw, true) == want && world.Switch(e.mSwitch, true) != want)
        {
            owed = std::max(owed, e.mInputs[5]);
        }
    }
    return owed;
}

bool UseTask::SetsAClock(const World& world, s32 sw)
{
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == sw && e.mInputs[5] > 0)
        {
            return true;
        }
    }
    return false;
}

bool UseTask::DropLandsOn(const Bot& bot, u32 lever, u32 sligId, s32 ahead)
{
    const World& world = bot.GetWorld();
    const Entity* lev = world.Find(lever);
    const Entity* drop = nullptr;
    for (const Entity& e : world.mEntities)
    {
        drop = drop ? drop : (lev && e.mKind == EntityKind::eDropper && e.mSwitch == lev->mSwitch ? &e : nullptr);
    }
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        slig = slig ? slig : (s.mId == sligId ? &s : nullptr);
    }
    if (!drop || !slig)
    {
        return false;
    }
    // Frames till it is down on the Slig's floor: the pull (the switch goes over some 8 frames into it), and the fall
    // (FallingItem.cpp: 1.8 more a frame, at most 20)
    const s32 scale = drop->mHalf ? 2 : 1;
    s32 frames = 8 + ahead;
    s32 fell = 0;
    for (s32 v = 0; fell < (slig->mY - drop->mY1) * 100 && frames < 200 + ahead; frames++)
    {
        v = std::min(v + 180 / scale, 2000 / scale);
        fell += v;
    }
    // Where the Slig is by then, walking (Slig's walk: some 3 a frame, 1.5 at half size; AO's 2.77, measured in the
    // Scrabanian Temple's path 3 from 1508 to 1425 in 30 frames: over the 69 frames of a timed pull the 3 put it 20 out,
    // and it never came right), and whether that is under it (its box and the Slig's, half a cell either way)
    const bool walking = slig->mMotion == 2;
    const s32 pace = bot.IsAe() ? 300 : 277;
    // (AO's stops at the pull, 15 frames into it, and stands there as the rock comes down: the Scrabanian Temple's path
    // 3, pulled with it at 1430 walking to the crack at 1341, it stopped at 1389 and stood some 55 frames)
    const s32 walks = bot.IsAe() ? frames : std::min(frames, ahead + 15);
    const s32 walked = walking ? (slig->mFacingLeft ? -1 : 1) * walks * pace / 100 / scale : 0;
    return walking && std::abs(slig->mX + walked - drop->CentreX()) <= 12 / scale;
}

s32 UseTask::SideByFrames(const SideWay& left, const SideWay& right, s32 asked)
{
    const auto frames = [](const SideWay& w)
    {
        return (w.mCells > 0 ? 3 + 9 * w.mCells : 0) + (w.mTurnFirst ? 10 : 0) + (w.mArrivesFacingLeft != w.mPullFacingLeft ? 10 : 0);
    };
    const s32 l = frames(left);
    const s32 r = frames(right);
    return l < r ? -1 : r < l ? 1 : asked;
}

UseTask::SideWay UseTask::EndOfWay(const NavGraph& nav, const std::vector<s32>& path, bool facingLeftNow, bool pullFacingLeft)
{
    SideWay way;
    way.mPullFacingLeft = pullFacingLeft;
    way.mArrivesFacingLeft = facingLeftNow;
    for (std::size_t k = path.size(); k > 0 && nav.Edges()[path[k - 1]].mKind == EdgeKind::eWalk; k--)
    {
        way.mCells++;
    }
    if (!path.empty())
    {
        way.mArrivesFacingLeft = nav.Edges()[path.back()].mLeft;
        // (the edge before the walk, a drop or a jump, leaves him facing the way it went)
        if (way.mCells > 0)
        {
            // (with nothing before the walk, the way he stands now)
            way.mTurnFirst = path.size() > static_cast<std::size_t>(way.mCells) ? nav.Edges()[path[path.size() - static_cast<std::size_t>(way.mCells) - 1]].mLeft != way.mArrivesFacingLeft : facingLeftNow != way.mArrivesFacingLeft;
        }
    }
    return way;
}

TaskStep UseTask::Next(Bot& bot, const std::string& lastFailed)
{
    // (AO: pulled from under the hoist by a lever that sets a flying mine going round its floor: up it at once, and up the
    // one over it, before the mine is round, not timed against the mine's lap. Scrabania's path 7, the lever of 34 at 1414,2218:
    // timed, the climb was never clear, he fled along the floor to 1339 and the mine had him at 1364, 2 deaths and the
    // way given up. "Flip the lever. Climb up to avoid the mine you just activated and get back on your Elum.")
    if (mClimbing)
    {
        const AbeState& abe = bot.Abe();
        if (!abe.Settled() && ++mClimbFrames < 400)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        const s32 here = bot.AbeNode();
        bool up = false;
        for (const NavEdge& e : here >= 0 && mClimbs > 0 ? bot.Nav().Edges() : NoneOf<NavEdge>())
        {
            up = up || (e.mFrom == here && e.mKind == EdgeKind::eHoistUp);
        }
        if (up && ++mClimbFrames < 400)
        {
            if (mClimbs == 2)
            {
                bot.Log("the lever of #" + std::to_string(mEntity) + " sets a flying mine going: up the hoist at once");
            }
            mClimbs--;
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        const Entity* lever = bot.GetWorld().Find(mEntity);
        return lever && bot.GetWorld().Switch(lever->mSwitch) != 0 ? TaskStep::Done() : TaskStep::Failed("the lever was not pulled");
    }
    // (pulled, with a chasing Slig on its way: run held from now, through the end of the pull. Run after the pull had
    // ended, he was shot in the air off the ledge: Zulag 2's path 2.)
    if (mPulled)
    {
        if (!mRunning)
        {
            mRunning = MakeRunOffTask(mRunOff < 0);
        }
        const TaskStep step = mRunning->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        return (bot.GetWorld().Find(mEntity) && bot.GetWorld().Switch(bot.GetWorld().Find(mEntity)->mSwitch)) != 0 ? TaskStep::Done() : TaskStep::Failed("the lever was not pulled");
    }
    const Entity* entity = bot.GetWorld().Find(mEntity);
    if (!entity)
    {
        return TaskStep::Failed("no such entity");
    }
    // (AE, saving them: the switch as the game has it for one of a gate taken away for good (World::mGatesGone), which
    // World counts as at the gate's opening value whatever it does after: pulled, the lever looked not done. The Mudanchee
    // hub's Lever#9005, set_false on sw144 of slam door #9017 (gone once Lever#9018 opened it): pulled four times, the
    // drill of 974..1076,1100 over it each time further on, until he stood up into it as it turned, every try (e3, x2).)
    // (only for a use that sets it away from that value: one for the value itself is done as before, the Mudomo trial's)
    const auto gone = bot.GetWorld().mGatesGone.find(entity->mSwitch);
    const bool goneGate = bot.IsAe() && bot.SavesMudokons() && gone != bot.GetWorld().mGatesGone.end() && gone->second != mWant;
    const s32 switchNow = bot.GetWorld().Switch(entity->mSwitch, goneGate);
    // (used, and back into the cover it was timed from: whatever its switch does after, a dropper's goes off again)
    if (mBackToCover)
    {
        if (bot.AbeNode() != mCoverNode && ++mCoverBack < 120)
        {
            return bot.Abe().Settled() ? TaskStep::Do(Prim::MoveTo(bot.Nav().Nodes()[mCoverNode].mX, Gait::eSneak)) : TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Done();
    }
    // What it would start a drill over: a Mudokon there is drilled (the Mines' path 4, the lever at 637,1500 with
    // two blind ones on the ledge over it: they are to be led off first)
    if (bot.SavesMudokons() && switchNow != mWant)
    {
        for (const Entity& drill : bot.GetWorld().mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mSwitch != entity->mSwitch || bot.GetWorld().SweepRuns(drill))
            {
                continue;
            }
            for (const Entity& mud : bot.GetWorld().mEntities)
            {
                const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
                const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
                if (mud.mKind == EntityKind::eMudokon && !mud.mGone && Domain::UnderDrill(drill, mud, x, y))
                {
                    return TaskStep::Failed("it starts a drill where a Mudokon stands");
                }
            }
        }
    }
    if (mLooking)
    {
        // In a hand stone: a tap to go on to its next picture, until Abe is back
        if (bot.Abe().Settled() && !bot.Abe().mTransition)
        {
            mLooking = false;
        }
        else if (++mLookTaps > 200)
        {
            return TaskStep::Failed("stuck in the hand stone");
        }
        else
        {
            return TaskStep::Do(Prim::Wait(mLookTaps % 2 ? 2 : 6, mLookTaps % 2 ? static_cast<u32>(Btn::eConfirm) : 0u));
        }
    }
    // A lock that makes him invisible has no switch: it is done when he has the power
    // (this lock, slapped by this task: an earlier lock of the path may have given the power before)
    if (entity->mKind == EntityKind::eSlapLock && entity->mInputs[0] > 0 && entity->mSwitch <= 1 && mTries > 0 && (bot.GetWorld().mInvisCharge || bot.GetWorld().mInvisible))
    {
        return bot.Abe().Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(4));
    }
    // With a Fleech awake there is no time to walk round a lever: from the side he is on, if it can be
    if (!mSideChosen)
    {
        mSideChosen = true;
        const s32 side0 = mSide;
        // (AO, saving them: from the side no meat saw comes down on, where the other has one: RuptureFarms' path 15, Secret A,
        // Lever#15009 of 1489 pulled from 1464 under the saw of 1447..1473, which never rests as switch 14 is off; from 1514
        // nothing comes down on him. Waited for at 1439, "2000 frames with nothing new", every seed.)
        if (!bot.IsAe() && bot.SavesMudokons() && entity->mKind == EntityKind::eLever)
        {
            mSide = SweepFreeSide(bot.Nav(), bot.GetWorld().mSweeps, *entity, mSide);
        }
        if (entity->mKind == EntityKind::eLever && !bot.GetWorld().mFleechesAwake.empty())
        {
            mSide = bot.Abe().mX > entity->CentreX() ? 1 : -1;
        }
        // One that lets a Slig loose on its screen that comes shooting: from the side where he then faces a
        // running jump up a hoist, the only way off the floor that is quick enough (the Barracks' war room)
        for (const Entity& slig : bot.GetWorld().mEntities)
        {
            if (entity->mKind != EntityKind::eLever || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch != entity->mSwitch || slig.mSwitch <= 1 || slig.mInputs[0] != 1 || mWant != 1 ||
                bot.Nav().CameraOf(slig.CentreX(), slig.mY2) != bot.Nav().CameraOf(entity->CentreX(), entity->mY2 - 5))
            {
                continue;
            }
            for (s32 side = -1; side <= 1; side += 2)
            {
                const s32 at = Domain::UseNode(bot.Nav(), *entity, nullptr, side);
                for (const NavEdge& e : bot.Nav().Edges())
                {
                    // (he faces the lever: left from its right side)
                    if (e.mFrom == at && e.mKind == EdgeKind::eRunJump && e.mLeft == (side > 0) && e.mFeature >= 0 && bot.Nav().Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist &&
                        (bot.Nav().Nodes()[at].mX > entity->CentreX()) == (side > 0))
                    {
                        mSide = side;
                    }
                }
            }
        }
        // (AO: from the side the Slig comes from, his back to it as he faces the lever, to run on past the lever off
        // its floor at once: turned round first, he was shot. Zulag 2's path 2, the lever of 2513,694 and the Slig of
        // the spawner at 2613 that comes down the lift beside it: pulled from 2538, and run off the ledge at 2476.)
        for (const Entity& slig : bot.IsAe() ? NoneOf<Entity>() : bot.GetWorld().mEntities)
        {
            if (entity->mKind != EntityKind::eLever || slig.mKind != EntityKind::eSlig || slig.mSwitch != entity->mSwitch || slig.mSwitch <= 1 || slig.mInputs[0] != 1 || mWant != 1 ||
                bot.Nav().CameraOf(slig.CentreX(), slig.mY2) != bot.Nav().CameraOf(entity->CentreX(), entity->mY2 - 5))
            {
                continue;
            }
            const s32 side = slig.CentreX() > entity->CentreX() ? 1 : -1;
            const s32 at = Domain::UseNode(bot.Nav(), *entity, nullptr, side);
            if (at >= 0 && (bot.Nav().Nodes()[at].mX > entity->CentreX()) == (side > 0))
            {
                mSide = side;
                mRunOff = -side;
            }
        }
        // One that sets a flying mine going: from the side with a way up off its floor, to be up it before the mine is
        // round (Scrabania's path 7: the lever at 1389,2216 by the hoist the mine it starts goes round, pulled from
        // under the hoist and climbed at once)
        for (const NavFeature& mine : bot.Nav().Input().mFeatures)
        {
            if (entity->mKind != EntityKind::eLever || mine.mKind != FeatureKind::eFlyingMine || mine.mA <= 1 || mine.mA != entity->mSwitch || mWant != 1)
            {
                continue;
            }
            for (s32 side = -1; side <= 1; side += 2)
            {
                const s32 at = Domain::UseNode(bot.Nav(), *entity, nullptr, side);
                for (const NavEdge& e : bot.Nav().Edges())
                {
                    if (at >= 0 && e.mFrom == at && e.mKind == EdgeKind::eHoistUp && (bot.Nav().Nodes()[at].mX > entity->CentreX()) == (side > 0))
                    {
                        mSide = side;
                        mClimbs = 2;
                    }
                }
            }
        }
        // A lock is slapped from the side he comes to it from (the other may be behind a gate): the one the
        // way to is shorter, which is not always the side he is on now (the Mudomo vaults' path 10: the lock at
        // 1037,740 is come to from the left, down from the ledge over it, with no time to walk round it)
        if (entity->mKind == EntityKind::eSlapLock)
        {
            mSide = bot.Abe().mX > entity->CentreX() ? 1 : -1;
            const s32 here = bot.AbeNode();
            const s32 nodes[2] = {Domain::UseNode(bot.Nav(), *entity, nullptr, -1), Domain::UseNode(bot.Nav(), *entity, nullptr, 1)};
            s32 costs[2] = {-1, -1};
            for (s32 i = 0; i < 2 && here >= 0 && nodes[0] >= 0 && nodes[1] >= 0 && nodes[0] != nodes[1]; i++)
            {
                const s32 goal = nodes[i];
                std::vector<s32> way;
                s32 total = 0;
                if (here == goal)
                {
                    costs[i] = 0;
                }
                else if (bot.Nav().FindPath(here, [goal](s32 n)
                                            { return n == goal; }, bot.EdgeCostFn(), way, &total))
                {
                    costs[i] = total;
                }
            }
            if (costs[0] >= 0 && costs[1] >= 0 && costs[0] != costs[1])
            {
                mSide = costs[0] < costs[1] ? -1 : 1;
            }
        }
        // Nor round to its other side over a plate that turns a gate over: that opens what the plate on his side
        // shut. (The second Mudomo vault's locks, each between two such plates: in over the right one, the
        // gates shut on the Paramites outside, and slapped from the left one, they were opened on him.)
        {
            const s32 mine = bot.Abe().mX > entity->CentreX() ? 1 : -1;
            const s32 far = Domain::UseNode(bot.Nav(), *entity, nullptr, -mine);
            for (const Entity& plate : bot.GetWorld().mEntities)
            {
                if (far >= 0 && plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mOp == 2 && plate.mSwitch > 1 &&
                    bot.Nav().NodeAt(plate.CentreX(), plate.mY2, plate.mHalf, 30) == far && Domain::UseNode(bot.Nav(), *entity, nullptr, mine) >= 0)
                {
                    mSide = mine;
                }
            }
        }
        mSideRuled = mSide != side0;
    }
    // (AE: from the side he arrives on, by frames, unless a side was asked for or a rule above chose one: decided once he is on the
    // lever's floor, which the task may be begun before. Mudanchee's Secret 13, landed at 937 beside the lever of 912 facing it, he
    // walked on to 887 and turned again, 32 frames)
    // (only for a lever that sets a clock going: what it sets is timed, and the frames of his way to it count)
    if (bot.IsAe() && entity->mKind == EntityKind::eLever && !mSideAsked && !mSideRuled && !mSideByFrames && !mPulled && bot.AbeNode() >= 0 && SetsAClock(bot.GetWorld(), entity->mSwitch))
    {
        bool faces[2] = {false, false};
        const s32 nodes[2] = {Domain::UseNode(bot.Nav(), *entity, &faces[0], -1), Domain::UseNode(bot.Nav(), *entity, &faces[1], 1)};
        SideWay ways[2];
        bool found = nodes[0] >= 0 && nodes[1] >= 0 && nodes[0] != nodes[1];
        for (s32 i = 0; i < 2 && found; i++)
        {
            std::vector<s32> way;
            const s32 goal = nodes[i];
            found = bot.AbeNode() == goal || bot.Nav().FindPath(bot.AbeNode(), [goal](s32 n)
                                                                  { return n == goal; }, bot.EdgeCostFn(), way);
            ways[i] = EndOfWay(bot.Nav(), way, bot.Abe().mFacingLeft, faces[i]);
        }
        if (found)
        {
            mSideByFrames = true;
            const s32 was = mSide;
            mSide = SideByFrames(ways[0], ways[1], mSide);
            if (mSide != was)
            {
                bot.Log("lever #" + std::to_string(mEntity) + " pulled from its " + (mSide > 0 ? "right" : "left") + ", the side he arrives on by the frames");
            }
        }
    }
    bool faceLeft = false;
    const s32 node = Domain::UseNode(bot.Nav(), *entity, &faceLeft, mSide);
    // Under a drill that goes over his head: stood up only for as long as it is away
    const Entity* over = bot.AbeNode() == node ? GoToTask::SweepHigh(bot.Nav(), bot.GetWorld(), node) : nullptr;
    // (a wheel on only while turned that calls a Glukkon in: done once that is out, its switch off again or not)
    bool called = false;
    for (const GlukkonAt& glukkon : bot.GetWorld().mGlukkons)
    {
        called = called || (entity->mKind == EntityKind::eWorkWheel && entity->mHoldOnly && mWant == 1 && glukkon.mSpawnSwitch == entity->mSwitch && glukkon.mOut);
    }
    if (called)
    {
        return bot.Abe().Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(2));
    }
    if (switchNow == mWant)
    {
        // A lift it sends for: until that is there
        for (const NavNode& n : bot.Nav().Nodes())
        {
            if (mWant == 1 && mArrived && !mNoLiftWait && n.mLiftStop >= 0 && bot.Nav().Input().mFeatures[n.mLiftStop].mSwitch == entity->mSwitch && !bot.GetWorld().LiftAtStop(bot.Nav().Input().mFeatures[n.mLiftStop].mX1, bot.Nav().Input().mFeatures[n.mLiftStop].mX2, n.mY, false) && ++mLiftWaits < 600)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        // (AE, saving them: not for one this does not stop: it has no last stroke. The Mudanchee hub's Lever#9005, sw144,
        // under the drill of 974..1076,1100 that is on for good, sw1)
        const bool notStopped = over && bot.IsAe() && bot.SavesMudokons() && over->mSwitch != entity->mSwitch;
        if (over && !notStopped && mArrived && ++mDucks < 400)
        {
            // (it has its stroke to finish)
            return bot.Abe().mMove == Move::eCrouch || !bot.Abe().Settled() ? TaskStep::Do(Prim::Wait(2)) : TaskStep::Do(Prim::Press(Btn::eDown));
        }
        // What it sets going by a clock: waited for here, on the clock's screen (gone from it, the clock stops)
        {
            const s32 owed = mArrived ? ClockOwed(bot.GetWorld(), entity->mSwitch, mWant) : 0;
            // (AE, saving them all: not where it has dropped him, through the trap door it opened. The Mudomo vault's
            // path 15: ring #6009 drops him onto a drill's floor, and he stood there for its clock of 375 until drilled.)
            const bool dropped = bot.IsAe() && bot.SavesMudokons() && node >= 0 && bot.Abe().mY > bot.Nav().Nodes()[node].mY + 20;
            if (owed > 0 && mClockWaits < owed + 90 && !dropped)
            {
                if (mClockWaits == 0)
                {
                    bot.Log("#" + std::to_string(mEntity) + " sets a clock of " + std::to_string(owed) + " frames going: waiting here for what it sets");
                }
                mClockWaits += 2;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        // (pulled out of a cover by it, timed to the Sligs in the background: back into it, and on from there as the way
        // on is timed to them. The Scrabanian Temple's path 3: walked off the ledge from the lever, he was shot as he
        // landed by the one that turned at the end of its beat.)
        if (mTimedIn && mCoverNode >= 0)
        {
            mBackToCover = true;
            return TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Done();
    }

    if (node < 0)
    {
        return TaskStep::Failed("nowhere to stand");
    }
    if (!mArrived)
    {
        if (!mGo)
        {
            mGo = GoToNode(node);
            // (and stood there for the pull: some 33 frames, measured in Scrabania's path 6 at the lever of 16)
            mGo->SetStand(33);
            // (AO, saving them: and the way there timed by sweeps for that stand too, SweptUseCell)
            if (!bot.IsAe() && bot.SavesMudokons() && mSawSteps > 0)
            {
                mGo->SetDwell(33);
            }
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
        mArrived = true;
    }

    const AbeState& abe = bot.Abe();
    // (AE, saving them: a word to the secret's Mudokons due before the next leg, said where they stand now he is here, not after the
    // pull: Mudanchee's Secret 13, "wait" at 937 before he turns to the lever)
    if (bot.IsAe() && entity->mKind == EntityKind::eLever && bot.AbeNode() == node)
    {
        if (mWord)
        {
            const TaskStep step = mWord->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                mTries--;
                return step;
            }
            mWord.reset();
        }
        else if ((mWord = bot.SecretWordStep()) != nullptr || bot.SecretWordPending())
        {
            mTries--;
            return mWord ? mWord->Next(bot, lastFailed) : TaskStep::Do(Prim::Wait(1));
        }
    }
    // (AO, saving them: a sweep that comes down on his cell before the pull is done, out of its way first, to the nearest cell
    // of his floor it is clear of (RescueTask::SweepFreeWait), and back as the way back is timed for the pull's stand too.
    // RuptureFarms' path 15, Secret A: the lever of 1489 pulled from 1464, under the meat saw of 1447..1473: six deaths.)
    if (!bot.IsAe() && bot.SavesMudokons() && entity->mKind == EntityKind::eLever && mSawSteps < 4 && abe.Settled() && bot.AbeNode() == node && SweptUseCell(bot.Nav(), bot.GetWorld().mSweeps, node, 33))
    {
        const s32 safe = RescueTask::SweepFreeWait(bot.Nav(), bot.GetWorld().mSweeps, node, bot.Nav().Nodes()[node].mX, 33);
        if (safe >= 0 && safe != node && std::abs(bot.Nav().Nodes()[safe].mX - bot.Nav().Nodes()[node].mX) <= 4 * NavGraph::GridStep(bot.Nav().Nodes()[node].mHalf))
        {
            bot.Log("a sweep comes down on the lever's cell before the pull is done: out of its way to " + std::to_string(bot.Nav().Nodes()[safe].mX) + ", and back timed for the pull");
            mSawSteps++;
            mArrived = false;
            mGo.reset();
            return TaskStep::Do(Prim::MoveTo(bot.Nav().Nodes()[safe].mX));
        }
    }
    // (carried on past a lock's cell by the run he landed into: not slapped from wherever he comes to a stop, facing
    // away from it. Back to the cell.)
    if (entity->mKind == EntityKind::eSlapLock && (mTries == 0 || bot.GetWorld().mLocksIntact.count(mEntity) != 0) && (bot.AbeNode() != node || !abe.Settled()))
    {
        if (!abe.Settled() && ++mLiftWaits < 160)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (bot.AbeNode() != node)
        {
            mArrived = false;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (over)
    {
        const SweepAt* at = bot.GetWorld().SweepOf(over->mId);
        const NavNode& n = bot.Nav().Nodes()[node];
        const s32 tall = n.mHalf ? 30 : 60;
        // (standing up, the pull, and down again)
        const s32 need = abe.mMove == Move::eCrouch ? 36 : 28;
        if (!at || at->Hits(0, need, n.mX - 12, n.mY - tall, n.mX + 12, n.mY))
        {
            if (++mDucks > 900)
            {
                return TaskStep::Failed("the drill overhead leaves no time to stand up");
            }
            return abe.mMove == Move::eCrouch || !abe.Settled() ? TaskStep::Do(Prim::Wait(1)) : TaskStep::Do(Prim::Press(Btn::eDown));
        }
        if (abe.mMove == Move::eCrouch)
        {
            bot.Log("the drill overhead is away: up to use #" + std::to_string(mEntity));
        }
    }
    // A ring he jumps up to through where drills go by: when they are away for the walk to it, the jump and the
    // pull. Waited for two cells off, on the side away from them: under the ring he is within their reach, and
    // stood there for them to go he was got by the one that came. (Bonewerkz' first boiler: the ring over the
    // ledge at 2862,1660, two drills that go along over that ledge's end.)
    if (entity->mKind == EntityKind::ePullRing && node >= 0 && abe.Settled() && abe.mMove == Move::eIdle)
    {
        const NavNode& n = bot.Nav().Nodes()[node];
        const s32 cell = NavGraph::GridStep(n.mHalf);
        s32 middle = n.mX;
        bool any = false;
        for (const SweepAt& sweep : bot.GetWorld().mSweeps)
        {
            if (sweep.mHalf == n.mHalf && sweep.Hits(0, 400, n.mX - 12, n.mY - (n.mHalf ? 50 : 100), n.mX + 12, n.mY))
            {
                // (where it goes to and fro: its travel lies the way its sign says from where it is)
                middle = (sweep.mX1 + sweep.mX2) / 2 - sweep.mSign * (sweep.mTravel / 256) / 2;
                any = true;
            }
        }
        const s32 awayX = n.mX + (n.mX >= middle ? 2 : -2) * cell;
        const s32 away = bot.Nav().NodeAt(awayX, n.mY, n.mHalf, 4);
        const bool here = bot.AbeNode() == node;
        const bool off = away >= 0 && bot.AbeNode() == away;
        if (any && away >= 0 && (here || off) && GoToTask::PastDrills(bot.GetWorld(), n.mX, n.mY, n.mY - (n.mHalf ? 20 : 40), n.mHalf, false, 100) && ++mDucks <= 1500)
        {
            return here ? TaskStep::Do(Prim::MoveTo(bot.Nav().Nodes()[away].mX, Gait::eWalk)) : TaskStep::Do(Prim::Wait(1));
        }
    }
    if (abe.mMove == Move::eHang || abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(abe.mMove == Move::eHang ? Btn::eDown : Btn::eUp));
    }
    // (a slap that landed on something else, a Scrab that stood at the lock: the lock is as it was, and slapped again)
    const bool missed = entity->mKind == EntityKind::eSlapLock && mTries > 0 && bot.Abe().Settled() && bot.GetWorld().mLocksIntact.count(mEntity) != 0;
    if (missed && !mMissLogged)
    {
        mMissLogged = true;
        bot.Log("the slap did not land on lock #" + std::to_string(mEntity) + ": again");
    }
    if (entity->mKind == EntityKind::eSlapLock && mTries > 0 && !missed)
    {
        // Slapped (it knocks him over): its ghost flies to its tomb by itself and the switch comes on when it
        // is there. He does not stand and wait for that: in the Mudanchee vaults a slap starts a clock.
        // (a slap that dropped him through a trap door, with a way to run held as he landed: done as he is off,
        // with nothing waited for. Whoever asked for that has the next move ready.)
        if (mAfter != 0 && node >= 0 && bot.Abe().mY > bot.Nav().Nodes()[node].mY + 20)
        {
            bot.LockSlapped(mEntity);
            return TaskStep::Done();
        }
        if (!bot.Abe().Settled() && ++mLiftWaits < 80)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (bot.Abe().mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        // (the power to go invisible, if it gives that, comes to him as a ring: that he does wait for, unless
        // the slap has woken Fleeches on his screen: the ring finds him as he goes)
        bool fleechesUp = false;
        for (const RockAt& f : bot.GetWorld().mFleechesAwake)
        {
            fleechesUp = fleechesUp || bot.Nav().CameraOf(f.mX, f.mY - 5) == bot.Nav().CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
        }
        if (entity->mInputs[0] > 0 && !fleechesUp && !bot.GetWorld().mInvisCharge && !bot.GetWorld().mInvisible && ++mLookTaps < 150)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        bot.LockSlapped(mEntity);
        return TaskStep::Done();
    }
    if (++mTries > 6)
    {
        return TaskStep::Failed("switch " + std::to_string(entity->mSwitch) + " didn't change");
    }
    switch (entity->mKind)
    {
        case EntityKind::eSlapLock:
            if (abe.mFacingLeft != faceLeft)
            {
                mTries--;
                return TaskStep::Do(Prim::Face(faceLeft));
            }
        {
            // (not with a Scrab standing at it: the slap would land on that. Unseen he can wait by it.)
            for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
            {
                const s32 scale = entity->mHalf ? 2 : 1;
                const bool between = (scrab.mX - abe.mX) * (entity->CentreX() - abe.mX) > 0 && std::abs(scrab.mX - abe.mX) <= std::abs(entity->CentreX() - abe.mX) + 40 / scale;
                if (!scrab.mPossessed && scrab.mHalf == entity->mHalf && std::abs(scrab.mY - entity->mY2) * scale <= 30 && between && ++mScrabWaits < 400)
                {
                    mTries--;
                    return TaskStep::Do(Prim::Wait(2));
                }
            }
            Prim slap = Prim::Press(Btn::eSpeak5);
            slap.mAfter = mAfter;
            return TaskStep::Do(slap);
        }
        case EntityKind::eLever:
            if (abe.mFacingLeft != faceLeft)
            {
                return TaskStep::Do(Prim::Face(faceLeft));
            }
            // (timed from a cover by it, with Sligs in the background about and the lever in the open: waited for in
            // the cover, and gone to at a sneak when what it is timed for will be then, and none of them looks there
            // while he gets there and pulls it; pulled at once. The Scrabanian Temple's path 3: "Sneak to the left and
            // pull the lever to crush the foreground Slig when he approaches the X-crack. Take off running as soon as
            // you pull the lever to avoid the gunfire from the background Slig." Walked to and fro between the lever
            // and the cover, the Slig below stopped to listen and never came under the rock.)
            if (mWhenAhead && !mTimedIn)
            {
                const NavGraph& nav = bot.Nav();
                const NavNode& n = nav.Nodes()[node];
                s32 cover = -1;
                const s32 cell = NavGraph::GridStep(n.mHalf);
                const bool open = !n.mHalf && GoToTask::ZShooterAbout(nav, bot.GetWorld(), n.mX, n.mY) && !n.mZCover;
                for (std::size_t k = 0; open && k < nav.Nodes().size(); k++)
                {
                    const NavNode& c = nav.Nodes()[k];
                    if (c.mLine == n.mLine && c.mZCover && std::abs(c.mX - n.mX) <= 3 * cell && (cover < 0 || std::abs(c.mX - n.mX) < std::abs(nav.Nodes()[cover].mX - n.mX)))
                    {
                        cover = static_cast<s32>(k);
                    }
                }
                if (cover >= 0)
                {
                    const NavNode& c = nav.Nodes()[cover];
                    if (bot.AbeNode() != cover)
                    {
                        if (mZHides++ == 0)
                        {
                            bot.Log("#" + std::to_string(mEntity) + " is in the open to the Sligs in the background: timed from the cover at " + std::to_string(c.mX));
                        }
                        mTries--;
                        return abe.Settled() ? TaskStep::Do(Prim::MoveTo(c.mX, Gait::eSneak)) : TaskStep::Do(Prim::Wait(1));
                    }
                    // (a sneak of 2.49 a frame, two to set off and three to stop and press, to where the pull begins:
                    // measured there, 25 frames from 1589 to 1539)
                    const s32 sneak = std::abs(c.mX - n.mX) * 100 / 249 + 5;
                    // (not before their beats are known: as they are now is no guide to when one turns at its end)
                    bool seen = !bot.GetSligCycle().Known();
                    // (AO, saving them: with no period to go by, by where each of them is on its beat: its back to him and far
                    // enough from the end it walks to, SligCycle::AwayFor, which SeenBy goes by then)
                    if (seen && !bot.IsAe() && bot.SavesMudokons() && bot.GetSligCycle().Watched() >= SligCycle::kWaryWatched)
                    {
                        bot.WaryOfTheseSligs();
                        seen = false;
                    }
                    for (s32 f = 0; f <= sneak + 40 && !seen; f++)
                    {
                        seen = bot.GetSligCycle().SeenBy(n.mX, f) != 0 || (f <= sneak && bot.GetSligCycle().SeenBy((n.mX + c.mX) / 2, f) != 0);
                    }
                    if (seen || !mWhenAhead(bot, sneak))
                    {
                        if (mWhenWaits++ > 6000)
                        {
                            return TaskStep::Failed("no time for the lever");
                        }
                        mTries--;
                        // (AO, saving them: waiting does not change the phase of two Sligs that walk the same period; a word from the cover
                        // makes the one below stop and listen, and go on out of step. Three times, a quarter of the wait apart.)
                        if (!bot.IsAe() && bot.SavesMudokons() && mWhenWaits % 1500 == 0 && abe.Settled())
                        {
                            bot.Log("no moment for #" + std::to_string(mEntity) + "'s lever in " + std::to_string(mWhenWaits) + " frames: a word from the cover to shift the Sligs' phase");
                            return TaskStep::Do(Prim::Wait(6, Btn::eSpeak1));
                        }
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    bot.Log("to #" + std::to_string(mEntity) + " from the cover at " + std::to_string(c.mX) + ": it is time, and none of the Sligs in the background looks");
                    mTimedIn = true;
                    mCoverNode = cover;
                    mTries--;
                    return TaskStep::Do(Prim::MoveTo(n.mX, Gait::eSneak));
                }
            }
            if (mTimedIn && bot.AbeNode() == node)
            {
                if (abe.mFacingLeft != faceLeft)
                {
                    return TaskStep::Do(Prim::Face(faceLeft));
                }
                return TaskStep::Do(Prim::Press(Btn::eAction));
            }
            if (mWhen && !mWhen(bot) && mWhenWaits++ < 6000)
            {
                mTries--;
                return TaskStep::Do(Prim::Wait(1));
            }
            // (with Sligs in the background about: the pull stretches him out of a cover he stands in, some 40 to the
            // side and 33 frames long, so not while one of them looks his way then. The Scrabanian Temple's path 3: the
            // lever of 3014 at 1539,1175, pulled "in cover" and shot from 1308 as he pulled it.)
            {
                const NavGraph& nav = bot.Nav();
                const NavNode& n = nav.Nodes()[node];
                if (!n.mHalf && GoToTask::ZShooterAbout(nav, bot.GetWorld(), n.mX, n.mY) && !nav.ZCovered(n.mX, n.mY, -26, 26, 52))
                {
                    bool seen = false;
                    for (s32 f = 0; f <= 40 && !seen; f++)
                    {
                        seen = bot.GetSligCycle().SeenBy(n.mX, f) != 0;
                    }
                    if (seen && mZPullWaits++ < 3000)
                    {
                        if (mZPullWaits == 1)
                        {
                            bot.Log("the Sligs in the background would see the pull of #" + std::to_string(mEntity) + ": waiting for them to look away");
                        }
                        mTries--;
                        return TaskStep::Do(Prim::Wait(1));
                    }
                }
            }
            // (AE, saving them, the Barracks: not as a flying mine comes through where he stands: crouched till it has gone by,
            // stood and pulled with the time for both before the next. Block 2's Lever#10005 at 1012,1380 under the mine of the
            // 1320..1336 row (lap 74): pulled as he got there, the mine had him six times. "Wait until the Flying Mine moves
            // away from your end, stand, pull the lever, and crouch again.")
            if (bot.IsAe() && bot.SavesMudokons() && bot.GetBombCycle().Any() && mMineWaits < 1500)
            {
                static const s32 kStandAndPull = 30;
                const bool crouched = abe.mMove == Move::eCrouch;
                const s32 clear = GoToTask::MinesClearFor(bot.Nav(), bot.GetBombCycle(), node, 0, kStandAndPull + (crouched ? 10 : 0));
                if (clear <= kStandAndPull + (crouched ? 10 : 0))
                {
                    if (mMineWaits++ == 0)
                    {
                        bot.Log("a flying mine comes through the pull of #" + std::to_string(mEntity) + " in " + std::to_string(clear) + " frames: crouched till it has gone by");
                    }
                    mTries--;
                    return TaskStep::Do(crouched || !abe.Settled() ? Prim::Wait(1) : Prim::Press(Btn::eDown));
                }
                if (crouched)
                {
                    bot.Log("the flying mines leave the time to stand and pull #" + std::to_string(mEntity) + ": up");
                    mTries--;
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
            }
            mPulled = mRunOff != 0;
            mClimbing = !bot.IsAe() && mClimbs > 0 && !mPulled && mWant == 1;
            {
                Prim pull = Prim::Press(Btn::eAction);
                pull.mAfter = mLandBits;
                return TaskStep::Do(pull);
            }
        case EntityKind::ePullRing:
        {
            // AO: with a Slog asleep on his floor, which the pull wakes: facing away from it, and the way that way and
            // the run held as he comes down, so that he lands into a run, and on at a run off the end of the floor
            // (mRunOff). Faced to it, the landing was 15 frames stood and it had him at 1477 every time
            // (paramonia_temple path 3, the ring of 201 over 1439 and the Slog of 1303). Measured: pulled facing right
            // with right and run held, he ran from 1439 as he landed, off the end at 2350 and hung from the ledge at
            // 2413; the Slog stopped at 2339. The walkthrough: "Face to the right and jump and pull the ring then take off
            // running as the Slog chases you. Run off the end of the platform to hang from the opposite edge."
            const Entity* slog = nullptr;
            for (const Entity& s : bot.GetWorld().mAoSlogsAsleep)
            {
                if (!bot.IsAe() && !s.mGone && s.mHalf == abe.mHalfScale && std::abs(s.mY2 - abe.mY) <= 30 && std::abs(s.CentreX() - abe.mX) < 400)
                {
                    slog = &s;
                }
            }
            if (slog)
            {
                const bool left = slog->CentreX() > abe.mX;
                if (abe.mFacingLeft != left)
                {
                    return TaskStep::Do(Prim::Face(left));
                }
                bot.Log("the ring of #" + std::to_string(mEntity) + " wakes the Slog asleep at " + std::to_string(slog->CentreX()) + ": pulled facing away, and off at a run");
                mRunOff = left ? -1 : 1;
                mPulled = true;
                Prim pull = Prim::Press(Btn::eUp);
                pull.mAfter = static_cast<u32>(left ? Btn::eLeft : Btn::eRight) | Btn::eRun;
                return TaskStep::Do(pull);
            }
            // (where it is to be off at a run as he lands: faced that way first, a ring is pulled facing either way. AO,
            // RuptureFarms' path 15, ring #6000: faced away, the landing (15 frames), the turn and the run start had him at
            // the trap door 12 frames after it shut.)
            if (mLandRun != 0)
            {
                const bool left = mLandRun < 0;
                if (abe.mFacingLeft != left)
                {
                    mTries--;
                    return TaskStep::Do(Prim::Face(left));
                }
                Prim pull = Prim::Press(Btn::eUp);
                pull.mAfter = static_cast<u32>(left ? Btn::eLeft : Btn::eRight) | Btn::eRun;
                return TaskStep::Do(pull);
            }
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        case EntityKind::eHandStone:
            mLooking = true;
            return TaskStep::Do(Prim::Wait(3, Btn::eUp));
        default:
            // A wheel turns for as long as up is held, and its switch goes on once it has turned for its
            // time (measured: he is on it 12 frames after up is pressed)
            return TaskStep::Do(Prim::Wait(entity->mKind == EntityKind::eWorkWheel && entity->mInputs[0] > 0 ? std::min(45, entity->mInputs[0] + 16) : 45, Btn::eUp));
    }
}

} // namespace BotAe

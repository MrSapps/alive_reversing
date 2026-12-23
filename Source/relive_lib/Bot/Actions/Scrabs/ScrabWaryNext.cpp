#include <cmath>
#include "../TaskBase.hpp"
#include "../Mudokons/Recruit.hpp"
#include "ScrabWary.hpp"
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

namespace Bot {

TaskStep ScrabWaryTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mUse)
    {
        TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mUsed = true;
    }
    // AO: the lure, by short presses so that it turns the frame the Scrab is on his screen (a run to a cell ends too late): out along the floor with the run held,
    // back at a run the moment the Scrab is seen (the Scrab comes after him), then to the ledge by the way a walk takes, and up it
    if (mLure >= 1 && mLure <= 3 && mLureRefuge >= 0)
    {
        bool onHisScreen = false;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            onHisScreen = onHisScreen || (scrab.mId == mLureScrab && !scrab.mPossessed && nav.CameraOf(scrab.mX, scrab.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
        }
        const s32 refugeX = nav.Nodes()[static_cast<std::size_t>(mLureRefuge)].mX;
        const s32 entryX = nav.Nodes()[static_cast<std::size_t>(mLureEntry)].mX;
        if (mLure == 1)
        {
            if (onHisScreen || abe.mX > entryX + 300)
            {
                mLure = 2;
                bot.Log(std::string("the lure: ") + (onHisScreen ? "the Scrab is on his screen" : "it did not come") + ", back to the ledge at a run");
            }
            else
            {
                return TaskStep::Do(Prim::Press(Btn::eRight | Btn::eRun, 2));
            }
        }
        if (mLure == 2)
        {
            // (at a run until it is a few cells off the foot of the ledge, then the walk's own way: the way back is the hoist up)
            if (abe.mX > refugeX + 100 && std::abs(abe.mY - nav.Nodes()[static_cast<std::size_t>(mLureRefuge)].mY) >= 40)
            {
                return TaskStep::Do(Prim::Press(Btn::eLeft | Btn::eRun, 2));
            }
            mLure = 3;
            mGo = GoToNode(mLureRefuge);
            mGo->SetHurry(true);
        }
        if (mLure == 3 && !mGo)
        {
            mLure = 4;
            bot.Log("the lure: back on the ledge");
        }
    }
    {
        TaskStep step;
        const bool going = mGo != nullptr;
        if (HurryOnTheFloor(bot.IsAe(), going, mWentAt))
        {
            mGo->SetHurry(true);
        }
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        const bool wasPrefix = going && mPrefix;
        if (wasPrefix)
        {
            mPrefix = false;
            bot.KeepTo({});
            mKept = nullptr;
        }
        // (the way out of its sight after the thing is used: where he ended up will do if it is out of its sight.
        // And a way to where a stint starts that went wrong, a well that led elsewhere: from where he is, again.)
        const bool safeNow = bot.AbeNode() >= 0 && !Hot(bot)[bot.AbeNode()];
        if (going && step.mKind == TaskStep::Kind::eFailed && !((mUsed || (wasPrefix && ++mPrefixFails <= 3)) && safeNow))
        {
            return step;
        }
    }
    if (mTease > 0)
    {
        TaskStep tease;
        if (TeaseStep(bot, tease))
        {
            return tease;
        }
    }
    // What comes next is started in the same frame: a frame with nothing held stops a run
    const auto next = [&]() -> TaskStep
    {
        if (++mDepth > 6)
        {
            mDepth = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        const TaskStep step = Next(bot, "");
        mDepth = 0;
        return step;
    };
    const s32 cur = bot.AbeNode();
    if (cur < 0)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    const std::vector<char> hot = Hot(bot);
    if (!mEntity && mWentAt == 0 && mTease <= 0 && !hot[cur])
    {
        TaskStep chant;
        if (OpenPortalStep(bot, hot, chant))
        {
            return chant;
        }
    }
    if (mWentAt != 0 && !hot[cur])
    {
        bot.KeepTo({});
        mKept = nullptr;
        bot.Log("off the Scrab's floor " + std::to_string(abe.mFrame - mWentAt) + " frames after setting out");
        mWentAt = 0;
    }
    const Entity* entity = mEntity ? world.Find(mEntity) : nullptr;
    if (mEntity && !entity)
    {
        return TaskStep::Failed("no such entity");
    }
    if (entity ? mUsed : cur == mGoal)
    {
        if (!hot[cur] || !entity)
        {
            return TaskStep::Done();
        }
        // Out of its sight: to the place picked for it, else the nearest way
        if (mRetreat >= 0 && !hot[mRetreat])
        {
            mGo = GoToNode(mRetreat);
            mRetreat = -1;
            return next();
        }
        std::vector<s32> back;
        if (!nav.FindPath(cur, [&](s32 n)
                          { return !hot[n]; }, bot.EdgeCostFn(), back) || back.empty())
        {
            return TaskStep::Done();
        }
        mGo = GoToNode(nav.Edges()[back.back()].mTo);
        return next();
    }
    // With Fleeches awake and at his heels there is no waiting for the Scrab at all, and none is needed where a
    // teleporter stands by the place he comes down at that leads on along the Scrab's floor: the Scrab comes
    // for him where he lands, and the teleporter puts him behind it. (The Mudanchee trial's last screen: "Drop to
    // the ground and run left to the teleporter, then right." Waited for on the ledges there he was eaten, or
    // the Scrab stood under the drop: 9 to 24 deaths in three runs of five.)
    if (!entity && !hot[cur] && mWentAt == 0 && !mTeleTried)
    {
        bool chased = false;
        for (const RockAt& f : world.mFleechesAwake)
        {
            chased = chased || (f.mChasing && f.mHalf == nav.Nodes()[cur].mHalf && std::abs(f.mX - abe.mX) * (f.mHalf ? 2 : 1) <= 500 && std::abs(f.mY - abe.mY) * (f.mHalf ? 2 : 1) <= 260);
        }
        const NavGraph::EdgeCost plain = [](const NavEdge& e) -> s32
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eTeleport ? std::max<s32>(1, e.mCost) : -1;
        };
        const s32 step = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
        std::vector<s32> best;
        for (std::size_t fi = 0; chased && fi < nav.Edges().size(); fi++)
        {
            const NavEdge& fall = nav.Edges()[fi];
            if (fall.mKind != EdgeKind::eFall || nav.Nodes()[fall.mFrom].mLine != nav.Nodes()[cur].mLine || !hot[fall.mTo] || fall.mWell >= 0 || fall.mHung)
            {
                continue;
            }
            const NavNode& land = nav.Nodes()[fall.mTo];
            for (std::size_t ti = 0; ti < nav.Edges().size(); ti++)
            {
                const NavEdge& tele = nav.Edges()[ti];
                const NavNode& pad = nav.Nodes()[tele.mFrom];
                const NavNode& out = nav.Nodes()[tele.mTo];
                if (tele.mKind != EdgeKind::eTeleport || pad.mLine != land.mLine || std::abs(pad.mX - land.mX) > 3 * step || out.mLine != land.mLine)
                {
                    continue;
                }
                std::vector<s32> toFall;
                std::vector<s32> toPad;
                std::vector<s32> on;
                if ((cur != fall.mFrom && !nav.FindPath(cur, [&](s32 n) { return n == fall.mFrom; }, plain, toFall)) ||
                    (fall.mTo != tele.mFrom && !nav.FindPath(fall.mTo, [&](s32 n) { return n == tele.mFrom; }, plain, toPad)) ||
                    (tele.mTo != mGoal && !nav.FindPath(tele.mTo, [&](s32 n) { return n == mGoal; }, plain, on)))
                {
                    continue;
                }
                std::vector<s32> way = toFall;
                way.push_back(static_cast<s32>(fi));
                way.insert(way.end(), toPad.begin(), toPad.end());
                way.push_back(static_cast<s32>(ti));
                way.insert(way.end(), on.begin(), on.end());
                if (best.empty() || way.size() < best.size())
                {
                    best = way;
                }
            }
        }
        if (!best.empty())
        {
            mTeleTried = true;
            bot.Log("Fleeches at his heels and a teleporter by where he comes down: on at once, to come out behind the Scrab");
            mWentAt = abe.mFrame;
            // (onto the teleporter at a walk, to stand in it: run onto it he was a cell past it when it took him,
            // and came out still running the wrong way, into the Scrab. On from where it puts him at a run.)
            std::set<s32> toDrop;
            mTeleFirst.clear();
            mTeleOn.clear();
            s32 stage = 0;
            for (s32 edge : best)
            {
                (stage == 0 ? toDrop : stage == 1 ? mTeleFirst : mTeleOn).insert(edge);
                if (stage == 0 && nav.Edges()[edge].mKind == EdgeKind::eFall)
                {
                    stage = 1;
                    mTeleLand = nav.Edges()[edge].mTo;
                }
                else if (nav.Edges()[edge].mKind == EdgeKind::eTeleport)
                {
                    stage = 2;
                    mTeleOut = nav.Edges()[edge].mTo;
                }
            }
            // (to the end of the ledge first: the drop is begun with the Scrab not about to be on him, see below)
            mTeleDrop = -1;
            for (s32 edge : toDrop)
            {
                if (nav.Edges()[edge].mKind == EdgeKind::eFall)
                {
                    mTeleDrop = edge;
                }
            }
            toDrop.erase(mTeleDrop);
            if (cur != nav.Edges()[mTeleDrop].mFrom)
            {
                bot.KeepTo(toDrop);
                mKept = &bot;
                mGo = GoToNode(nav.Edges()[mTeleDrop].mFrom);
                mGo->SetHurry(true);
                return next();
            }
        }
    }
    // At the end of the ledge: down, but not into the Scrab's teeth. Landed, turned and on the teleporter's plate
    // takes him some 32 frames, and the Scrab comes at 7 a frame from the moment he lands: with it nearer than
    // that and not on its way off he holds a moment, for as long as the Fleeches behind him allow.
    if (mTeleDrop >= 0 && cur == nav.Edges()[mTeleDrop].mFrom)
    {
        const NavNode& land = nav.Nodes()[nav.Edges()[mTeleDrop].mTo];
        bool near = false;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            const bool away = (scrab.mX > land.mX) == !scrab.mFacesLeft && scrab.mMotion != 0;
            near = near || (!scrab.mPossessed && scrab.mHalf == land.mHalf && std::abs(scrab.mY - land.mY) <= 30 && std::abs(scrab.mX - land.mX) < 230 && !away);
        }
        bool onHim = false;
        for (const RockAt& f : world.mFleechesAwake)
        {
            // (AE, saving them: not held until it is on him. Fleech.cpp's tongue reaches 3 cells (75), and it closes in while he
            // turns and sets off: held until it was within 70 it had him by the tongue at the ledge's end every time, dragged
            // back to 1487..1537,840 on the Mudanchee trial's path 9, 6 to 34 deaths a run. Down while it is 6 cells off.)
            const bool saving = bot.IsAe() && bot.SavesMudokons();
            onHim = onHim || (f.mHalf == nav.Nodes()[cur].mHalf && std::abs(f.mY - abe.mY) <= 30 && std::abs(f.mX - abe.mX) * (saving && f.mHalf ? 2 : 1) < (saving ? 150 : 70));
        }
        if (near && !onHim && ++mTeleHeld < 90)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        const s32 drop = mTeleDrop;
        mTeleDrop = -1;
        bot.KeepTo({drop});
        mKept = &bot;
        mGo = GoToNode(mTeleLand);
        mGo->SetHurry(true);
        return next();
    }
    // (down: onto the teleporter at a walk)
    if (mTeleLand >= 0 && cur == mTeleLand)
    {
        mTeleLand = -1;
        bot.KeepTo(mTeleFirst);
        mKept = &bot;
        mGo = GoToNode(mTeleOut);
        mGo->SetTopGait(Gait::eWalk);
        return next();
    }
    // (out of the teleporter: on at a run)
    if (mTeleOut >= 0 && cur == mTeleOut)
    {
        mTeleOut = -1;
        bot.KeepTo(mTeleOn);
        mKept = &bot;
        mGo = GoToNode(mGoal);
        mGo->SetHurry(true);
        return next();
    }
    // (on the run-up of a hop: planned from its take-off cell, where the stint begins)
    s32 planCur = mWentAt == 0 ? RunUpBase(nav, cur, hot) : cur;
    Stint planned = PlanFor(bot, planCur, mGoal, entity, hot, false);
    if (planCur != cur && planned.mRunUp < 0)
    {
        // (no run-up came of it: planned from where he stands. The edges kept for the way are the plan's, and one that began at the take-off cell
        // had no walk from his own to it: "no route" at the very moment to go. The Scrabanian Temple's path 7, off the ledge at 4636,694)
        planCur = cur;
        planned = PlanFor(bot, cur, mGoal, entity, hot, false);
    }
    const Stint& stint = planned;
    if (!stint.mFound)
    {
        if (mWentAt != 0 && !entity && cur != mGoal)
        {
            // Set out and still on its floor where the stint was to end (a gate that was shut when it was planned
            // has opened as he ran over its plate): stopping here is what it leaves no time for, so on to the end
            bot.Log("still on the Scrab's floor where the stint ended: on to the end of it");
            std::vector<s32> on;
            bot.KeepTo({});
            mKept = nullptr;
            if (nav.FindPath(cur, mGoal, bot.EdgeCostFn(true), on))
            {
                bot.KeepTo(std::set<s32>(on.begin(), on.end()));
                mKept = &bot;
            }
            mGo = GoToNode(mGoal);
            return next();
        }
        // (none just now, where there was one a moment ago: the Scrab off its screen for a while, where it can't be
        // looked at. Waited for, a while. The Scrabanian Temple's door 8, the one on the floor under the lift of 28
        // walking off to the right and back.)
        // (AO, after 300 frames of it: anyway, as goAnyway below)
        if (!bot.IsAe() && mFoundAt >= 0 && static_cast<s32>(bot.Abe().mFrame) - mFoundAt >= GoAnywayAfter(bot) && mWentAt == 0)
        {
            bot.Log("no moment the Scrab leaves for a while: going for it anyway");
            std::vector<s32> on;
            if (nav.FindPath(cur, mGoal, bot.EdgeCostFn(true), on))
            {
                bot.KeepTo(std::set<s32>(on.begin(), on.end()));
                mKept = &bot;
            }
            mWentAt = bot.Abe().mFrame;
            mGo = GoToNode(mGoal);
            mGo->SetHurry(true);
            return next();
        }
        if (mFoundAt >= 0 && static_cast<s32>(bot.Abe().mFrame) - mFoundAt < GoAnywayAfter(bot) && mWentAt == 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        return TaskStep::Failed("no way there that the Scrab leaves time for");
    }
    mFoundAt = static_cast<s32>(bot.Abe().mFrame);
    const s32 target = stint.mTarget;
    // (the run-up of a hop: to its start, the farthest cell of the ledge that gives it)
    if (stint.mRunUp >= 0 && stint.mFirst == 0 && mWentAt == 0 && !entity && !hot[cur] && cur != stint.mRunUp)
    {
        mGo = GoToNode(stint.mRunUp);
        return next();
    }
    // (and turned the way of the jump before the wait: the turn is ten frames, and at the moment itself there is none to spare)
    if (stint.mRunUp >= 0 && stint.mFirst == 0 && mWentAt == 0 && !entity && cur == stint.mRunUp && abe.mFacingLeft != nav.Edges()[static_cast<std::size_t>(stint.mPath[0])].mLeft)
    {
        return TaskStep::Do(Prim::Face(nav.Edges()[static_cast<std::size_t>(stint.mPath[0])].mLeft));
    }
    const auto go = [&]() -> TaskStep
    {
        if (entity)
        {
            std::unique_ptr<UseTask> use = std::make_unique<UseTask>(mEntity, mValue);
            if (stint.mSide != 0)
            {
                use->FixSide(stint.mSide);
            }
            if (stint.mDrop >= 0 && stint.mAt.size() >= 2)
            {
                // Off at a run the way out lies as his feet touch
                use->SetAfter((stint.mAt[1].first < stint.mAt[0].first ? Btn::eLeft : Btn::eRight) | Btn::eRun);
            }
            mUse = std::move(use);
        }
        else
        {
            const NavEdge* firstEdge = stint.mFirst == 0 ? &nav.Edges()[static_cast<std::size_t>(stint.mPath[0])] : nullptr;
            if (stint.mRunUp >= 0 && firstEdge && cur == stint.mRunUp && abe.mFacingLeft != firstEdge->mLeft)
            {
                // (faced the way he goes first: the way the walk would go to it is not among the edges kept)
                return TaskStep::Do(Prim::Face(firstEdge->mLeft));
            }
            if (stint.mRunUp >= 0 && firstEdge && cur == stint.mRunUp && abe.mFacingLeft == firstEdge->mLeft)
            {
                // (the run-up, the jump and the run after it as one: the way held and the run button through all of it)
                Prim jump = Prim::RunJump(nav.Nodes()[static_cast<std::size_t>(firstEdge->mFrom)].mX, firstEdge->mLeft);
                jump.mRunOut = true;
                bot.Log("down by a running jump from the run-up at " + std::to_string(nav.Nodes()[static_cast<std::size_t>(stint.mRunUp)].mX) + ", the run held through the landing");
                return TaskStep::Do(jump);
            }
            mGo = GoToNode(target);
            // (AO: over a Scrab's floor with it after him: at a run, the jumps one after the other with no stop between, as ChainJumps does in a
            // hurry. A stop at a landing put the next jump's take-off a cell and a half on, into his own open portal.)
            mGo->SetHurry(!bot.IsAe() && mWentAt != 0);
        }
        return next();
    };
    if (stint.mFirst < 0 && stint.mDrop < 0)
    {
        // None of its floor on the way
        return go();
    }
    if (stint.mFirst < 0 && cur != target)
    {
        // To the trap door it is used from
        mGo = GoToNode(target);
        return TaskStep::Do(Prim::Wait(1));
    }
    // (AO: onto it by a running jump from a run along his floor, with a Scrab after him or over his floor: no stop at its
    // take-off to wait, from a run he slides on past it; the run and the jump as one, now. The Scrabanian Temple's door
    // 8: to 6434 for the jump up to the lever's ledge, he slid on to the hoist at 6509 and was caught by the Scrab
    // behind him.)
    if (!bot.IsAe() && stint.mFirst > 0 && !hot[cur] && nav.Edges()[stint.mPath[stint.mFirst]].mKind == EdgeKind::eRunJump)
    {
        bool scrabNear = false;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            scrabNear = scrabNear || (!scrab.mPossessed && scrab.mHalf == nav.Nodes()[cur].mHalf && scrab.mY - abe.mY <= 30 && abe.mY - scrab.mY <= 150 && std::abs(scrab.mX - abe.mX) < 1000);
        }
        if (scrabNear)
        {
            bot.Log("over the Scrab's floor by a running jump with it near: the run and the jump as one, now");
            mGo = GoToNode(nav.Edges()[stint.mPath[stint.mFirst]].mTo);
            return next();
        }
    }
    if (stint.mFirst > 0 && !hot[cur])
    {
        // To where the stint starts from, by the way that was found: the quickest might lead over its floor
        std::set<s32> edges;
        for (s32 i = 0; i < stint.mFirst; i++)
        {
            edges.insert(stint.mPath[i]);
        }
        bot.KeepTo(edges);
        mKept = &bot;
        mPrefix = true;
        mGo = GoToNode(nav.Edges()[stint.mPath[stint.mFirst - 1]].mTo);
        return next();
    }
    if (!hot[cur])
    {
        const s32 spare = stint.mSpare;
        // (and it is still after him for 210 frames from when it last saw him)
        const bool after = bot.SeenByScrabAt() != 0 && abe.mFrame - bot.SeenByScrabAt() < 230;
        bool beatKnown = false;
        const s32 atBest = Spare(bot, PlanFor(bot, planCur, mGoal, entity, hot, true), hot, true, nullptr, &beatKnown);
        const bool enough = spare >= kWaryMargin || (beatKnown && spare >= kWaryLeast && spare >= atBest - kWaryNearBest);
        // Facing the way he will go, so that no turn is in the way when the moment comes
        if (stint.mFirst >= 0 && abe.Settled() && abe.mMove == Move::eIdle && !mTeaseFace)
        {
            const NavEdge& first = nav.Edges()[stint.mPath[stint.mFirst]];
            if ((first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHop) && abe.mFacingLeft != first.mLeft)
            {
                return TaskStep::Do(Prim::Face(first.mLeft));
            }
        }
        // (AO: down past the Scrab as it turns at the end of its beat under the ledge he waits on, and on at once by a running
        // jump to the ledge across: it turns twice more as it sees him, and he is up before it is at him. The Stock Yards'
        // path 6, the pit of 2363..2588 at 339 whose Scrab runs end to end: "Wait for the Scrab to get beneath you on the
        // right side then jump to the bottom of the pit and immediately do a running jump to the left ledge and pull up just in
        // time." Measured both ways (build-bot/sh3/sy): the hop begun on its turn's frames 4 to 12 got him up every time; on
        // frames 1 to 3, or once it stood, it had him. Waited for, a moment it was far enough off never came, its beat being
        // the whole pit, and he went anyway: 69 deaths there in the run of 12-06.)
        // (and while there is such a moment to wait for, no going anyway at another for a good while: the Stock Yards' path 6,
        // gone anyway before the Scrab came to turn under him, it saw him and was at him as he came down)
        bool guideArmed = false;
        if (!bot.IsAe() && !entity && mWentAt == 0 && abe.mMove == Move::eIdle && abe.Settled())
        {
            const NavNode& at = nav.Nodes()[cur];
            for (s32 k = at.mFirstEdge; k < at.mFirstEdge + at.mEdgeCount; k++)
            {
                const NavEdge& hop = nav.Edges()[k];
                if (hop.mKind != EdgeKind::eHop || !hot[hop.mTo] || hop.mLeft != abe.mFacingLeft)
                {
                    continue;
                }
                const NavNode& land = nav.Nodes()[hop.mTo];
                // (the ends of the stretch of floor he comes down on, walked along within the Scrab's reach, and the one
                // under him, behind the way he goes)
                s32 lo = land.mX;
                s32 hi = land.mX;
                for (s32 dir = -1; dir <= 1; dir += 2)
                {
                    for (s32 n = hop.mTo, guard = 0; n >= 0 && guard < 64; guard++)
                    {
                        const NavNode& c = nav.Nodes()[n];
                        lo = std::min(lo, c.mX);
                        hi = std::max(hi, c.mX);
                        s32 step = -1;
                        for (s32 j = c.mFirstEdge; j < c.mFirstEdge + c.mEdgeCount; j++)
                        {
                            const NavEdge& w = nav.Edges()[j];
                            const NavNode& to = nav.Nodes()[w.mTo];
                            if (w.mKind == EdgeKind::eWalk && hot[w.mTo] && to.mLine == land.mLine && (to.mX - c.mX) * dir > 0)
                            {
                                step = w.mTo;
                            }
                        }
                        n = step;
                    }
                }
                const s32 end = hop.mLeft ? hi : lo;
                if (std::abs(land.mX - end) < 100 / (land.mHalf ? 2 : 1))
                {
                    continue;
                }
                // (the running jump out from where he lands, on the way he goes, off its floor)
                s32 out = -1;
                for (s32 j = land.mFirstEdge; j < land.mFirstEdge + land.mEdgeCount && out < 0; j++)
                {
                    const NavEdge& jump = nav.Edges()[j];
                    out = jump.mKind == EdgeKind::eRunJump && jump.mLeft == hop.mLeft && !hot[jump.mTo] && nav.Nodes()[jump.mTo].mY < land.mY ? j : -1;
                }
                // (one Scrab on that floor)
                const ScrabAt* under = nullptr;
                s32 count = 0;
                for (const ScrabAt& scrab : world.mScrabs)
                {
                    if (!scrab.mPossessed && scrab.mHalf == land.mHalf && std::abs(scrab.mY - land.mY) <= 30 && scrab.mX >= lo - 30 && scrab.mX <= hi + 30)
                    {
                        under = &scrab;
                        count++;
                    }
                }
                if (out < 0 || count != 1)
                {
                    continue;
                }
                guideArmed = true;
                // (in its turn (AO Motion_4_Turn) at that end, from the turn's start, looked at every frame or two)
                const bool turning = under->mMotion == 104 && std::abs(under->mX - end) <= 10;
                if (!turning || under->mId != mTurnScrab || abe.mFrame > mTurnLook + 3)
                {
                    mTurnFrom = 0;
                }
                else if (mTurnMotion != 104)
                {
                    mTurnFrom = abe.mFrame;
                }
                mTurnScrab = under->mId;
                mTurnLook = abe.mFrame;
                mTurnMotion = turning ? 104 : under->mMotion == 104 ? -1 : under->mMotion;
                // (as early in it as is safe: from the hop's start to his pull up is some 60 frames, and a Scrab that has seen
                // him before is at him sooner. Gone at frames 3 to 6 of the turn, the hop began at its frame 8 and he was taken
                // as he pulled up.)
                if (mTurnFrom == 0 || abe.mFrame < mTurnFrom + 2 || abe.mFrame > mTurnFrom + 5)
                {
                    continue;
                }
                std::vector<s32> on{k, out};
                const s32 up = nav.Edges()[out].mTo;
                std::vector<s32> rest;
                if (up != mGoal && !nav.FindPath(up, mGoal, bot.EdgeCostFn(true), rest))
                {
                    continue;
                }
                on.insert(on.end(), rest.begin(), rest.end());
                bot.Log("the Scrab turns at " + std::to_string(under->mX) + " under him, " + std::to_string(abe.mFrame - mTurnFrom) + " frames into its turn: down past it to " +
                        std::to_string(land.mX) + " and up across at once");
                bot.KeepTo(std::set<s32>(on.begin(), on.end()));
                mKept = &bot;
                mWentAt = abe.mFrame;
                mGo = GoToNode(mGoal);
                mGo->SetHurry(true);
                return next();
            }
        }
        // A Fleech at him where he waits: there is no waiting for the best moment, the first that will do it is
        // (the Mudanchee trial, where two are let loose on the ledge he drops from)
        bool bitten = false;
        for (const RockAt& f : world.mFleechesAwake)
        {
            bitten = bitten || (f.mHalf == nav.Nodes()[cur].mHalf && std::abs(f.mY - nav.Nodes()[cur].mY) <= 30 && std::abs(f.mX - nav.Nodes()[cur].mX) * (f.mHalf ? 2 : 1) <= 200);
        }
        // (AO: with no moment at all for a long while, one anyway: what the Scrabs do among themselves, a fight that
        // stops one, is not looked at, and a try that fails is tried again at another moment. The Scrabanian Temple's
        // door 8, past the three on the floor at 797 to the bells: one moment in five, measured, gets him by them.)
        // (and at the best of the moments seen while waiting, not the first after the wait: the Scrabanian Temple's path 9,
        // its Scrab's beat seen end to end, -19 at best, gone for at -1000 and killed, and the Scrab after him from then on)
        mBestSpare = std::max(mBestSpare, spare);
        // (the first tries only: the best moment of the Scrabs' nest at 4586,800 killed him every time, and other
        // moments, tried as they came, got him through)
        const bool nearBest = spare >= mBestSpare - 5 || mWaits >= 2 * GoAnywayAfter(bot) || bot.TaskActionFails() > 2;
        // (AO: nor still after him for a long while: one that sees him where he waits and can't get at him is after him for
        // good. The Scrabanian Temple's path 2, at 1539,798 with the Scrab of 1464 facing him: 9000 frames a wait, over and
        // over, for 600,000 frames.)
        const bool afterForGood = after && mWaits >= 3 * GoAnywayAfter(bot);
        const bool goAnyway = !bot.IsAe() && mWaits >= GoAnywayAfter(bot) && (!after || afterForGood) && !bitten && nearBest && (!guideArmed || mWaits >= 3 * GoAnywayAfter(bot)) && BeatAllowsGoAnyway(mBeatDecides, mWaits, GoAnywayAfter(bot)) && !mChaseDecides;
        // (AO: between two refuges with the Scrab walking its beat the go moment comes round every beat: no going anyway, and no giving the round up, for want of frames to spare)
        // (but only once what else there is has been tried: the first time, the action is given up on for now. The
        // Scrabanian Temple's path 2: back over the Scrab's floor from under it, the Scrab stood at the enemy stopper
        // in the way of the jump, gone for anyway six times and killed each time, when rocks from the sack opened the
        // way along the crawlway under it.)
        if (goAnyway && bot.TaskActionFails() == 0)
        {
            return TaskStep::Failed(std::string(kNoMoment) + " (" + std::to_string(spare) + " to spare)", FailWhy::eOther, FailFlag::kNoMoment);
        }
        if (goAnyway && !mSaidAnyway)
        {
            mSaidAnyway = true;
            bot.Log("no moment the Scrab leaves for a while: going for it anyway (" + std::to_string(spare) + " to spare, " + std::to_string(mBestSpare) + " the best seen)");
        }
        // (AO: no moment, with the Scrab on the floor ahead of him and a hoist down to it from where he waits: it is teased over to his
        // side first, TeaseStep)
        if (!bot.IsAe() && !entity && mTease == 0 && mTeases < 3 && mWaits >= 40 && stint.mFirst == 0 && abe.Settled() && abe.mMove == Move::eIdle && !bitten && (after || !enough))
        {
            // (the hoist down off his ledge onto its floor, whichever way the stint itself goes down)
            const NavEdge* hoist = nullptr;
            for (s32 k = nav.Nodes()[cur].mFirstEdge; k < nav.Nodes()[cur].mFirstEdge + nav.Nodes()[cur].mEdgeCount; k++)
            {
                const NavEdge& e = nav.Edges()[k];
                hoist = e.mKind == EdgeKind::eHoistDown && hot[e.mTo] ? &e : hoist;
            }
            if (hoist && stint.mTarget >= 0)
            {
                const NavEdge& first = *hoist;
                const NavNode& land = nav.Nodes()[first.mTo];
                const s32 dir = nav.Nodes()[stint.mTarget].mX < land.mX ? -1 : 1;
                // (a Scrab on his screen on another line of the floor than the one under the hang, whose way to it ends in a gap's jump:
                // it has to come over. With one on the line under him: never, it kills on reach as it runs: measured, the second hang.)
                const u32 teased = [&]() -> u32
                {
                    u32 pick = 0;
                    for (const ScrabAt& scrab : world.mScrabs)
                    {
                        if (scrab.mPossessed || scrab.mFighting || scrab.mHalf != land.mHalf || std::abs(scrab.mY - land.mY) > 30)
                        {
                            continue;
                        }
                        const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
                        if (at < 0 || nav.Nodes()[static_cast<std::size_t>(at)].mLine == land.mLine)
                        {
                            return 0;
                        }
                        if (nav.CameraOf(scrab.mX, scrab.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5) && (scrab.mX - land.mX) * dir > 0)
                        {
                            pick = scrab.mId;
                        }
                    }
                    return pick;
                }();
                const bool ahead = teased != 0;
                if (ahead)
                {
                    if (abe.mFacingLeft != first.mLeft)
                    {
                        // (facing the hoist's way, not the stint's)
                        mTeaseFace = true;
                        return TaskStep::Do(Prim::Face(first.mLeft));
                    }
                    mTeaseFace = false;
                    mTease = 1;
                    mTeases++;
                    mTeaseTries = 0;
                    mTeaseY = land.mY;
                    mTeaseId = teased;
                    mTeaseHalf = land.mHalf;
                    bot.Log("no moment with the Scrab on the floor ahead of him: hung from the ledge to draw it over to his side");
                    TaskStep tease;
                    if (TeaseStep(bot, tease))
                    {
                        return tease;
                    }
                }
            }
        }
        bool moment = false;
        bool momentOnly = false;
        std::string momentNote;
        if (!bot.IsAe() && !entity && !bitten && stint.mFirst == 0 && mTease <= 0 && stint.mTarget >= 0)
        {
            const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];
            const bool drops = (dropEdge.mKind == EdgeKind::eFall || dropEdge.mKind == EdgeKind::eHop || dropEdge.mKind == EdgeKind::eHoistDown) && hot[dropEdge.mTo];
            // (a short beat: the floor no longer than the Scrab walks while he is on it (ShortBeat): the word is said where the Scrab turns at the near
            // end and the go comes some 60 frames on. Any other floor, the word is said as the Scrab walks away within 150 of the go: the Scrabanian
            // Temple's path 6, the floor of 1264..1639 with the Scrab at 1485)
            const NavNode& landNode = nav.Nodes()[dropEdge.mTo];
            const s32 goalOnFloor = GoalOnFloor(nav, stint.mPath, landNode, stint.mTarget);
            const bool tight = ShortBeat(std::abs(FloorEnd(nav, landNode, hot, goalOnFloor < landNode.mX ? -1 : 1) - landNode.mX), stint.mFrames);
            // (and where the spare-frames model finds no wide moment even at its best: with 300 frames to spare at best, as on the Scrabanian Temple's long
            // floor to the bells, it is trusted and the Scrab's walk is not waited on)
            // (a floor longer than the Scrab walks while he is on it: he is on it for under 100 frames, or the model finds a moment that leaves less than twice his frames:
            // the word and the go as they were measured on the Scrabanian Temple's path 6, the Scrab at 1485 walking away. Longer on it with only a poor best, or a near
            // miss (-75): the wait for the spare of the Scrabanian Temple's path 8: t6x)
            const bool t6x = LongFloorGo(tight, stint.mFrames, atBest);
            const bool walkRules = tight || t6x;
            moment = walkRules && drops && GoMoment(bot, dropEdge, hot, goalOnFloor, &momentNote);
            // (a floor longer than a screen, the Scrab seen on his screen now: the race along it, ChaseSpare, decides. No going anyway: that is what killed him)
            bool chase = false;
            mWordNow = false;
            // AO: the lure first, when no Scrab of the long floor is seen from the ledge
            if (drops && mLure == 0)
            {
                const NavNode& landing = nav.Nodes()[dropEdge.mTo];
                s32 screenChanges = 0;
                for (const s32 edge : stint.mPath)
                {
                    screenChanges += nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mFrom].mX, nav.Nodes()[nav.Edges()[edge].mFrom].mY - 5) != nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mTo].mX, nav.Nodes()[nav.Edges()[edge].mTo].mY - 5) ? 1 : 0;
                }
                bool seenAny = false;
                for (const ScrabAt& scrab : world.mScrabs)
                {
                    seenAny = seenAny || (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == landing.mHalf && std::abs(scrab.mY - landing.mY) <= 30);
                }
                const Entity* known = nullptr;
                s32 entryX = -1;
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind != EntityKind::eScrab || e.mHalf != landing.mHalf || std::abs(e.mY2 - landing.mY) > 30 || world.ScrabOf(e.mId))
                    {
                        continue;
                    }
                    for (const std::pair<s32, s32>& at : stint.mAt)
                    {
                        if (nav.CameraOf(at.first, landing.mY - 5) == nav.CameraOf(e.CentreX(), e.mY2 - 5))
                        {
                            known = &e;
                            entryX = at.first;
                            break;
                        }
                    }
                    if (known)
                    {
                        break;
                    }
                }
                if (WantsLure(screenChanges, stint.mFrames, seenAny, known != nullptr, nav.Nodes()[cur].mLine != landing.mLine, mLure))
                {
                    const s32 entry = nav.NodeAt(entryX, landing.mY, landing.mHalf, 12);
                    // (the way out and the way back, by the plain edges: what the lead's costs refuse near a Scrab is no bar here, it is not seen yet)
                    const NavGraph::EdgeCost plainWay = [](const NavEdge& e) -> s32
                    {
                        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown ? std::max<s32>(1, e.mCost) : -1;
                    };
                    std::vector<s32> outPath;
                    std::vector<s32> backPath;
                    const bool ways = entry >= 0 && nav.FindPath(cur, [entry](s32 n)
                                                                 { return n == entry; }, plainWay, outPath) &&
                                      nav.FindPath(entry, [cur](s32 n)
                                                   { return n == cur; }, plainWay, backPath);
                    if (ways)
                    {
                        std::set<s32> keepLure(outPath.begin(), outPath.end());
                        keepLure.insert(backPath.begin(), backPath.end());
                        bot.KeepTo(keepLure);
                        mKept = &bot;
                        mLure = 1;
                        mLureRefuge = cur;
                        mLureEntry = entry;
                        mLureScrab = known->mId;
                        bot.Log("the lure: out along the floor to " + std::to_string(entryX) + " for the Scrab to come on his screen, back to the ledge at " + std::to_string(nav.Nodes()[cur].mX));
                        return next();
                    }
                }
            }
            {
                const NavNode& landing = nav.Nodes()[dropEdge.mTo];
                const s32 far = FloorEnd(nav, landing, hot, nav.Nodes()[stint.mTarget].mX < landing.mX ? -1 : 1);
                const s32 near = FloorEnd(nav, landing, hot, nav.Nodes()[stint.mTarget].mX < landing.mX ? 1 : -1);
                const ScrabAt* seen = nullptr;
                s32 seenCount = 0;
                for (const ScrabAt& scrab : world.mScrabs)
                {
                    if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == landing.mHalf && std::abs(scrab.mY - landing.mY) <= 30)
                    {
                        seen = &scrab;
                        seenCount++;
                    }
                }
                s32 screenChanges = 0;
                for (const s32 edge : stint.mPath)
                {
                    screenChanges += nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mFrom].mX, nav.Nodes()[nav.Edges()[edge].mFrom].mY - 5) != nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mTo].mX, nav.Nodes()[nav.Edges()[edge].mTo].mY - 5) ? 1 : 0;
                }
                if (drops && seenCount == 1 && UsesChase(screenChanges, stint.mFrames, true))
                {
                    chase = true;
                    // (the end of its beat it walks toward: as seen, else the end of its floor)
                    s32 beatLo = 0;
                    s32 beatHi = 0;
                    const bool beatSeen = bot.ScrabBeat(seen->mId, beatLo, beatHi);
                    const s32 wall = seen->mFacesLeft ? (beatSeen ? beatLo : std::min(far, near)) : (beatSeen ? beatHi : std::max(far, near));
                    // (the frames from the go to the landing: the stint's first place, and the drop before it)
                    s32 gap = 0;
                    const bool runsRight = nav.Nodes()[stint.mTarget].mX > landing.mX;
                    moment = RaceGo(seen->mX, seen->mFacesLeft, runsRight, Patrols(seen->mMotion), wall, landing.mX, stint.mAt.front().second + kRaceDrop, &gap);
                    // (the word to a Mudokon that is to follow: by the race's clock, begun when the go is not more than kWordLead frames off)
                    const s32 toGo = FramesToGo(seen->mX, seen->mFacesLeft, runsRight, Patrols(seen->mMotion), wall, landing.mX, stint.mAt.front().second + kRaceDrop, kWordLead);
                    mWordNow = toGo >= 0;
                    if (static_cast<s32>(abe.mFrame) - mChaseLoggedAt >= 100)
                    {
                        mChaseLoggedAt = static_cast<s32>(abe.mFrame);
                        bot.Log("the race along the floor of several screens: the Scrab at " + std::to_string(seen->mX) + (seen->mFacesLeft ? " facing left" : " facing right") + (seen->mMotion != 0 ? " walking" : " standing") + ", " +
                                std::to_string(gap) + " px past the landing as he lands" + (moment ? ": go" : ": wait"));
                    }
                }
            }
            mChaseDecides = chase;
            if (chase)
            {
                momentNote = " (the race along the floor)";
            }
            // (with a Scrab on the line he comes down on, only its walk away decides: neither the sum of the frames to spare nor going
            // anyway, for a good while. Measured, the Scrabanian Temple's path 8: the go is the Scrab walking away near its floor's end.)
            const NavNode& land = nav.Nodes()[dropEdge.mTo];
            for (const ScrabAt& scrab : world.mScrabs)
            {
                const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
                momentOnly = momentOnly || (tight && drops && !scrab.mPossessed && !scrab.mFighting && scrab.mHalf == land.mHalf && std::abs(scrab.mY - land.mY) <= 30 && at >= 0 && nav.Nodes()[static_cast<std::size_t>(at)].mLine == land.mLine);
            }
            momentOnly = momentOnly || mChaseDecides;
            mBeatDecides = momentOnly;
            momentOnly = momentOnly && (mChaseDecides || mWaits < GoAnywayAfter(bot));
            // ("follow me" last: said while the Scrab is at the near end of its beat, the go some 60 frames on; Mudokon::Brain_10
            // forgets it after 150 idle frames)
            if (mSayMud != 0 && !t6x)
            {
                // (since when it is seen following: the 150 idle frames before it gives up run from the last word, which may be the plan's own tell)
                const Entity* seen = world.Find(mSayMud);
                if (seen && seen->mLive && seen->mFollowing)
                {
                    mFollowSeenAt = mFollowSeenAt < 0 ? static_cast<s32>(abe.mFrame) : mFollowSeenAt;
                }
                else
                {
                    mFollowSeenAt = -1;
                }
            }
            if (!t6x && mSayMud != 0 && mSaidFollow && !mSay && static_cast<s32>(abe.mFrame) - mSaidAt > 140)
            {
                // (the go has not come inside its limit: told again with the next walk of the Scrab)
                mSaidFollow = false;
            }
            if (mSayMud != 0 && mSaidFollow && !mSay && static_cast<s32>(abe.mFrame) - mSaidAt > 40)
            {
                // (told again only when it is seen no longer following: a tell is a hello that stops it to listen, then the follow me, and a go
                // between them leaves it listening, not following)
                const Entity* told = world.Find(mSayMud);
                if (told && told->mLive && !told->mFollowing)
                {
                    mSaidFollow = false;
                }
            }
            if (mSayMud != 0 && !mSaidFollow)
            {
                // (the Scrab walking away and about 60 frames of its walk short of the go: the Mudokon forgets it after 150 idle frames)
                // (a tell is about 64 frames and the Mudokon, standing at its floor's end where it can't walk, gives up 150 idle frames after it: the
                // tell is begun as the Scrab turns at the near end of its beat, the go then comes some 60 frames on, inside the limit)
                const s32 goalX = goalOnFloor;
                bool nearEnd = !t6x ? GoMoment(bot, dropEdge, hot, goalX, nullptr, 400, 36, true) : (mWaits >= 400 || GoMoment(bot, dropEdge, hot, goalX, nullptr, 150));
                // (the race's own clock when the race decides: not the Scrab's turn at the end of its beat)
                if (mChaseDecides)
                {
                    nearEnd = mWordNow;
                }
                const Entity* followed = world.Find(mSayMud);
                if (!t6x && !mSay && nearEnd && followed && followed->mLive && followed->mFollowing && mFollowSeenAt >= 0 && static_cast<s32>(abe.mFrame) - mFollowSeenAt < 80)
                {
                    // (already following: not told again, a hello would stop it to listen and the go might come between the hello and the follow me)
                    mSaidFollow = true;
                    mSaidAt = static_cast<s32>(abe.mFrame);
                }
                else if (!t6x && !mSay && nearEnd && followed && followed->mLive && followed->mFollowing)
                {
                    // (following, but its 150 idle frames run from the last word: "follow me" once more, no hello that would stop it to listen)
                    mSaidFollow = true;
                    mSaidAt = static_cast<s32>(abe.mFrame);
                    mFollowSeenAt = mSaidAt;
                    bot.Log("follow me said again: it follows, the last word was long ago");
                    return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
                }
                else if (!mSay && nearEnd)
                {
                    auto talk = std::make_unique<RecruitTask>(mSayMud);
                    talk->SetRemote(true);
                    mSay = std::move(talk);
                    bot.Log("follow me said now, with the go not far off");
                }
                if (mSay)
                {
                    const TaskStep said = mSay->Next(bot, "");
                    if (said.mKind == TaskStep::Kind::ePrim)
                    {
                        return said;
                    }
                    mSay.reset();
                    if (said.mKind == TaskStep::Kind::eFailed)
                    {
                        // (another Mudokon is nearer to him: its hello goes to that one, the plan is made again for it)
                        return said;
                    }
                    mSaidFollow = true;
                    mSaidAt = static_cast<s32>(abe.mFrame);
                }
                moment = false;
            }
        }
        if (moment)
        {
            bot.Log("the Scrab behind him is walking away to the end of its floor: the moment" + momentNote);
        }
        if (!moment && (momentOnly || ((bitten ? spare < kWaryLeast : (after || !enough)) && !goAnyway)))
        {
            if (!mSaid)
            {
                mSaid = true;
                bot.Log("waiting for the Scrab to be far enough off: " + std::to_string(stint.mFrames) + " frames on its floor, " + std::to_string(spare) + " to spare now");
            }
            if (++mWaits > 4500)
            {
                return TaskStep::Failed("the Scrab never was far enough off");
            }
            if (mWaits % 150 == 0)
            {
                // What it is waiting on, for whoever reads the log
                std::string note;
                Spare(bot, stint, hot, false, &note);
                std::string at;
                for (const std::pair<s32, s32>& pt : stint.mAt)
                {
                    at += " " + std::to_string(pt.first) + "@" + std::to_string(pt.second);
                }
                bot.Log("still waiting: " + std::to_string(spare) + " to spare now, " + std::to_string(atBest) + " at best" + (beatKnown ? "" : " (its beat not seen from end to end yet)") + (after ? ", it is still after him" : "") + note + ", he would be at" + at);
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        std::string note;
        Spare(bot, stint, hot, false, &note);
        bot.Log("the Scrab is far enough off: " + std::to_string(stint.mFrames) + " frames on its floor, " + std::to_string(spare) + " to spare" + note);
        mSaid = false;
        mWentAt = abe.mFrame;
        mRetreat = stint.mRetreat;
        std::set<s32> keep = stint.mEdges;
        // (AO: down by a hop that lands on the take-off cell of a running jump: the jump is then begun from a stand, a cell from the edge, and
        // falls short into the gap. By the fall that lands further out instead, which leaves the run-up. Measured, the Scrabanian Temple's
        // path 8: hop 1564,694 -> 1464,795 then the jump over 1373..1453: dead at 1382,912; down to 1514 and run, across.)
        if (!bot.IsAe() && !entity && stint.mFirst == 0)
        {
            const s32 k = FallInsteadOfHop(nav, stint.mPath, hot);
            std::vector<s32> on;
            if (k >= 0 && nav.FindPath(nav.Edges()[k].mTo, stint.mTarget, bot.EdgeCostFn(true), on))
            {
                bot.Log("down by the fall to " + std::to_string(nav.Nodes()[nav.Edges()[k].mTo].mX) + " rather than the hop: the run-up for the jump after it");
                keep.erase(stint.mPath[0]);
                keep.insert(k);
                keep.insert(on.begin(), on.end());
            }
        }
        bot.KeepTo(keep);
        mKept = &bot;
        // (off the run-up: the jump at once. The walk to the stint's end below knows only the edges kept, and those begin at the take-off cell)
        if (stint.mRunUp >= 0 && stint.mFirst == 0 && !entity && cur == stint.mRunUp)
        {
            return go();
        }
    }
    if (stint.mExit >= 0)
    {
        // (where the way goes on from its end with a running jump: to where that comes down, so that the run off the
        // Scrab's floor and the jump are one move with no stop between. The Scrabanian Temple's door 8: to 6434 and the
        // jump up to the lever's ledge from there, he slid on to the hoist at 6509 and was caught climbing.)
        s32 exitTo = stint.mExit;
        for (std::size_t i = 0; i + 1 < stint.mPath.size(); i++)
        {
            const NavEdge& next = nav.Edges()[stint.mPath[i + 1]];
            if (nav.Edges()[stint.mPath[i]].mTo == stint.mExit && next.mKind == EdgeKind::eRunJump)
            {
                exitTo = next.mTo;
            }
        }
        if (stint.mRunUp >= 0 && stint.mFirst == 0 && !entity && cur == stint.mRunUp)
        {
            const NavEdge& hopEdge = nav.Edges()[static_cast<std::size_t>(stint.mPath[0])];
            if (abe.mFacingLeft != hopEdge.mLeft)
            {
                return TaskStep::Do(Prim::Face(hopEdge.mLeft));
            }
            // (down by the run-up, the jump and the run after it as one, the way and the run button held through all of it)
            Prim jump = Prim::RunJump(nav.Nodes()[static_cast<std::size_t>(hopEdge.mFrom)].mX, hopEdge.mLeft);
            jump.mRunOut = true;
            bot.Log("down by a running jump from the run-up at " + std::to_string(nav.Nodes()[static_cast<std::size_t>(stint.mRunUp)].mX) + ", the run held through the landing");
            return TaskStep::Do(jump);
        }
        mGo = GoToNode(exitTo);
        return next();
    }
    return go();
}

} // namespace Bot

#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "Recruit.hpp"
#include "../Use/Use.hpp"
#include "WorkTogether.hpp"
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

TaskStep WorkTogetherTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const Entity* logic = world.Find(mLogic);
    if (!logic)
    {
        return TaskStep::Failed("no such entity");
    }
    if (world.Switch(logic->mSwitch) == (logic->mOp == 1 ? 0 : 1))
    {
        return TaskStep::Done();
    }
    // (not on his way somewhere: he may be down for a drill he is to roll under. The brewery's third Zulag: stood
    // up again each time before its first four drills, for ever.)
    {
        bool drillBy = false;
        for (const SweepAt& sweep : world.mSweeps)
        {
            drillBy = drillBy || (sweep.mHalf == abe.mHalfScale && std::abs((sweep.mX1 + sweep.mX2) / 2 - abe.mX) < 200 && std::abs(sweep.mY2 - abe.mY) < 200);
        }
        // (nor from under their floor: he hides crouched from the flying Sligs, in cells too low to stand up in)
        if (abe.mMove == Move::eCrouch && !(drillBy && (mGo || mRecruit)) && !MindsFliers())
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
    }
    if (!mPlanned)
    {
        std::vector<Goap::Fact> pre;
        // (AE, with Mudokons to save: from the floor under theirs where he can't get to the wheels, as Domain planned)
        if (bot.IsAe() && bot.SavesMudokons())
        {
            if (bot.AbeNode() < 0)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mPlanned = Domain::PlanFromBelow(nav, world, *logic, bot.AbeNode(), mTeam, pre);
        }
        if (!mPlanned && !Domain::PlanTogether(nav, world, *logic, mTeam, pre))
        {
            return TaskStep::Failed("not enough Mudokons for the wheels or levers");
        }
        mPlanned = true;
    }
    if (mTeam.mBelow)
    {
        return FromBelow(bot, lastFailed);
    }

    if (!mTeam.mWheels.empty())
    {
        const Entity* first = world.Find(mTeam.mWheels[0]);
        if (first && first->mKind == EntityKind::eLever)
        {
            return Levers(bot, lastFailed);
        }
    }

    // The wheel a Mudokon stands at, or null
    const auto wheelOf = [&](const Entity& mud) -> const Entity*
    {
        for (u32 id : mTeam.mWheels)
        {
            const Entity* wheel = world.Find(id);
            if (wheel && mud.mLive && mud.mLiveX >= wheel->mX1 && mud.mLiveX <= wheel->mX2 && std::abs(mud.mLiveY - wheel->mY2) < 30)
            {
                return wheel;
            }
        }
        return nullptr;
    };

    // Following Mudokons stop at the free wheels they pass, and stay there. Two that arrive together stop at the
    // same wheel, so it goes in rounds: whoever isn't at a wheel yet is fetched and led along the wheels again,
    // until one wheel is left for Abe. Then all are told to work at once: they turn for a moment only.
    if (mStage == 0)
    {
        std::vector<const Entity*> taken;
        for (u32 mudId : mTeam.mMuds)
        {
            const Entity* mud = world.Find(mudId);
            if (!mud || mud->mGone)
            {
                bot.WantLossRewind();
                return TaskStep::Failed("lost a Mudokon");
            }
            // The first at each wheel has it
            const Entity* wheel = wheelOf(*mud);
            bool first = wheel != nullptr;
            for (const Entity* t : taken)
            {
                first = first && t != wheel;
            }
            if (first)
            {
                taken.push_back(wheel);
                continue;
            }
            if (mud->mFollowing)
            {
                continue;
            }
            if (!mRecruit || mRecruiting != mudId)
            {
                if (++mRecruits > 8 * static_cast<s32>(mTeam.mMuds.size()))
                {
                    return TaskStep::Failed("the Mudokons won't all come along");
                }
                mRecruit = std::make_unique<RecruitTask>(mudId);
                mRecruit->SetPullGates(true);
                // (all o' ya: the others on the screen listen too, and one "follow me" brings them all)
                mRecruit->SetAll(true);
                mRecruiting = mudId;
            }
            const TaskStep step = mRecruit->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::eDone)
            {
                mRecruit.reset();
                return Next(bot, "");
            }
            return step;
        }
        mRecruit.reset();
        mStage = 1;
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

    const Entity* farWheel = world.Find(mTeam.mAbeWheel);
    if (!farWheel)
    {
        return TaskStep::Failed("no wheel");
    }
    // (they are led past their own wheels: where his is not on their floor, past the last of theirs. The final
    // Zulag: wheel 17 at 1287,1500 theirs, his 18 up a hoist at 1437,1400.)
    {
        const s32 abeAt = Domain::UseNode(nav, *farWheel, nullptr);
        const Entity* lastTheirs = nullptr;
        for (u32 id : mTeam.mFree)
        {
            const Entity* wheel = world.Find(id);
            const s32 at = wheel && id != mTeam.mAbeWheel ? Domain::UseNode(nav, *wheel, nullptr) : -1;
            if (at >= 0 && abeAt >= 0 && nav.Nodes()[at].mLine != nav.Nodes()[abeAt].mLine &&
                (!lastTheirs || std::abs(wheel->CentreX() - mTeam.mFromX) > std::abs(lastTheirs->CentreX() - mTeam.mFromX)))
            {
                lastTheirs = wheel;
            }
        }
        if (lastTheirs && mStage <= 2)
        {
            farWheel = lastTheirs;
        }
    }
    const s32 farNode = Domain::UseNode(nav, *farWheel, nullptr);
    const s32 cell = NavGraph::GridStep(farWheel->mHalf);
    const s32 away = farWheel->CentreX() >= mTeam.mFromX ? 1 : -1;
    // A cell up to so many on from a wheel, by plain floor
    // (on the wheel's screen: one gone off it has the ones stopped at the wheels come after him again. The final
    // Zulag: past wheel 205 at 1812 to 1887, on the next screen, and the Mudokon left wheel 204 for him.)
    const auto beyond = [&](s32 fromNode, s32 dir, s32 cells)
    {
        const s32 cam = nav.CameraOf(nav.Nodes()[fromNode].mX, nav.Nodes()[fromNode].mY - 5);
        for (; cells >= 1; cells--)
        {
            const s32 n = nav.NodeAt(nav.Nodes()[fromNode].mX + dir * cells * cell, nav.Nodes()[fromNode].mY, farWheel->mHalf, 8);
            std::vector<s32> path;
            // (and not a lift's stop: no floor there without the lift. The final Zulag: 1212,1500, past wheel 17, the
            // stop of the lift that 55 sends down)
            if (n >= 0 && nav.Nodes()[n].mLiftStop < 0 && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == cam && nav.FindPath(fromNode, n, [](const NavEdge& e)
                                       { return e.mKind == EdgeKind::eWalk && e.mFeature < 0 ? e.mCost : -1; }, path))
            {
                return n;
            }
        }
        return fromNode;
    };

    switch (mStage)
    {
        case 1: // to the side they come from, a little before the first wheel
        {
            // (with a Mudokon at every wheel already there is nobody to lead along them)
            if (mTeam.mFree.size() < 2)
            {
                mStage = 4;
                return Next(bot, "");
            }
            const Entity* nearWheel = farWheel;
            for (u32 id : mTeam.mFree)
            {
                const Entity* wheel = world.Find(id);
                // (not his own where that is off their floor: see above)
                if (wheel && !(id == mTeam.mAbeWheel && farWheel->mId != mTeam.mAbeWheel) && (wheel->CentreX() - nearWheel->CentreX()) * away < 0)
                {
                    nearWheel = wheel;
                }
            }
            mStage = 2;
            {
                const s32 to = beyond(Domain::UseNode(nav, *nearWheel, nullptr), -away, 2);
                bot.Log("to " + std::to_string(nav.Nodes()[to].mX) + "," + std::to_string(nav.Nodes()[to].mY) + ", a little before WorkWheel#" + std::to_string(nearWheel->mId) + ", to lead them along the wheels from");
            }
            mGo = GoToNode(beyond(Domain::UseNode(nav, *nearWheel, nullptr), -away, 2));
            mGo->SetPullGates(true);
            mGo->SetLeading(true);
            return Next(bot, "");
        }

        case 2: // and past the last one, without stopping: the ones that have stopped at a wheel are not waited
                // for, and one that catches Abe up standing among the wheels stops behind him, not at a wheel
            mStage = 3;
            mWaits = 0;
            mStill = 0;
            mGo = GoToNode(beyond(farNode, away, 3));
            mGo->SetPullGates(true);
            // (at a walk: a Mudokon that runs after him doesn't stop at a wheel)
            mGo->SetTopGait(Gait::eWalk);
            return Next(bot, "");

        case 3: // let them settle
        {
            s32 sum = 0;
            for (const Entity& e : world.mEntities)
            {
                sum += e.mKind == EntityKind::eMudokon && e.mLive ? e.mLiveX : 0;
            }
            const bool still = sum == mLastSum;
            mLastSum = sum;
            if ((!still || ++mStill < 2) && ++mWaits < 40)
            {
                return TaskStep::Do(Prim::Wait(15));
            }
            mStage = 4;
            mTurns = 0;
            return Next(bot, "");
        }

        case 4: // who has a wheel
        {
            std::vector<const Entity*> taken;
            for (u32 id : mTeam.mMuds)
            {
                const Entity* mud = world.Find(id);
                const Entity* wheel = mud ? wheelOf(*mud) : nullptr;
                bool have = wheel == nullptr;
                for (const Entity* t : taken)
                {
                    have = have || t == wheel;
                }
                if (!have)
                {
                    taken.push_back(wheel);
                }
            }
            const s32 free = static_cast<s32>(mTeam.mWheels.size() - taken.size());
            const Entity* mine = nullptr;
            for (u32 id : mTeam.mWheels)
            {
                const Entity* wheel = world.Find(id);
                bool isTaken = false;
                for (const Entity* t : taken)
                {
                    isTaken = isTaken || t == wheel;
                }
                if (wheel && !isTaken && (!mine || id == mTeam.mAbeWheel))
                {
                    mine = wheel;
                }
            }
            bot.Log("wheels: " + std::to_string(free) + " of " + std::to_string(mTeam.mWheels.size()) + " without a Mudokon");
            if (free > 1)
            {
                if (++mRounds > 10)
                {
                    return TaskStep::Failed("couldn't get a Mudokon to every wheel");
                }
                mStage = 0;
                return Next(bot, "");
            }
            mMine = mine ? mine->mId : 0;
            mStage = 5;
            mTurns = 0;
            if (mine)
            {
                mGo = GoToNode(Domain::UseNode(nav, *mine, nullptr));
                mGo->SetPullGates(true);
            }
            return Next(bot, "");
        }

        default: // all o' ya (the ones that stood so long they went back to their own work listen again), work, turn
        {
            if (mSaidWork)
            {
                // His own wheel straight away, the button down before he has finished speaking: theirs only count
                // for a moment
                mSaidWork = false;
                return TaskStep::Do(Prim::Wait(130, mMine ? static_cast<u32>(Btn::eUp) : 0u));
            }
            bool listening = true;
            for (u32 id : mTeam.mMuds)
            {
                const Entity* e = world.Find(id);
                // Brain_4_ListeningToAbe, as GameView packs it
                listening = listening && e && e->mLive && (wheelOf(*e) == nullptr || e->mState / 100 == 4);
            }
            if (++mTurns > 24)
            {
                if (++mRounds > 10)
                {
                    return TaskStep::Failed("turning the wheels together didn't do it");
                }
                mStage = 0;
                return Next(bot, "");
            }
            if (!listening)
            {
                // It takes them a while to put their tools down
                mSaidWork = false;
                return mTurns % 2 ? TaskStep::Do(Prim::Press(bot.SpeakAll(), 6)) : TaskStep::Do(Prim::Wait(40));
            }
            mSaidWork = true;
            return TaskStep::Do(Prim::Wait(2, bot.SpeakWork()));
        }
    }
}

TaskStep WorkTogetherTask::BelowTalk(Bot& bot, const Entity& mud, u32 word, const char* what)
{
    const AbeState& abe = bot.Abe();
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    const bool listening = mud.mLive && mud.mState / 100 == 4;
    // (at its work it hears a hello only between strokes, Brain_1_Chisle, and scrubbing only in its break,
    // Brain_2_CrouchScrub: see RecruitTask and MudLeverTask)
    const bool busy = !mud.mLive || (!listening && ((mud.mState / 100 == 1 && mud.mState % 100 > 2) || (mud.mState / 100 == 2 && mud.mState % 100 != 1)));
    if (mBelowSince < (listening ? 40 : 90) || busy)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (not with a flying Slig about to see him: the Mudokons duck from it and hear nothing)
    if (!bot.GetWorld().mFliers.empty() && BelowSeen(bot, abe.mX, abe.mY, 0, 45) <= 45)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (++mBelowTalks > 120)
    {
        return TaskStep::Failed("the Mudokon on the floor over him won't listen");
    }
    mBelowSince = 0;
    bot.Log(std::string(listening ? what : "hello") + ", said to Mudokon#" + std::to_string(mud.mId) + " at " + std::to_string(mud.mLiveX) + "," + std::to_string(mud.mLiveY) + " from " + std::to_string(abe.mX) + "," +
            std::to_string(abe.mY) + ", state " + std::to_string(mud.mState));
    return TaskStep::Do(Prim::Press(listening ? word : bot.SpeakHello(), 6));
}

s32 WorkTogetherTask::BelowSeen(const Bot& bot, s32 x, s32 y, s32 from, s32 to) const
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32 now = static_cast<s32>(bot.Abe().mFrame);
    const s32 cam = nav.CameraOf(x, y - 5);
    // (on that screen, or within a little of it: where the game has the screen's edge is not quite where the grid is)
    const auto onCam = [&nav, cam](s32 fx, s32 fy)
    {
        for (const s32 dx : {-12, 0, 12})
        {
            // (not up or down: the door's one of the Mines' path 7 comes down to 508, 12 over the walkway's screen,
            // and never sees him there)
            if (nav.CameraOf(fx + dx, fy) == cam)
            {
                return true;
            }
        }
        return false;
    };
    // (it sees what is in front of it on its screen: FlyingSlig::CanChase, VIsFacingMe)
    const auto sees = [&](s32 fx, s32 fy, bool left)
    {
        // (and with no floor, ceiling or wall between it and his middle: FlyingSlig::IsWallBetween)
        return onCam(fx, fy) && (std::abs(fx - x) < 30 || left == (x < fx)) && !Domain::SightBlocked(nav.Input(), bot.Abe().mHalfScale, fx, fy, x, y - (bot.Abe().mHalfScale ? 12 : 25));
    };
    s32 first = to + 1;
    for (const FlierAt& f : world.mFliers)
    {
        s32 fx = 0;
        s32 fy = 0;
        bool left = false;
        if (f.mEntity == 0 || !bot.Fliers().At(f.mEntity, now + from, fx, fy, left))
        {
            // (one whose round isn't known: as if it might see him, on the screens of his row either side of his, where
            // it may be by then: he waits until it is known. Not from the row over: the door's one of the Mines' path 7
            // is seen off its round now and then, and never comes down to the walkway)
            if (f.mHalf == bot.Abe().mHalfScale && nav.CameraOf(x, f.mY) == cam && std::abs(f.mX - x) < 750)
            {
                return from;
            }
            continue;
        }
        for (s32 t = from; t < first; t++)
        {
            if (bot.Fliers().At(f.mEntity, now + t, fx, fy, left) && sees(fx, fy, left))
            {
                // (some frames early: its round is not a whole number of frames)
                first = std::max(from, t - 6);
                break;
            }
        }
    }
    return first;
}

// What is known of the flying Sligs, for the log: each one's round, where it is and where its round has it now, and
// the first frame it would see him where he is (of the next 120)
std::string WorkTogetherTask::BelowFliersNote(const Bot& bot) const
{
    const s32 now = static_cast<s32>(bot.Abe().mFrame);
    std::string out;
    for (const FlierAt& f : bot.GetWorld().mFliers)
    {
        s32 x = 0;
        s32 y = 0;
        bool left = false;
        const bool known = f.mEntity != 0 && bot.Fliers().At(f.mEntity, now, x, y, left);
        out += " [flier " + std::to_string(f.mEntity) + " round " + std::to_string(f.mEntity != 0 ? bot.Fliers().Round(f.mEntity) : 0) + " at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + (f.mFacingLeft ? "L" : "R") +
               (known ? " predicted " + std::to_string(x) + "," + std::to_string(y) + (left ? "L" : "R") : std::string(" unknown")) + "]";
    }
    return out + " seen in " + std::to_string(BelowSeen(bot, bot.Abe().mX, bot.Abe().mY, 0, 120));
}

// All o' ya, then word: heard by all of them on his screen (Brain_1_Chisel answers an all o' ya whoever is nearest)
TaskStep WorkTogetherTask::GroupSay(Bot& bot, u32 word, const char* what)
{
    const AbeState& abe = bot.Abe();
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    const s32 since = static_cast<s32>(abe.mFrame) - mBelowSaidAt;
    if (mBelowAllYa && since > 80)
    {
        mBelowAllYa = false;
    }
    if (!mBelowAllYa)
    {
        if (since < 40)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (the two words and what they lead to, with no flying Slig to see him)
        if (!bot.GetWorld().mFliers.empty() && BelowSeen(bot, abe.mX, abe.mY, 0, 60) <= 60)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (++mBelowTalks > 120)
        {
            return TaskStep::Failed("the Mudokons on the floor over him won't listen");
        }
        mBelowAllYa = true;
        mBelowSaidAt = static_cast<s32>(abe.mFrame);
        bot.Log("all o' ya, from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + BelowFliersNote(bot));
        return TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
    }
    if (since < 25)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mBelowAllYa = false;
    mBelowSaidAt = static_cast<s32>(abe.mFrame);
    mBelowSince = 0;
    bot.Log(std::string(what) + ", said to all of them from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
    return TaskStep::Do(Prim::Press(word, 6));
}

// The guide's way with the Mines' path 7 (Secret 1): "Wait before the electric wall ... get just one Mudokon to
// 'Follow me' when you're in position to pull the lever. Pull the lever once as they near the fence, then again once
// they're over the trapdoor. ... Repeat this twice more, then jump into the well. Now, move the Mudokons in front of
// the three wheels, one in front of each wheel. This might take some walking back and forth on your part."
// Measured there (build-bot/sa_p7, h4..h10):
// - Talked to from the walkway 80 over their floor, the Mudokon nearest him listens and follows his x along its own
//   floor, and stops a cell short of him.
// - The lever's switch goes over 12 frames after it is pulled. Its trap door shuts by itself (20 frames open) and puts
//   the switch back, and with it the electric wall comes back on: some 30 frames off in all. A Mudokon walks 2.8 a
//   frame, and walked into the wall from 88 short of it when pulled at the word "follow me". Pulled with it 40 to 72
//   short, it was through.
// - Through, it walks on to a cell short of him at the lever: onto the shut trap door, which the next pull opens.
// - It lands on the first wheel's floor and goes back to its work there (it was off the screen shown). A Mudokon
//   that stands at a wheel whose switch is off doesn't follow (Mudokon::FindWheel): so each one is sent to its wheel
//   and set to work before the next comes down, and works it until told hello or all o' ya. Ones that pass a wheel
//   whose switch is on go on past it.
TaskStep WorkTogetherTask::FromBelow(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (++mBelowFrames > 40000)
    {
        return TaskStep::Failed("the Mudokons on the floor over him never got to the wheels");
    }
    // A flying Slig that would see him: into an invisible zone, and there until it hasn't for a while ("Roll left to
    // the shadows. Once the Slig leaves, ... Hide from the Slig."). It sees him only from his screen, in front of it
    // and out of such a zone (FlyingSlig::CanChase), and the Mudokons duck from it and hear nothing while it is
    // there. Once it has seen him it comes after him off its screen, until he is hidden: the one of the door's screen
    // in the Mines' path 7 saw him on his way down and came down after him to 508, over the walkway at 640, and threw
    // at him from there. The two there never leave: one loops the walkway's screens at 330 to 600, the other the
    // door's, down to 508 (not on his screen at 640: it doesn't see him there).
    // AE: a fall of 180 or more kills here (measured: the Mines' path 7, off 1787,460 to 1762,640, dead each time;
    // the hoist down by it is the way)
    if (!mBelowBanned)
    {
        mBelowBanned = true;
        for (std::size_t i = 0; i < nav.Edges().size(); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            if (e.mKind == EdgeKind::eFall && !nav.Nodes()[e.mFrom].mHalf && nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY >= 180 && !bot.Banned(static_cast<s32>(i)))
            {
                bot.BanEdge(static_cast<s32>(i));
            }
        }
    }
    {
        // (what is seen of them is kept every frame he is here, to know their rounds by)
        bool near = false;
        const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
        for (const FlierAt& f : world.mFliers)
        {
            const s32 dx = f.mX - abe.mX;
            const bool facing = std::abs(dx) < 60 || f.mFacingLeft == (dx > 0);
            near = near || (f.mHalf == abe.mHalfScale && nav.CameraOf(f.mX, f.mY) == cam && facing);
        }
        const s32 node = bot.AbeNode();
        const bool hidden = node >= 0 && (nav.Nodes()[node].mHidden || nav.Nodes()[node].mHiddenStill);
        mBelowAway = near ? 0 : mBelowAway + 1;
        // (with Mudokons following him on their floor short of the barrier, on their side of it: they would follow him
        // into it. The Mines' path 7: to 1812, not 1187, from the walkway at 1437 with them under it)
        s32 wallMid = 0;
        s32 keepSide = 0;
        if (mTeam.mBarrier >= 0)
        {
            const NavFeature& barrier = nav.Input().mFeatures[mTeam.mBarrier];
            wallMid = (barrier.mX1 + barrier.mX2) / 2;
            const s32 abeSide = abe.mX < wallMid ? -1 : 1;
            for (u32 id : mTeam.mMuds)
            {
                const Entity* m = world.Find(id);
                s32 fx = 0;
                s32 fy = 0;
                if (m && m->mLive && m->mFollowing)
                {
                    Domain::MudAt(*m, fx, fy);
                    keepSide = (fx < wallMid ? -1 : 1) == abeSide ? abeSide : keepSide;
                }
            }
        }
        const auto isHidden = [&nav, wallMid, keepSide](s32 n)
        {
            return (nav.Nodes()[n].mHidden || nav.Nodes()[n].mHiddenStill) && (keepSide == 0 || (nav.Nodes()[n].mX < wallMid ? -1 : 1) == keepSide);
        };
        // In good time: with their rounds known, as soon as one would see him where he is before he could be hidden
        // (measured, the Mines' path 7: seen, he is dead some 30 frames later, and it hangs there throwing for 150)
        std::vector<s32> hideWay;
        const bool canHide = node >= 0 && !hidden && !world.mFliers.empty() && nav.FindPath(node, isHidden, bot.EdgeCostFn(), hideWay) && hideWay.size() <= (keepSide != 0 ? 20u : 12u);
        bool threat = near;
        if (canHide && !mBelowHiding)
        {
            // (on a way seen to be clear when he set off: only one about to see him now. Else the further look turns
            // him back each time he sets off, and he goes out and back in for ever)
            const bool cleared = mGo && static_cast<s32>(abe.mFrame) <= mBelowGoUntil;
            // (at a run to hide, some 5 frames a cell; and seen, he has some 30 frames before it throws)
            const s32 lead = cleared ? 10 : 6 * static_cast<s32>(hideWay.size()) + 15;
            const s32 seen = BelowSeen(bot, abe.mX, abe.mY, 0, lead);
            threat = seen <= lead;
        }
        if (threat && !hidden && !mBelowHiding && abe.mMove != Move::eAir && abe.mMove != Move::eHang)
        {
            // (one following him is told to wait first: it would follow him along its floor into the electric wall)
            for (u32 id : mTeam.mMuds)
            {
                const Entity* m = world.Find(id);
                // (not one in the barrier or through it: stopped there it is in it when it comes back on, measured.
                // Through, it follows him on its own floor away from it)
                s32 fx = 0;
                s32 fy = 0;
                if (m)
                {
                    Domain::MudAt(*m, fx, fy);
                }
                const bool atWall = mTeam.mBarrier >= 0 && (std::abs(fx - wallMid) < 60 || (fx < wallMid ? -1 : 1) == (abe.mX < wallMid ? -1 : 1));
                if (m && m->mLive && m->mFollowing && mBelowSince > 10 && !atWall)
                {
                    if (abe.mMove != Move::eIdle)
                    {
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    mBelowSince = 0;
                    bot.Log("wait, said to Mudokon#" + std::to_string(id) + " at " + std::to_string(m->mLiveX) + ": a flying Slig would see him, he hides");
                    return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
                }
            }
            mBelowSince++;
            if (canHide && ++mBelowHides <= 300)
            {
                bot.Log("a flying Slig would see him: into the invisible zone " + std::to_string(hideWay.size()) + " steps off until it has gone" + BelowFliersNote(bot));
                mBelowHiding = true;
                mBelowBack = node;
                const NavGraph* graph = &nav;
                mGo = std::make_unique<GoToTask>("into an invisible zone", [graph, wallMid, keepSide](s32 n)
                                                 { return (graph->Nodes()[n].mHidden || graph->Nodes()[n].mHiddenStill) && (keepSide == 0 || (graph->Nodes()[n].mX < wallMid ? -1 : 1) == keepSide); });
            }
        }
        // (there: done going, though he may be in it crouched, rolled into a cell too low to stand up in, as the ones
        // at 1812 and 1837 on the walkway are, where the way there doesn't see itself as over)
        if (mBelowHiding && hidden && mGo && abe.Settled())
        {
            mGo.reset();
        }
        if (mBelowHiding && !mGo)
        {
            // Out again once the way back to where he was and some time there are clear of them
            const s32 back = mBelowBack >= 0 ? mBelowBack : node;
            // (only where it was is it as before: the way on from here is seen to by each move, goTo. Where he was may
            // be no place to go back to: the door's screen of the Mines' path 7, where its flying Slig is nearly
            // always, on his way down)
            const bool sameScreen = back >= 0 && nav.CameraOf(nav.Nodes()[back].mX, nav.Nodes()[back].mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5);
            const s32 travel = sameScreen && node >= 0 ? std::abs(nav.Nodes()[back].mX - abe.mX) / 2 + 25 : 0;
            bool clear = mBelowAway >= 30 && BelowSeen(bot, abe.mX, abe.mY, 0, 25) > 25;
            if (sameScreen && clear)
            {
                clear = BelowSeen(bot, nav.Nodes()[back].mX, nav.Nodes()[back].mY, 0, travel + 60) > travel + 60;
            }
            if (!clear && hidden)
            {
                if (++mBelowWaitsHidden > 3000)
                {
                    return TaskStep::Failed("the flying Slig never went from the Mudokons' screens");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            mBelowHiding = false;
            mBelowWaitsHidden = 0;
            mBelowBack = -1;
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
    const Entity* firstWheel = world.Find(mTeam.mWheels[0]);
    const s32 wheelNode = firstWheel ? Domain::UseNode(nav, *firstWheel, nullptr) : -1;
    if (wheelNode < 0 || mTeam.mLead < 0)
    {
        return TaskStep::Failed("no wheel");
    }
    const s32 floorY = nav.Nodes()[wheelNode].mY;
    const s32 leadLine = nav.Nodes()[mTeam.mLead].mLine;
    const s32 cell = NavGraph::GridStep(firstWheel->mHalf);
    // The cell of a floor nearest x (of camera cam, if not -1)
    const auto nearest = [&nav](s32 line, s32 x, s32 cam)
    {
        s32 best = -1;
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (n.mLine == line && !n.mRide && !n.mLow && !n.mHazard && n.mTrapDoor < 0 && (cam < 0 || nav.CameraOf(n.mX, n.mY - 5) == cam) && (best < 0 || std::abs(n.mX - x) < std::abs(nav.Nodes()[best].mX - x)))
            {
                best = static_cast<s32>(i);
            }
        }
        return best;
    };
    const auto goTo = [&](s32 node, const std::string& why) -> TaskStep
    {
        if (node < 0 || ++mBelowGoes > 600)
        {
            return TaskStep::Failed("can't get to where the Mudokons over him are seen to from");
        }
        // (one following him on their floor, short of the barrier or through it, is told to wait before he goes to its
        // other side: it would follow him into it. The Mines' path 7: up the well to 1362 with one following at 1287)
        if (mTeam.mBarrier >= 0)
        {
            const NavFeature& barrier = nav.Input().mFeatures[mTeam.mBarrier];
            const s32 mid = (barrier.mX1 + barrier.mX2) / 2;
            for (u32 id : mTeam.mMuds)
            {
                const Entity* m = world.Find(id);
                s32 fx = 0;
                s32 fy = 0;
                if (m)
                {
                    Domain::MudAt(*m, fx, fy);
                }
                if (m && m->mLive && m->mFollowing && std::abs(fy - floorY) >= 30 && std::abs(fx - mid) >= 40 && (fx < mid) != (nav.Nodes()[node].mX < mid))
                {
                    mBelowGoes--;
                    if (abe.mMove == Move::eCrouch)
                    {
                        return TaskStep::Do(Prim::Press(Btn::eUp));
                    }
                    if (!abe.Settled() || abe.mMove != Move::eIdle || mBelowSince < 20)
                    {
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    if (++mBelowTalks > 120)
                    {
                        return TaskStep::Failed("a Mudokon following him wouldn't wait short of the barrier");
                    }
                    mBelowSince = 0;
                    bot.Log("wait, said to Mudokon#" + std::to_string(id) + " at " + std::to_string(fx) + ": he goes to the other side of the barrier");
                    return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
                }
            }
        }
        // (not into a flying Slig's sight on the way: where he is, along the floor, and there for a while, as long as
        // the walk takes to each)
        if (!world.mFliers.empty())
        {
            const NavNode& to = nav.Nodes()[node];
            const s32 dist = std::abs(to.mX - abe.mX) + std::abs(to.mY - abe.mY);
            const bool level = std::abs(to.mY - abe.mY) < 20;
            bool clear = true;
            for (s32 k = 0; k <= 4 && clear; k++)
            {
                if (!level && k != 0 && k != 4)
                {
                    continue;
                }
                const s32 x = abe.mX + (to.mX - abe.mX) * k / 4;
                const s32 y = k == 4 ? to.mY : abe.mY;
                // (at a walk, 2.8 a frame, some 3 with the turn and start; and once there, time for a word)
                // (crouched in a cell too low to stand in, he rolls out and stands first)
                const s32 eta = (abe.mMove == Move::eCrouch ? 20 : 0) + dist * k / 4 / 3;
                const s32 until = eta + 25 + (k == 4 ? 50 : 0);
                clear = BelowSeen(bot, x, y, std::max(0, eta - 15), until) > until;
            }
            if (!clear)
            {
                mBelowGoes--;
                if (mBelowWaitsHidden++ % 200 == 0)
                {
                    bot.Log(why + ": a flying Slig would see him on the way, waiting");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        bot.Log(why + ": to " + std::to_string(nav.Nodes()[node].mX) + "," + std::to_string(nav.Nodes()[node].mY));
        mGo = GoToNode(node);
        // (seen to be clear all the way: not hidden from on the way for what is further off)
        mBelowGoUntil = static_cast<s32>(abe.mFrame) + (std::abs(nav.Nodes()[node].mX - abe.mX) + std::abs(nav.Nodes()[node].mY - abe.mY)) / 3 + 20;
        return FromBelow(bot, "");
    };

    // The lever, its trap door and the barrier on their way to it (for those still to be dropped)
    const Entity* lever = mTeam.mLever ? world.Find(mTeam.mLever) : nullptr;
    bool leverLeft = false;
    const s32 leverNode = lever ? Domain::UseNode(nav, *lever, &leverLeft) : -1;
    const NavFeature* trap = mTeam.mTrap >= 0 ? &nav.Input().mFeatures[mTeam.mTrap] : nullptr;
    const NavFeature* wall = mTeam.mBarrier >= 0 ? &nav.Input().mFeatures[mTeam.mBarrier] : nullptr;
    // (the way they come to it: -1 to the left)
    // (the same for all of them, wherever each is now: from the barrier's side of the trap door. One through the
    // barrier and on past the trap door is past it, not coming from that side)
    const auto sideOf = [trap, wall](s32 x)
    {
        const s32 from = wall ? (wall->mX1 + wall->mX2) / 2 : x;
        return trap && (trap->mX1 + trap->mX2) / 2 < from ? -1 : 1;
    };
    const auto pastOf = [&](s32 x)
    {
        const s32 side = sideOf(x);
        return !wall || (x - (side < 0 ? wall->mX1 : wall->mX2)) * side > 0;
    };

    // The one to see to: one on the wheels' floor that isn't at a wheel, first (led to a free one). Else of those still
    // to be dropped the one under way (following him, past the barrier, or the one that listens), else the first. Else
    // one that stands at its wheel and isn't turning it, told to work: only once all are down, as the guide has it
    // ("Repeat this twice more, then jump into the well"): measured, one at work goes back to its chisel once he is
    // off its screen, and he is, at the lever.
    const auto wheelAt = [&](s32 x) -> const Entity*
    {
        for (u32 id : mTeam.mWheels)
        {
            const Entity* w = world.Find(id);
            if (w && x >= w->mX1 - 6 && x <= w->mX2 + 6)
            {
                return w;
            }
        }
        return nullptr;
    };
    const Entity* mud = nullptr;
    bool onFloor = false;
    s32 mx = 0;
    s32 my = 0;
    std::vector<const Entity*> ups;
    s32 upRank = -1;
    const Entity* placed = nullptr;
    s32 placedX = 0;
    s32 placedY = 0;
    // (the wheels one stands at, on the floor: not led to)
    std::vector<const Entity*> taken;
    for (u32 id : mTeam.mMuds)
    {
        const Entity* m = world.Find(id);
        if (!m || m->mGone)
        {
            bot.WantLossRewind();
            return TaskStep::Failed("lost a Mudokon");
        }
        s32 x = 0;
        s32 y = 0;
        Domain::MudAt(*m, x, y);
        const bool there = std::abs(y - floorY) < 30;
        if (there)
        {
            // (one following him that stands at a free wheel stays there, whichever way he goes: Mudokon::StopAtWheel.
            // Measured: a hello said under the next one is answered by the one at its wheel too, and it follows, and
            // stays)
            // (standing there for a few frames: not on its way past it)
            std::pair<s32, s32>& still = mBelowStillAt[id];
            still = {x, still.first == x ? still.second + 1 : 0};
            const Entity* w = still.second >= 8 ? wheelAt(x) : nullptr;
            if (w)
            {
                taken.push_back(w);
            }
            if (m->mLive && m->mState / 100 == 3)
            {
                continue;
            }
            if (w)
            {
                if (!placed)
                {
                    placed = m;
                    placedX = x;
                    placedY = y;
                }
                continue;
            }
            if (!onFloor)
            {
                mud = m;
                onFloor = true;
                mx = x;
                my = y;
            }
            continue;
        }
        ups.push_back(m);
        const s32 rank = m->mLive && (m->mFollowing || pastOf(x)) ? 2 : m->mLive && m->mState / 100 == 4 ? 1 : 0;
        if (!onFloor && rank > upRank)
        {
            upRank = rank;
            mud = m;
            mx = x;
            my = y;
        }
    }
    if (!mud && placed)
    {
        // All down and each at its wheel: told all together, all o' ya, work, from under the wheels. (Measured: a hello
        // to one stops those already at work, Brain_3_TurnWheel, and they go back to their chisels.)
        s32 sumX = 0;
        for (u32 id : mTeam.mWheels)
        {
            const Entity* w = world.Find(id);
            sumX += w ? w->CentreX() : 0;
        }
        const s32 middle = nearest(leadLine, sumX / std::max<s32>(1, static_cast<s32>(mTeam.mWheels.size())), -1);
        if (mBelowMud != placed->mId)
        {
            mBelowMud = placed->mId;
            mBelowTalks = 0;
            bot.Log("all three at their wheels, Mudokon#" + std::to_string(placed->mId) + " at " + std::to_string(placedX) + " not at work: all of them told to work");
        }
        if (bot.AbeNode() != middle)
        {
            return goTo(middle, "under the middle of the wheels, to tell them all to work");
        }
        return GroupSay(bot, bot.SpeakWork(), "work, all of them at their wheels");
    }
    if (!mud)
    {
        // All at work: the logic's switch follows
        if (++mBelowWaits > 400)
        {
            return TaskStep::Failed("the wheels all turn and the switch doesn't come on");
        }
        return TaskStep::Do(Prim::Wait(5));
    }
    if (mud->mId != mBelowMud)
    {
        mBelowMud = mud->mId;
        mBelowTalks = 0;
        mBelowWaits = 0;
        mBelowLeads = 0;
        mBelowSince = 1000;
        bot.Log("Mudokon#" + std::to_string(mud->mId) + " at " + std::to_string(mx) + "," + std::to_string(my) + (onFloor ? ": to a wheel" : ": to be dropped onto the wheels' floor"));
    }
    mBelowStill = mx == mBelowLastX ? mBelowStill + 1 : 0;
    mBelowLastX = mx;
    mBelowSince++;
    mBelowPulled++;

    if (!onFloor)
    {
        if (!trap || leverNode < 0)
        {
            return TaskStep::Failed("a Mudokon isn't on the wheels' floor and can't be dropped onto it");
        }
        // (open while its switch is as it starts, shut: TrapDoor.cpp)
        const bool trapOpen = world.Switch(trap->mSwitch) == (trap->mStartClosed ? 1 : 0);
        const s32 side = sideOf(mx);
        // (its near side, as it comes, and its far one)
        const s32 wallNear = wall ? (side < 0 ? wall->mX2 : wall->mX1) : 0;
        const bool past = pastOf(mx);
        const bool atLever = bot.AbeNode() == leverNode;
        const s32 talkLine = nav.Nodes()[leverNode].mLine;
        const s32 trapY = nav.Nodes()[nav.Edges()[mTeam.mDrop].mFrom].mY;
        const auto pull = [&](const std::string& why)
        {
            mBelowPulled = 0;
            bot.Log("pulling Lever#" + std::to_string(lever->mId) + " with Mudokon#" + std::to_string(mud->mId) + " at " + std::to_string(mx) + ": " + why);
            // (the action button: up by a lever is a jump, Abe::HandleDoAction)
            return TaskStep::Do(Prim::Press(Btn::eAction));
        };
        const auto toLever = [&](const std::string& why) -> TaskStep
        {
            if (!atLever)
            {
                return goTo(leverNode, why);
            }
            if (abe.mFacingLeft != leverLeft)
            {
                return TaskStep::Do(Prim::Face(leverLeft));
            }
            return TaskStep::Do(Prim::Wait(0));
        };
        // Where it is dropped from: a cell of the trap door that is not at a wheel. Dropped onto a wheel whose switch
        // is off it works that one or none (Mudokon::FindWheel), and a hello said under two at one place is answered
        // by the one first in the game's list, which may be the one turning a wheel there. (The Mines' path 7: a
        // cell short of him at the lever it stops at 1237, on the first wheel; 1262 is the trap door's other cell.)
        s32 landX = -100000;
        // (the cells over the trap door, on the grid of the cell it is dropped from: there may be no cell of the graph
        // on it, the Mines' path 7 has its drop from 1287, past the trap door's end at 1276)
        const s32 dropX = nav.Nodes()[nav.Edges()[mTeam.mDrop].mFrom].mX;
        for (s32 k = -4; k <= 4; k++)
        {
            const s32 cx = dropX + k * cell;
            bool atWheel = false;
            for (u32 id : mTeam.mWheels)
            {
                const Entity* w = world.Find(id);
                atWheel = atWheel || (w && cx >= w->mX1 - 6 && cx <= w->mX2 + 6);
            }
            if (cx >= trap->mX1 && cx <= trap->mX2 && !atWheel && std::abs(cx - mx) < std::abs(landX - mx))
            {
                landX = cx;
            }
        }
        if (landX < -50000)
        {
            landX = nav.Nodes()[nav.Edges()[mTeam.mDrop].mFrom].mX;
        }
        // (or over a wheel that none stands at yet: dropped there it is at that wheel. The Mines' path 7: stopped at
        // 1237 by a hide, with wheel 1 still free, the others led to the far wheels first)
        const Entity* landWheel = mx >= trap->mX1 - 6 && mx <= trap->mX2 + 6 ? wheelAt(mx) : nullptr;
        const bool onLand = std::abs(my - trapY) < 25 && (std::abs(mx - landX) <= 8 || (landWheel && std::find(taken.begin(), taken.end(), landWheel) == taken.end()));
        if (past)
        {
            // (it comes to a cell short of him: so he stands a cell past where it is to stop)
            const s32 dir = mx == landX ? side : (landX > mx ? 1 : -1);
            const s32 call = nearest(talkLine, landX + dir * cell, -1);
            if (mud->mFollowing)
            {
                if (bot.AbeNode() != call)
                {
                    return goTo(call, "a cell past where Mudokon#" + std::to_string(mud->mId) + " is to stop on the trap door");
                }
                if (!abe.Settled() || abe.mMove != Move::eIdle)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                if (onLand && mBelowStill >= 3 && mBelowSince > 20)
                {
                    if (++mBelowLeads > 8)
                    {
                        return TaskStep::Failed("the Mudokon wouldn't wait on the trap door");
                    }
                    mBelowSince = 0;
                    bot.Log("wait, said to Mudokon#" + std::to_string(mud->mId) + " at " + std::to_string(mx) + ", on the trap door");
                    return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
                }
                if (++mBelowWaits > 1500)
                {
                    return TaskStep::Failed("the Mudokon didn't come onto the trap door");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            if (onLand && mud->mLive)
            {
                const TaskStep at = toLever("to the lever, Mudokon#" + std::to_string(mud->mId) + " waits on the trap door");
                if (at.mKind != TaskStep::Kind::ePrim || !atLever || abe.mFacingLeft != leverLeft)
                {
                    return at;
                }
                if (!abe.Settled())
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                if (!trapOpen && mBelowPulled > 60)
                {
                    return pull("on the trap door");
                }
                if (++mBelowWaits > 1500)
                {
                    return TaskStep::Failed("the Mudokon on the trap door didn't drop");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            // (past it and stopped elsewhere: called to the trap door)
            if (bot.AbeNode() != call)
            {
                return goTo(call, "a cell past the trap door, to call Mudokon#" + std::to_string(mud->mId) + " onto it");
            }
            if (abe.Settled() && mx != abe.mX && abe.mFacingLeft != (mx < abe.mX))
            {
                return TaskStep::Do(Prim::Face(mx < abe.mX));
            }
            return BelowTalk(bot, *mud, bot.SpeakFollow(), "follow me, onto the trap door");
        }
        // Coming up to the barrier, called from the lever: pulled as it is 42 to 58 short of it (through it before it is
        // back on, measured: pulled 71 short it walked into it once it was on again)
        if (mud->mFollowing && atLever)
        {
            if (abe.mFacingLeft != leverLeft)
            {
                return TaskStep::Do(Prim::Face(leverLeft));
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            const s32 shortOf = (wallNear - mx) * side;
            if (!trapOpen && shortOf >= 42 && shortOf <= 58 && mBelowPulled > 60)
            {
                return pull("coming up to the barrier, " + std::to_string(shortOf) + " short of it");
            }
            if (++mBelowWaits > 1500)
            {
                return TaskStep::Failed("the Mudokon didn't come up to the barrier");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // Where they wait, short of the barrier, and where he stands over that for it
        const s32 waitX = wallNear - side * 88;
        const s32 stop = nearest(talkLine, wallNear - side * 63, -1);
        bool allWait = true;
        bool anyFollow = false;
        s32 listening = 0;
        for (const Entity* m : ups)
        {
            s32 x = 0;
            s32 y = 0;
            Domain::MudAt(*m, x, y);
            if (pastOf(x))
            {
                continue;
            }
            allWait = allWait && std::abs(x - waitX) <= 40 && !m->mFollowing;
            anyFollow = anyFollow || (m->mLive && m->mFollowing);
            listening += m->mLive && m->mState / 100 == 4 ? 1 : 0;
        }
        if (allWait)
        {
            // All of them there: from the lever, one at a time. Those that all listen still (told to wait all
            // together) are told to work first, then one is said hello to ("get just one Mudokon (make them 'Work' if
            // they're all still at attention) to 'Follow me' when you're in position to pull the lever").
            const TaskStep at = toLever("to the lever, to call Mudokon#" + std::to_string(mud->mId) + " over the barrier from");
            if (at.mKind != TaskStep::Kind::ePrim || !atLever || abe.mFacingLeft != leverLeft)
            {
                return at;
            }
            if (nav.CameraOf(mx, my - 5) != nav.CameraOf(abe.mX, abe.mY - 5))
            {
                return TaskStep::Failed("the Mudokon waits on another screen than the lever's");
            }
            if (listening > 1)
            {
                return BelowTalk(bot, *mud, bot.SpeakWork(), "work (all of them listen), from the lever");
            }
            // (once it follows, it is over the barrier and onto the trap door with him at the lever: the time for that,
            // with no flying Slig to see him)
            if (mud->mLive && mud->mState / 100 == 4 && !world.mFliers.empty() && BelowSeen(bot, abe.mX, abe.mY, 0, 170) <= 170)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return BelowTalk(bot, *mud, bot.SpeakFollow(), "follow me, from the lever");
        }
        if (anyFollow)
        {
            // Led to short of the barrier all together, and told to wait there all together
            if (bot.AbeNode() != stop)
            {
                return goTo(stop, "leading the Mudokons to short of the barrier");
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bool there = true;
            for (const Entity* m : ups)
            {
                s32 x = 0;
                s32 y = 0;
                Domain::MudAt(*m, x, y);
                there = there && (pastOf(x) || !m->mFollowing || std::abs(x - waitX) <= 12);
            }
            if ((there && mBelowStill >= 3) || mBelowStill >= 40)
            {
                if (++mBelowLeads > 8)
                {
                    return TaskStep::Failed("the Mudokons wouldn't stop short of the barrier");
                }
                return GroupSay(bot, bot.SpeakWait(), "wait, short of the barrier");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // Over them on their screen: all o' ya, follow me. From as near an invisible zone as there is on it, with flying
        // Sligs about: the words take a while, and the way back to it is short (the Mines' path 7: 1787, by 1812; all
        // three hear him there, measured)
        s32 talk = nearest(talkLine, mx, nav.CameraOf(mx, my - 5));
        if (!world.mFliers.empty())
        {
            const s32 cam = nav.CameraOf(mx, my - 5);
            s32 bestGap = 100000;
            for (std::size_t i = 0; i < nav.Nodes().size(); i++)
            {
                const NavNode& n = nav.Nodes()[i];
                if (n.mLine != talkLine || n.mRide || n.mLow || n.mHazard || n.mHidden || n.mHiddenStill || n.mTrapDoor >= 0 || nav.CameraOf(n.mX, n.mY - 5) != cam)
                {
                    continue;
                }
                for (const NavNode& h : nav.Nodes())
                {
                    if (h.mLine == talkLine && (h.mHidden || h.mHiddenStill) && nav.CameraOf(h.mX, h.mY - 5) == cam)
                    {
                        const s32 gap = std::abs(h.mX - n.mX) * 1000 + std::abs(n.mX - mx);
                        if (gap < bestGap)
                        {
                            bestGap = gap;
                            talk = static_cast<s32>(i);
                        }
                    }
                }
            }
        }
        if (bot.AbeNode() != talk)
        {
            return goTo(talk, "over Mudokon#" + std::to_string(mud->mId) + ", to call them all");
        }
        if (abe.Settled() && mx != abe.mX && abe.mFacingLeft != (mx < abe.mX))
        {
            return TaskStep::Do(Prim::Face(mx < abe.mX));
        }
        return GroupSay(bot, bot.SpeakFollow(), "follow me");
    }

    // On the wheels' floor: from under it, to a wheel whose switch is off, and to work
    const Entity* at = nullptr;
    for (u32 id : mTeam.mWheels)
    {
        const Entity* w = world.Find(id);
        at = w && mx >= w->mX1 - 6 && mx <= w->mX2 + 6 ? w : at;
    }
    const s32 under = nearest(leadLine, mx, -1);
    const bool byIt = bot.AbeNode() >= 0 && nav.Nodes()[bot.AbeNode()].mLine == leadLine && std::abs(abe.mX - mx) <= 2 * cell;
    if (at && world.Switch(at->mSwitch) == 0)
    {
        // (with others still to come down: led to it, it waits there, and is told to work once all are down)
        if (!ups.empty() && mud->mFollowing)
        {
            if (!abe.Settled() || mBelowStill < 10)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return BelowTalk(bot, *mud, bot.SpeakWait(), "wait, at its wheel until the others are down");
        }
        if (!byIt && !mud->mFollowing)
        {
            return goTo(under, "under Mudokon#" + std::to_string(mud->mId) + " at WorkWheel#" + std::to_string(at->mId));
        }
        return BelowTalk(bot, *mud, bot.SpeakWork(), "work");
    }
    const Entity* target = nullptr;
    for (u32 id : mTeam.mWheels)
    {
        const Entity* w = world.Find(id);
        // (the ones not under the trap door first: one stopped over a wheel there is dropped onto it, Mudokon#onLand)
        const auto rank = [trap](const Entity* e, s32 x)
        {
            const bool under = trap && e->CentreX() >= trap->mX1 && e->CentreX() <= trap->mX2;
            return std::abs(e->CentreX() - x) + (under ? 10000 : 0);
        };
        if (w && w != at && world.Switch(w->mSwitch) == 0 && std::find(taken.begin(), taken.end(), w) == taken.end() && (!target || rank(w, mx) < rank(target, mx)))
        {
            target = w;
        }
    }
    if (!target)
    {
        if (++mBelowWaits > 600)
        {
            return TaskStep::Failed("no wheel left for the Mudokon");
        }
        return TaskStep::Do(Prim::Wait(5));
    }
    if (mud->mFollowing)
    {
        // Past the wheel along his floor: it stops at the wheel
        const s32 dir = target->CentreX() > mx ? 1 : -1;
        const s32 beyond = nearest(leadLine, target->CentreX() + dir * 2 * cell, -1);
        if (bot.AbeNode() != beyond)
        {
            if (beyond < 0 || ++mBelowGoes > 600)
            {
                return TaskStep::Failed("nowhere to lead the Mudokon over him to its wheel from");
            }
            bot.Log("leading Mudokon#" + std::to_string(mud->mId) + " to WorkWheel#" + std::to_string(target->mId) + " from under it");
            mGo = GoToNode(beyond);
            mGo->SetTopGait(Gait::eWalk);
            return FromBelow(bot, "");
        }
        if (abe.Settled() && mBelowStill >= 15 && mBelowSince > 30)
        {
            if (++mBelowLeads > 8)
            {
                return TaskStep::Failed("the Mudokon wouldn't stop at a wheel");
            }
            mBelowSince = 0;
            bot.Log("wait, said to Mudokon#" + std::to_string(mud->mId) + " at " + std::to_string(mx) + ": it stopped short of the wheel");
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!byIt)
    {
        return goTo(under, "under Mudokon#" + std::to_string(mud->mId) + ", to call it to WorkWheel#" + std::to_string(target->mId));
    }
    if (abe.Settled() && mx != abe.mX && abe.mFacingLeft != (mx < abe.mX))
    {
        return TaskStep::Do(Prim::Face(mx < abe.mX));
    }
    return BelowTalk(bot, *mud, bot.SpeakFollow(), "follow me, from under it");
}

TaskStep WorkTogetherTask::Levers(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const Entity* mine = world.Find(mTeam.mAbeWheel);
    if (!mine || mTeam.mMuds.empty())
    {
        return TaskStep::Failed("no lever, or no Mudokon for the other");
    }
    // The Mudokons' levers, in the order they come to them, and each one's cell
    std::vector<const Entity*> theirs;
    for (u32 id : mTeam.mWheels)
    {
        const Entity* lever = world.Find(id);
        if (lever && id != mTeam.mAbeWheel)
        {
            theirs.push_back(lever);
        }
    }
    if (theirs.size() > mTeam.mMuds.size())
    {
        return TaskStep::Failed("not enough Mudokons for the levers");
    }
    const s32 cell = NavGraph::GridStep(mine->mHalf);
    const auto standOf = [&](const Entity& lever)
    {
        return Domain::UseNode(nav, lever, nullptr);
    };
    const auto placed = [&](const Entity& mud, const Entity& lever)
    {
        const s32 stand = standOf(lever);
        return stand >= 0 && mud.mLive && std::abs(mud.mLiveX - nav.Nodes()[stand].mX) <= 8 && std::abs(mud.mLiveY - nav.Nodes()[stand].mY) < 20;
    };
    if (mUse)
    {
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        mLeverStage = 5;
        mPlaceWaits = 0;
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
    // Each Mudokon to its lever in turn
    for (std::size_t i = 0; i < theirs.size() && mLeverStage < 3; i++)
    {
        const Entity* mud = world.Find(mTeam.mMuds[i]);
        if (!mud || mud->mGone)
        {
            bot.WantLossRewind();
            return TaskStep::Failed("lost a Mudokon");
        }
        const s32 stand = standOf(*theirs[i]);
        if (stand < 0)
        {
            return TaskStep::Failed("no cell to pull the lever from");
        }
        if (placed(*mud, *theirs[i]) && !mud->mFollowing)
        {
            continue;
        }
        if (!mud->mFollowing && !placed(*mud, *theirs[i]))
        {
            // (talked to from the levers' floor, on its screen: it hears him anywhere on it, and comes down to him)
            const s32 under = nav.NodeAt(mud->mLive ? mud->mLiveX : mud->CentreX(), nav.Nodes()[stand].mY, mud->mHalf, 60);
            if (!mRecruit || mRecruiting != mud->mId)
            {
                if (++mRecruits > 8)
                {
                    return TaskStep::Failed("the Mudokon won't come along");
                }
                if (under >= 0 && bot.AbeNode() != under && nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(mud->mLive ? mud->mLiveX : mud->CentreX(), (mud->mLive ? mud->mLiveY : mud->mY2) - 5))
                {
                    mGo = GoToNode(under);
                    mGo->SetPullGates(true);
                    return Levers(bot, "");
                }
                mRecruit = std::make_unique<RecruitTask>(mud->mId);
                mRecruit->SetPullGates(true);
                mRecruit->SetRemote(true);
                mRecruiting = mud->mId;
            }
            const TaskStep talk = mRecruit->Next(bot, lastFailed);
            if (talk.mKind == TaskStep::Kind::eDone)
            {
                mRecruit.reset();
                return Levers(bot, "");
            }
            return talk;
        }
        mRecruit.reset();
        // It follows him by where he is along its own floor: on a floor over his it is brought to where that floor
        // lets it down first, by his going past under there ("have him Follow me to the right down to your
        // level"). Led straight for the lever it walked the ledge over him, among the Sligs, and was shot.
        const s32 mudY = mud->mLive ? mud->mLiveY : mud->mY2;
        if (std::abs(mudY - nav.Nodes()[stand].mY) > 20)
        {
            const s32 at = nav.NodeAt(mud->mLive ? mud->mLiveX : mud->CentreX(), mudY, mud->mHalf, 30);
            std::vector<s32> way;
            const NavGraph::EdgeCost mudCost = [](const NavEdge& e)
            {
                return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
            };
            s32 past = -1;
            if (at >= 0 && nav.FindPath(at, stand, mudCost, way))
            {
                for (const s32 edge : way)
                {
                    const NavEdge& e = nav.Edges()[edge];
                    if (e.mKind == EdgeKind::eFall)
                    {
                        const s32 dir = nav.Nodes()[e.mTo].mX >= nav.Nodes()[e.mFrom].mX ? 1 : -1;
                        // (as far past as he can get to: a gate may stand a cell or two on)
                        for (s32 cells = 3; cells >= 0 && past < 0; cells--)
                        {
                            const s32 cand = nav.NodeAt(nav.Nodes()[e.mTo].mX + dir * cells * cell, nav.Nodes()[e.mTo].mY, mud->mHalf, 8);
                            std::vector<s32> there;
                            if (cand >= 0 && bot.AbeNode() >= 0 && (cand == bot.AbeNode() || nav.FindPath(bot.AbeNode(), cand, bot.EdgeCostFn(), there)))
                            {
                                past = cand;
                            }
                        }
                        break;
                    }
                }
            }
            if (past < 0)
            {
                // (between two floors it is on none: on its way down)
                if (at < 0 && ++mPlaceWaits <= 400)
                {
                    return TaskStep::Do(Prim::Wait(5));
                }
                return TaskStep::Failed("no way down for the Mudokon to the levers' floor");
            }
            if (bot.AbeNode() != past)
            {
                if (mPlaceWaits++ == 0)
                {
                    bot.Log("Mudokon#" + std::to_string(mud->mId) + " is on the floor at " + std::to_string(mudY) + ": past where it comes down, to " + std::to_string(nav.Nodes()[past].mX) + "," + std::to_string(nav.Nodes()[past].mY));
                }
                mGo = GoToNode(past);
                mGo->SetPullGates(true);
                mGo->SetLeading(true);
                mGo->SetTopGait(Gait::eWalk);
                return Levers(bot, "");
            }
            if (++mPlaceWaits > 400)
            {
                return TaskStep::Failed("the Mudokon did not come down");
            }
            return TaskStep::Do(Prim::Wait(5));
        }
        // It follows: he goes a cell past its cell, on the side away from where it comes, and it stops behind him
        const s32 from = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 way = nav.Nodes()[stand].mX < from ? -1 : 1;
        s32 lead = nav.NodeAt(nav.Nodes()[stand].mX + way * cell, nav.Nodes()[stand].mY, mud->mHalf, 8);
        if (lead < 0)
        {
            lead = stand;
        }
        if (mLeverStage == 0)
        {
            mLeverStage = 1;
            mPlaceWaits = 0;
            bot.Log("leading Mudokon#" + std::to_string(mud->mId) + " to " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY) + " by Lever#" + std::to_string(theirs[i]->mId));
            mGo = GoToNode(lead);
            mGo->SetPullGates(true);
            mGo->SetLeading(true);
            mGo->SetTopGait(Gait::eWalk);
            return Levers(bot, "");
        }
        if (mLeverStage == 1)
        {
            // (until it has come up and stands)
            const bool still = mud->mLive && mud->mLiveX == mLastMudX;
            mLastMudX = mud->mLive ? mud->mLiveX : 0;
            if ((!still || !placed(*mud, *theirs[i])) && ++mPlaceWaits < 60)
            {
                return TaskStep::Do(Prim::Wait(10));
            }
            if (!placed(*mud, *theirs[i]))
            {
                bot.Log("the Mudokon stands at " + std::to_string(mud->mLiveX) + ", not at " + std::to_string(nav.Nodes()[stand].mX));
                if (++mRounds > 4)
                {
                    return TaskStep::Failed("couldn't get the Mudokon to its lever");
                }
                mLeverStage = 0;
                return TaskStep::Do(Prim::Wait(10));
            }
            mLeverStage = 2;
            return TaskStep::Do(Prim::Wait(2, bot.SpeakWait()));
        }
        // (told to wait: once it has answered)
        mLeverStage = 0;
        if (mud->mFollowing && ++mPlaceWaits < 80)
        {
            mLeverStage = 2;
            return TaskStep::Do(Prim::Wait(10));
        }
    }
    const s32 own = standOf(*mine);
    if (own < 0)
    {
        return TaskStep::Failed("no cell to pull his own lever from");
    }
    if (mLeverStage < 3)
    {
        mLeverStage = 3;
        mGo = GoToNode(own);
        mGo->SetPullGates(true);
        return Levers(bot, "");
    }
    if (mLeverStage == 5)
    {
        // (pulled: the logic's switch is checked where this was called from; again if it did not take)
        if (++mPlaceWaits < 6)
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        if (++mRounds > 6)
        {
            return TaskStep::Failed("pulling the levers together didn't do it");
        }
        mLeverStage = 3;
        mTurns = 0;
    }
    // All o' ya (one that has stood a while has gone back to not listening), work, and his own lever at once
    bool listening = true;
    for (std::size_t i = 0; i < theirs.size(); i++)
    {
        const Entity* mud = world.Find(mTeam.mMuds[i]);
        listening = listening && mud && mud->mLive && mud->mState / 100 == 4;
    }
    if (!listening && ++mTurns <= 12)
    {
        return mTurns % 2 ? TaskStep::Do(Prim::Press(bot.SpeakAll(), 6)) : TaskStep::Do(Prim::Wait(40));
    }
    bot.Log("work: the Mudokon's lever and his own");
    mUse = std::make_unique<UseTask>(mine->mId, 1);
    return TaskStep::Do(Prim::Wait(2, bot.SpeakWork()));
}

} // namespace BotAe

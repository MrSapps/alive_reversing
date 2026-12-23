#include <cmath>
#include "../TaskBase.hpp"
#include "Disarm.hpp"
#include "../../Moves/GoTo.hpp"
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

DisarmTask::~DisarmTask() = default;

const UxbAt* DisarmTask::Under(const World& world, s32 fromX, s32 toX, s32 y, bool half)
{
    const s32 lo = std::min(fromX, toX);
    const s32 hi = std::max(fromX, toX);
    for (const UxbAt& uxb : world.mUxbs)
    {
        if (!uxb.mOff && uxb.mHalf == half && std::abs(uxb.mY - y) <= 20 && uxb.mX > lo && uxb.mX < hi)
        {
            return &uxb;
        }
    }
    return nullptr;
}

const UxbAt* DisarmTask::OnWay(const World& world, const NavGraph& nav, const std::vector<s32>& path)
{
    for (std::size_t i = 0; i < path.size() && i < 40; i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        if (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump)
        {
            continue;
        }
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        if (const UxbAt* uxb = Under(world, a.mX, b.mX, a.mY, a.mHalf))
        {
            return uxb;
        }
    }
    return nullptr;
}

bool DisarmTask::DoorNext(Bot& bot, const UxbAt& uxb, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mArm || mStand < 0 || mStand >= static_cast<s32>(nav.Nodes().size()) || !bot.IsAe() || !bot.SavesMudokons())
    {
        return false;
    }
    const NavNode& stand = nav.Nodes()[mStand];
    if (stand.mTrapDoor < 0 || !Domain::ZoneCycled(nav, nav.Input().mFeatures[stand.mTrapDoor].mSwitch, stand.mX, stand.mY))
    {
        return false;
    }
    const NavFeature& door = nav.Input().mFeatures[stand.mTrapDoor];
    const s32 cell = NavGraph::GridStep(mHalf);
    const s32 dir = mX > stand.mX ? 1 : -1;
    const u32 toward = dir > 0 ? Btn::eRight : Btn::eLeft;
    // (its light goes green every 24 frames for 12, the pattern of these: one red, one green (UXB.cpp, a tick each 12))
    if (uxb.mGreen && !mDoorWasGreen)
    {
        mDoorGreenAt = abe.mFrame;
    }
    mDoorWasGreen = uxb.mGreen;
    const bool onDoor = abe.mX >= door.mX1 - 4 && abe.mX <= door.mX2 + 4 && std::abs(abe.mY - stand.mY) <= 12;
    // Off: on over where it was at once, a roll, before the door opens under him
    if (uxb.mOff)
    {
        if (onDoor && abe.mOnGround)
        {
            out = TaskStep::Do(abe.mMove == Move::eCrouch ? Prim::Press(toward, 4) : Prim::Wait(1));
            return true;
        }
        if (abe.mMove == Move::eRoll)
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        bot.Log("the UXB at " + std::to_string(mX) + " is off, and he is off the trap door");
        out = TaskStep::Done();
        return true;
    }
    if (onDoor && abe.mOnGround && mDoorBack)
    {
        out = TaskStep::Do(Prim::Press(dir > 0 ? Btn::eLeft : Btn::eRight, 4));
        return true;
    }
    if (onDoor && abe.mOnGround)
    {
        if (!mDoorOn)
        {
            mDoorOn = true;
            bot.Log("on the trap door by the UXB at " + std::to_string(mX) + " " + std::to_string(abe.mFrame - mDoorRollAt) + " frames after the roll");
        }
        if (abe.mMove != Move::eCrouch || abe.mFacingLeft != (dir < 0))
        {
            out = TaskStep::Do(abe.mMove == Move::eCrouch ? Prim::Press(toward, 4) : Prim::Wait(1));
            return true;
        }
        // (too late in the door's turn for a slap and the roll on: back off it the way he came, and another turn)
        s32 sinceShut = 0;
        bot.SwitchCycles(door.mSwitch, &sinceShut);
        if (bot.GetWorld().Switch(door.mSwitch) == (door.mStartClosed ? 0 : 1) && sinceShut >= 36)
        {
            bot.Log("too late in the trap door's turn for the UXB at " + std::to_string(mX) + ": back off it");
            mDoorBack = true;
            out = TaskStep::Do(Prim::Press(dir > 0 ? Btn::eLeft : Btn::eRight, 4));
            return true;
        }
        // (slapped early in a green, the slap lands half a dozen frames on, still in it)
        if (uxb.mGreen && abe.mFrame - mDoorGreenAt <= 4 && mSlaps < 6)
        {
            mSlaps++;
            bot.Log("slaps the UXB at " + std::to_string(mX) + " from the trap door, " + std::to_string(abe.mFrame - mDoorRollAt) + " frames after the roll");
            out = TaskStep::Do(Prim::Press(Btn::eAction));
            return true;
        }
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    mDoorOn = false;
    mDoorBack = false;
    if (abe.mMove == Move::eRoll || abe.mMove == Move::eAir || abe.mMove == Move::eBusy)
    {
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    // To the cell before the door, crouched, facing it
    const s32 before = nav.NodeAt(stand.mX - dir * cell, stand.mY, mHalf, 8);
    if (before < 0)
    {
        return false;
    }
    if (bot.AbeNode() != before)
    {
        if (!mGo)
        {
            mGo = std::make_unique<GoToTask>("to the cell before the trap door", [before](s32 n)
                                             { return n == before; });
            mGo->SetStayDown();
        }
        TaskStep go;
        if (!RunGo(mGo, bot, "", go))
        {
            out = go;
            return true;
        }
        if (go.mKind == TaskStep::Kind::eFailed)
        {
            out = go;
            return true;
        }
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    mGo.reset();
    if (abe.mMove != Move::eCrouch)
    {
        out = TaskStep::Do(abe.mFacingLeft != (dir < 0) ? Prim::Face(dir < 0) : Prim::Press(Btn::eDown));
        return true;
    }
    if (abe.mFacingLeft != (dir < 0))
    {
        out = TaskStep::Do(Prim::Press(Btn::eUp));
        return true;
    }
    // Onto it as it shuts, timed so that a green comes on as he is crouched on it: the door is floor from some 10
    // frames after its switch goes over till 51 after, the roll is some kDoorRoll frames, and the slap and the roll on
    // some 20 more. (A door's turn is 102 frames, the light's 24: a turn that fits comes within four.)
    constexpr s32 kDoorRollFrom = 8;
    constexpr s32 kDoorRoll = 7;
    s32 since = 0;
    const bool cycles = bot.SwitchCycles(door.mSwitch, &since);
    const bool shut = bot.GetWorld().Switch(door.mSwitch) == (door.mStartClosed ? 0 : 1);
    bool greenFits = false;
    if (mDoorGreenAt != 0)
    {
        const s32 arrive = static_cast<s32>(abe.mFrame) + kDoorRoll;
        s32 green = static_cast<s32>(mDoorGreenAt);
        while (green < arrive)
        {
            green += 24;
        }
        greenFits = green - arrive <= 4;
    }
    if (cycles && shut && since >= kDoorRollFrom && since <= kDoorRollFrom + 2 && greenFits && mDoorWaits < 6000)
    {
        mDoorRollAt = abe.mFrame;
        bot.Log("rolls onto the trap door by the UXB at " + std::to_string(mX) + ", " + std::to_string(since) + " frames after it shut");
        out = TaskStep::Do(Prim::Press(toward, 4));
        return true;
    }
    if (mDoorWaits++ == 0)
    {
        bot.Log("the UXB at " + std::to_string(mX) + " is done from the trap door beside it, which opens by turns: waits for a turn that fits its light");
    }
    if (mDoorWaits > 6000)
    {
        out = TaskStep::Failed("no turn of the trap door fits the UXB's light");
        return true;
    }
    out = TaskStep::Do(Prim::Wait(1));
    return true;
}

bool DisarmTask::GuardNext(Bot& bot, const UxbAt& uxb, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    // (the edges the way past the beats kept the stretch to are let go once it is over)
    if (!mWay && bot.KeepsTo())
    {
        bot.KeepTo({});
    }
    if (mGuard < 0)
    {
        mGuard = 0;
        const NavNode& st = nav.Nodes()[mStand];
        if (const s32 shadow = BeatWayTask::ShadowFor(nav, bot.GetWorld(), mHalf, mStand, mX); shadow != -2)
        {
            // (the shadow cell of that floor nearest the cell he does it from, on its side of the UXB)
            mWait = shadow;
            mGuard = mWait >= 0 ? 1 : 0;
            if (mGuard == 1)
            {
                bot.Log("the UXB at " + std::to_string(mX) + " is in sight of a Slig's beat: done from the shadow at " + std::to_string(nav.Nodes()[mWait].mX) + ", in the frames its back is turned");
            }
        }
    }
    if (mGuard != 1)
    {
        return false;
    }
    const NavNode& st = nav.Nodes()[mStand];
    const NavNode& wait = nav.Nodes()[mWait];
    const s32 cur = bot.AbeNode();
    // Slapped: back into the shadow, then done
    if (uxb.mOff != mArm)
    {
        if (mOut)
        {
            bot.HoldWindow();
        }
        if (abe.mMove == Move::eCrouch)
        {
            out = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        if (cur != mWait && abe.Settled() && mBackFrames < 400)
        {
            if (!mGo)
            {
                const s32 to = mWait;
                mGo = std::make_unique<GoToTask>("back into the shadow", [to](s32 n)
                                                 { return n == to; });
                mGo->SetQuiet(true);
            }
            TaskStep go;
            if (!RunGo(mGo, bot, "", go))
            {
                mBackFrames++;
                out = go;
                return true;
            }
            mBackFrames += 20;
        }
        else if (!abe.Settled() && mBackFrames < 400)
        {
            mBackFrames++;
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        return false;
    }
    if (!mOut)
    {
        if (cur != mWait || !abe.Settled())
        {
            if (!abe.Settled() && !mWay && !mGo)
            {
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (cur >= 0 && std::abs(nav.Nodes()[cur].mY - st.mY) <= 12 && !mWay)
            {
                // (on the floor already: back the way he came, sneaked)
                if (!mGo)
                {
                    const s32 to = mWait;
                    mGo = std::make_unique<GoToTask>("to the shadow by the UXB", [to](s32 n)
                                                     { return n == to; });
                    mGo->SetQuiet(true);
                }
                TaskStep go;
                if (!RunGo(mGo, bot, "", go))
                {
                    out = go;
                    return true;
                }
                if (go.mKind == TaskStep::Kind::eFailed && ++mWayTries > 4)
                {
                    mGuard = 0;
                    return false;
                }
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (!mWay)
            {
                auto way = std::make_unique<BeatWayTask>("Past the Sligs' beats to the shadow by the UXB", mWait);
                way->SetTimedDrops();
                mWay = std::move(way);
            }
            const TaskStep way = mWay->Next(bot, "");
            if (way.mKind == TaskStep::Kind::ePrim)
            {
                out = way;
                return true;
            }
            mWay.reset();
            if (way.mKind == TaskStep::Kind::eFailed && ++mWayTries > 4)
            {
                mGuard = 0;
                return false;
            }
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mGo.reset();
        const std::vector<BeatWayTask::Pose> job = BeatWayTask::SlapPoses(nav, abe.mX, wait.mHidden, mWait, mStand, BeatWayTask::kGreenWait, false);
        if (BeatWayTask::Unshot(nav, bot.GetWorld(), mHalf, job))
        {
            mOut = true;
            bot.KeepTo({});
            bot.HoldWindow();
            bot.Log("the Slig's back is turned for the " + std::to_string(job.size()) + " frames of the job at the UXB at " + std::to_string(mX) + ": out of the shadow");
            return false;
        }
        if (++mGuardWaits > 3000)
        {
            bot.Log("no window at the UXB at " + std::to_string(mX) + " in 6000 frames: done as before");
            mGuard = 0;
            return false;
        }
        if (mGuardWaits == 1)
        {
            bot.Log("waiting in the shadow at " + std::to_string(wait.mX) + " for the Slig's back to be turned long enough for the UXB at " + std::to_string(mX));
        }
        out = TaskStep::Do(Prim::Wait(2));
        return true;
    }
    bot.HoldWindow();
    // Out for the job: back if the Slig is not as it was and the job is no longer clear but the way back is (not once crouched at it)
    if (abe.mMove != Move::eCrouch && abe.Settled() && mAborts < 6)
    {
        const bool here = abe.mX >= std::min(wait.mX, st.mX) - 2 && abe.mX <= std::max(wait.mX, st.mX) + 2;
        const bool hid = cur >= 0 && nav.Nodes()[cur].mHidden;
        if (here && cur != mWait && !BeatWayTask::Unshot(nav, bot.GetWorld(), mHalf, BeatWayTask::SlapPoses(nav, abe.mX, hid, mWait, mStand, BeatWayTask::kGreenWait, false)) &&
            BeatWayTask::Unshot(nav, bot.GetWorld(), mHalf, BeatWayTask::SlapPoses(nav, abe.mX, hid, mWait, mStand, 0, true)))
        {
            mAborts++;
            mOut = false;
            mGo.reset();
            bot.Log("the Slig is not where its beat had it: back into the shadow from " + std::to_string(abe.mX));
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
    }
    return false;
}

TaskStep DisarmTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const UxbAt* uxb = nullptr;
    for (const UxbAt& u : bot.GetWorld().mUxbs)
    {
        if (u.mHalf == mHalf && std::abs(u.mX - mX) <= 6 && std::abs(u.mY - mY) <= 12)
        {
            uxb = &u;
        }
    }
    // (AO: when its light goes green, looked at on every turn, the waits for a beam to pass among them: a green seen
    // first after a wait may be all but over. The Stock Yards' way back, path 2, UXB#4016 at 441: the beam over him
    // passed, and on the first frame clear he slapped a green that had come on during the wait; it was red by the
    // slap, eight frames on, twenty deaths.)
    if (!bot.IsAe() && uxb && !mArm)
    {
        if (uxb->mGreen && !mWasGreen)
        {
            mGreenAt = abe.mFrame;
        }
        mWasGreen = uxb->mGreen;
    }
    if (!uxb)
    {
        // (its screen may not be there yet: over to where it is done from first)
        if (mStand >= 0 && bot.AbeNode() != mStand)
        {
            TaskStep go;
            if (!mGo)
            {
                const s32 stand = mStand;
                mGo = std::make_unique<GoToTask>("to the UXB", [stand](s32 n)
                                                 { return n == stand; });
                mGo->SetQuiet(mArm);
            }
            if (!RunGo(mGo, bot, lastFailed, go) || go.mKind == TaskStep::Kind::eFailed)
            {
                return go;
            }
        }
        return TaskStep::Failed("the UXB isn't there");
    }
    {
        TaskStep door;
        if (DoorNext(bot, *uxb, door))
        {
            return door;
        }
    }
    // (under a flying mine's track he stays down throughout: up is into the mine)
    const bool mines = GoToTask::MinesOverhead(bot, bot.AbeNode());
    if (!mArm && !bot.IsAe() && mStand >= 0 && mGuard != 0)
    {
        TaskStep guarded;
        if (GuardNext(bot, *uxb, guarded))
        {
            return guarded;
        }
    }
    // Armed: rolled off the floor on the side it was armed from, at once, before the Slig is back over it (it is
    // crouched for the slap, and a roll is quick and quiet). Scrabania's path 1: "then roll to the right off the
    // ledge".
    if (mArm && !mArmStay && !uxb->mOff && mStand >= 0 && std::abs(abe.mY - mY) <= (mHalf ? 15 : 30) && mRollOffs < 120)
    {
        mRollOffs++;
        const bool right = nav.Nodes()[mStand].mX > mX;
        if (abe.mMove == Move::eCrouch || abe.mMove == Move::eRoll)
        {
            return TaskStep::Do(Prim::Wait(1, right ? Btn::eRight : Btn::eLeft));
        }
        if (abe.mMove == Move::eIdle)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (uxb->mOff != mArm)
    {
        // (up again where that is clear of drills; under one, the way on stands him up when it is: GoToTask)
        if (abe.mMove == Move::eCrouch && !mines && GoToTask::StandClear(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale, 24))
        {
            // (AE: standing up is a motion the beam sees, about 12 frames: crouched he is not seen, so he waits crouched for it to be away. The
            // Mines' path 5, the UXB of 2887: stood up with the beam due on him, the alarm woke the Slig of 3137.)
            if (bot.IsAe() && !bot.GetWorld().BeamClear(abe.mX, abe.mY, abe.mHalfScale, 0, 0, 16) && ++mBeamWaits < 900)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        return TaskStep::Done();
    }

    // Armed for a Slig that walks over it: up to its floor only as the Slig turns its back and walks away, from under
    // its ledge (or hung from it): its walk to the far end of its beat and its stand there are the time to get to the
    // bomb, arm it and roll off. Scrabania's path 1: "Jump over the bomb on the ground and hang on the ledge. When the
    // Slig is walking away pull up and sneak to the left and arm the bomb".
    const bool under = abe.mY > mY + (mHalf ? 15 : 30) && std::abs(abe.mX - (mStand >= 0 ? nav.Nodes()[mStand].mX : mX)) <= 3 * NavGraph::GridStep(mHalf) && abe.Settled();
    if (mArm && mStand >= 0 && (abe.mMove == Move::eHang || under))
    {
        const s32 side = nav.Nodes()[mStand].mX > mX ? 1 : -1;
        // AO: hung from the ledge first, and up from the hang the moment the Slig turns its back at the near end of its
        // beat. Its walk away, its stand at the far end and its turn are some 90 frames; the climb from the hang is 18,
        // the sneak to the bomb, the crouch, the slap, the turn and the roll off some 60 more, and the Slig that sees him
        // says "freeze" before it shoots (some 14 frames). Jumped up from under the ledge (42 frames) after the Slig had
        // turned and set off (8 more), he was still on its floor when it shot: Scrabania's path 1, the UXB at 3439, all
        // six tries died at 3487, and the way without the bomb cost 140 deaths more. A hanging Abe is not on its level
        // (Slig::VOnSameYLevel): the Slig stood over him at 3487 facing him and did nothing.
        const s32 here = bot.AbeNode();
        bool hoist = false;
        for (const NavEdge& e : !bot.IsAe() && under && here >= 0 ? nav.Edges() : NoneOf<NavEdge>())
        {
            hoist = hoist || (e.mFrom == here && e.mKind == EdgeKind::eHoistUp);
        }
        const bool hung = abe.mMove == Move::eHang;
        const bool fromHang = !bot.IsAe() && (hung || hoist) && mArmWaits < 3000;
        s32 sligs = 0;
        bool allAway = true;
        bool window = true;
        s32 sligX = 0;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != mHalf || std::abs(slig.mY - mY) > 30)
            {
                continue;
            }
            // (one turning round faces the way it turns to; one stood still at the end of its beat is about to turn)
            const bool facesLeft = slig.mMotion == 5 ? !slig.mFacingLeft : slig.mFacingLeft;
            const bool backTurned = (facesLeft ? -1 : 1) == -side;
            const bool away = backTurned && slig.mMotion != 0 && slig.mMotion != 5;
            if (fromHang)
            {
                // (as it turns at the near end, no later. Up as it walked at 3464, 15 frames after its turn began, the
                // Slig turned back as he rolled for the edge, and shot him off it. Hung only as it turned, that turn
                // is let go and the next one waited for, a beat later.)
                const bool near = std::abs(slig.mX - abe.mX) <= 3 * NavGraph::GridStep(mHalf);
                sligs++;
                sligX = slig.mX;
                allAway = allAway && (away || (backTurned && slig.mMotion == 5));
                window = window && backTurned && near && slig.mMotion == 5;
                continue;
            }
            if (!away && mArmWaits < 3000)
            {
                if (mArmWaits++ == 0)
                {
                    bot.Log("arming the UXB at " + std::to_string(mX) + ": hung from the ledge till the Slig at " + std::to_string(slig.mX) + " walks away");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (fromHang && sligs > 0)
        {
            if (hung && window)
            {
                bot.Log("arming the UXB at " + std::to_string(mX) + ": up from the hang as the Slig at " + std::to_string(sligX) + " turns its back");
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (!hung && allAway)
            {
                bot.Log("arming the UXB at " + std::to_string(mX) + ": hung from the ledge while the Slig at " + std::to_string(sligX) + " is turned away");
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (mArmWaits++ == 0)
            {
                bot.Log("arming the UXB at " + std::to_string(mX) + ": " + (hung ? "hung" : "under the ledge") + " till the Slig at " + std::to_string(sligX) + " turns its back");
            }
            return TaskStep::Do(Prim::Wait(1));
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
    // A cell from it, on the side that is nearer by the ways there are
    const s32 cell = NavGraph::GridStep(mHalf);
    s32 left = nav.NodeAt(mX - cell, mY, mHalf, 12);
    s32 right = nav.NodeAt(mX + cell, mY, mHalf, 12);
    if (mStand >= 0)
    {
        left = left == mStand ? left : -1;
        right = right == mStand ? right : -1;
    }
    const s32 cur = bot.AbeNode();
    if (cur < 0)
    {
        return TaskStep::Do(Prim::Wait(4));
    }
    if (cur != left && cur != right)
    {
        // (crouched, the way there stands him up when that is clear of drills, or rolls on: GoToTask. The final
        // Zulag's UXB at 1662, done from 1637: rolled to 1687 under the drill as it rose, he stood up into it.)
        if (left < 0 && right < 0)
        {
            return TaskStep::Failed("nowhere to stand by the UXB");
        }
        mGo = std::make_unique<GoToTask>("to the UXB", [left, right](s32 n)
                                         { return n == left || n == right; });
        // (and there for as long as it takes, clear of drills: crouched in 16 frames, a green light within 30 (a tick
        // every 10, two red at most in the patterns there are), the slap's 14 and 12 up again. The final Zulag's UXB
        // at 1762,980 under a drill that comes down to the floor: walked to as the drill was up, slapped, and stood up
        // into it.)
        mGo->SetDwell(72);
        // (arming it for a Slig on that floor, sneaked: a walk is heard, and it turns to it. Abe::Motion_1_WalkLoop puts
        // out a suspicious noise, Motion_42_SneakLoop none)
        mGo->SetQuiet(mArm || mGuard == 1);
        // (rolled there, not up and down again: the final Zulag's UXB at 1762, rolled to under the drill as it rose
        // and stood up into it)
        mGo->SetStayDown();
        return Next(bot, "");
    }
    const bool faceLeft = cur == right;
    // (not a move while a motion detector's beam is on him or comes over him before it is done: the walkthrough's
    // "crouch and tap it once the beam passes you". The Mines' path 5, the UXB at 2425 by the detector at 2300:
    // tapped in the beam, the alarm brought the Sligs, and they shot the blind Mudokon by it.)
    if (!bot.GetWorld().BeamClear(abe.mX, abe.mY, abe.mHalfScale, 0, 0, 20) && ++mBeamWaits < 900)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (abe.mMove != Move::eCrouch)
    {
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        return TaskStep::Do(Prim::Press(Btn::eDown));
    }
    if (abe.mFacingLeft != faceLeft)
    {
        // Crouched the wrong way round: up and turn (round where he crouches, under a mine)
        return TaskStep::Do(Prim::Press(mines ? (faceLeft ? Btn::eLeft : Btn::eRight) : Btn::eUp));
    }
    // The slap lands half a dozen frames after the button: on the frame its light goes green there is time
    mFrames++;
    if (mFrames > 900 || mSlaps > 3)
    {
        return TaskStep::Failed("no green light to slap it on");
    }
    // (arming one that is off wants one slap, at any time)
    const bool fresh = mArm ? mSlaps == 0 : bot.IsAe() ? uxb->mGreen && !mWasGreen : uxb->mGreen && mGreenAt != 0 && abe.mFrame - mGreenAt <= 1;
    mWasGreen = uxb->mGreen;
    // (AE: the slap is a motion the beam sees too, its box reaching out towards the UXB: on the light's next green if the beam would be on
    // it. Crouched, waiting, he is not seen.)
    if (fresh && bot.IsAe() && !bot.GetWorld().BeamClear(abe.mX + (faceLeft ? -14 : 14), abe.mY, abe.mHalfScale, 0, 0, 20))
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (fresh)
    {
        mSlaps++;
        // (AO: pressed till the slap begins, not held on for a time: a wait for a motion detector's beam holds the moves
        // back (Bot::BeamHolds) and lets them go on after, and the action button held on so came again after the UXB was
        // off, which turns it on again (AO UXB::VOnAbeInteraction). The Stock Yards' way back, path 2, UXB#4016 at 441:
        // off at 12223, the beam held him till 12258, the press came again at 12259, it went on, and the next slap blew him
        // up.)
        // (a Press in both games: held till the slap begins, then let play out. A timed hold was cut by a beam hold and its owed frame slapped again)
        return TaskStep::Do(Prim::Press(Btn::eAction));
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe

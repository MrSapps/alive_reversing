#include <cmath>
#include "../TaskBase.hpp"
#include "GetRocks.hpp"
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

namespace Bot {

s32 GetRocksTask::PortalBeforeSack(const World& world, const NavGraph& nav, const AbeState& abe, bool portalLater, bool notOpen)
{
    if (nav.Input().mIsAe || !portalLater || world.mRocks > 0)
    {
        return -1;
    }
    if (!ClawOnScreen(world, nav, abe))
    {
        return -1;
    }
    const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
    for (std::size_t i = 0; i < nav.Input().mFeatures.size(); i++)
    {
        const NavFeature& portal = nav.Input().mFeatures[i];
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        if (portal.mKind != FeatureKind::ePortal || nav.CameraOf(px, portal.mY2 - 5) != cam || GoToTask::ChantScaresPortal(portal, abe.mX, abe.mY))
        {
            continue;
        }
        bool waiting = notOpen;
        for (const RockAt& at : world.mAoPortalsIdle)
        {
            waiting = waiting || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 60);
        }
        for (const RockAt& at : world.mPortalsOpen)
        {
            waiting = waiting && !(std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
        }
        if (waiting)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

GetRocksTask::~GetRocksTask() = default;

s32 GetRocksTask::AoGuard(const Bot& bot, const Entity& sack, s32 under) const
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    if (nav.Input().mIsAe || under < 0)
    {
        return -1;
    }
    bool machine = false;
    for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        machine = machine || (&world.mEntities[k] == &sack && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
    }
    const NavNode& at = nav.Nodes()[under];
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    bool guard = false;
    for (const Entity& e : world.mEntities)
    {
        guard = guard || (e.mKind == EntityKind::eSlig && !e.mGone && e.mState != 1 && e.mSwitch <= 1 && e.mHalf == at.mHalf && std::abs(e.mY2 - at.mY) <= 45 &&
                          nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam && world.mFleechKilled.count(e.mId) == 0);
    }
    if (!machine || !guard)
    {
        return -1;
    }
    // (the cell of another screen a walk goes in from onto the machine's floor, the nearest)
    s32 best = -1;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        if (e.mKind == EdgeKind::eWalk && nav.Nodes()[e.mTo].mLine == at.mLine && nav.CameraOf(from.mX, from.mY - 5) != cam && !from.mHazard &&
            (best < 0 || std::abs(from.mX - at.mX) < std::abs(nav.Nodes()[best].mX - at.mX)))
        {
            best = e.mFrom;
        }
    }
    return best;
}

bool GetRocksTask::WaitsForWhatIsOut(bool isAe, bool saves, const World& world, const Entity& sack)
{
    return isAe && saves && sack.mInputs[1] != 2 && world.mRocks == 0 && world.mAeThrowablesOut > 0 && world.mAeOutFor < 600;
}

bool GetRocksTask::SlogBy(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    for (const SlogAt& sl : world.mSlogs)
    {
        // (nor one shut off from it by a slam door: Zulag 7's bones out of RockSack#9002 at 1562, the Slog of 1500 behind
        // the door at 1387, p6/r1)
        if (!sl.mAsleep && std::abs(sl.mY - y) <= 30 && std::abs(sl.mX - x) < 400 && !Domain::ShutBetween(nav, world, sl.mX, x, sl.mY, half))
        {
            return true;
        }
    }
    return false;
}

TaskStep GetRocksTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* sack = world.Find(mSack);
    if (!sack)
    {
        return TaskStep::Failed("no such entity");
    }
    if (world.mRocks > 0)
    {
        // AO: picked up on the screen of a Slig that sees him anywhere there (AoGuard): back off that screen, at a roll from
        // his knees, before it has turned
        {
            const s32 under = Domain::UseNode(nav, *sack, nullptr);
            const s32 outside = AoGuard(bot, *sack, under);
            if (outside >= 0 && nav.CameraOf(abe.mX, abe.mY - 5) == nav.CameraOf(nav.Nodes()[under].mX, nav.Nodes()[under].mY - 5) && mAoOut++ < 3)
            {
                bot.Log("the grenade from the boom machine at " + std::to_string(sack->CentreX()) + " in hand: off the Slig's screen to " + std::to_string(nav.Nodes()[outside].mX));
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[outside].mX, abe.mMove == Move::eCrouch ? Gait::eRoll : Gait::eRun));
            }
        }
        // Picked up out in the open with a Slig awake on that floor and screen: into the nearest shadow before
        // anything else (the walkthrough: "crouch over it to pick it up, and stand and sneak back to the shadows")
        const s32 at = bot.AbeNode();
        if (sack->mInputs[1] == 2 && at >= 0 && !nav.Nodes()[at].mHidden && !mShade)
        {
            bool sligs = false;
            for (const SligAt& slig : world.mSligs)
            {
                sligs = sligs || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == abe.mHalfScale && std::abs(slig.mY - abe.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
            }
            s32 best = -1;
            for (std::size_t n = 0; sligs && n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mLine == nav.Nodes()[at].mLine && node.mHidden && !node.mHazard && std::abs(node.mX - abe.mX) <= 100 && (best < 0 || std::abs(node.mX - abe.mX) < std::abs(nav.Nodes()[best].mX - abe.mX)))
                {
                    best = static_cast<s32>(n);
                }
            }
            mShade = true;
            if (best >= 0)
            {
                if (abe.mMove == Move::eCrouch)
                {
                    mShade = false;
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[best].mX, Gait::eSneak));
            }
        }
        return TaskStep::Done();
    }
    if (mRetreat && !mGo)
    {
        mRetreat = false;
        if (mRetreatX != 0)
        {
            return TaskStep::Do(Prim::MoveTo(mRetreatX, mRetreatX == mHideX ? Gait::eWalk : Gait::eRun));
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
    const s32 cur = bot.AbeNode();
    if (cur < 0)
    {
        return TaskStep::Do(Prim::Wait(4));
    }
    const s32 cell = NavGraph::GridStep(sack->mHalf);

    // Meat, and a Paramite on the sack's level on this screen: it comes for what falls out (Paramite::FindMeat:
    // any meat in the air on its screen) and is at it as he picks it up, with the end of the floor behind it:
    // it turns on him (the Mudomo vault's path 4, at 812,680: dead 30 frames after the meat was in hand). So
    // what this sack drops is left to it, and the meat to keep is had from another sack of the level while it
    // eats, if there is one.
    if (!mBaited && mJumps > 0 && sack->mInputs[1] == 1)
    {
        bool paramite = false;
        for (const ParamiteAt& p : world.mParamites)
        {
            paramite = paramite || (!p.mPossessed && !p.Hidden() && p.mHalf == sack->mHalf && std::abs(p.mY - nav.Nodes()[cur].mY) * (sack->mHalf ? 2 : 1) <= 30 && nav.CameraOf(p.mX, p.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
        }
        for (const Entity& other : world.mEntities)
        {
            if (paramite && other.mKind == EntityKind::eRockSack && other.mInputs[1] == 1 && other.mId != sack->mId && other.mHalf == sack->mHalf && std::abs(other.mY2 - sack->mY2) <= 20 && Domain::UseNode(nav, other, nullptr) >= 0)
            {
                bot.Log("a Paramite on the level of the sack at " + std::to_string(sack->CentreX()) + ": its meat is left for it, and the meat to keep had from the sack at " + std::to_string(other.CentreX()));
                mBaited = true;
                mBaitX = sack->CentreX();
                mSack = other.mId;
                mJumps = 0;
                mWaits = 0;
                return Next(bot, "");
            }
        }
    }
    // What fell out, once it lies still: from the cell next to it, crouched, like anything picked up
    const RockAt* rock = nullptr;
    for (const RockAt& r : world.mRocksDown)
    {
        // (not what was left as bait: that is nearer the sack it fell from)
        if (mBaited && std::abs(r.mX - mBaitX) < std::abs(r.mX - sack->CentreX()))
        {
            continue;
        }
        bool unpicked = false;
        for (const std::pair<s32, s32>& u : mUnpicked)
        {
            unpicked = unpicked || (std::abs(u.first - r.mX) <= 12 && std::abs(u.second - r.mY) <= 12);
        }
        // (AE, saving them, the Brewery: not one on a floor a Slog is awake on: the bone he threw it himself, which it eats.
        // Zulag 5: the bone thrown for the Slog lay at 788,460, in the pen; taken for what fell out of the sack, he went
        // down for it by the hop off 1037,360 and the Slog eating there had him, 80 times.)
        const bool slogAt = bot.IsAe() && bot.SavesMudokons() && SlogBy(nav, world, r.mX, r.mY, r.mHalf);
        if (!unpicked && !slogAt && r.mHalf == sack->mHalf && std::abs(r.mX - sack->CentreX()) < 500 && std::abs(r.mY - nav.Nodes()[cur].mY) < 200)
        {
            rock = &r;
        }
    }
    // Down on a floor a Slog is awake on after the jump through a sack over it: on at a run in the way he jumped,
    // and up off that floor (Zulag 5: "jump to hit the sack and keep running, jumping up to the left ledge").
    // Waited for where he came down, he was eaten.
    if (mJumps > 0 && (mEscape || abe.mOnGround))
    {
        bool slog = false;
        for (const SlogAt& sl : world.mSlogs)
        {
            // (AE, saving them, the Brewery: not one shut off from him by a slam door, Zulag 7's sack at 1562 with the Slog
            // behind the door at 1387: run off up the lift each time, the sack gave nothing)
            slog = slog || (!sl.mAsleep && std::abs(sl.mY - abe.mY) <= 30 && std::abs(sl.mX - abe.mX) < 400 &&
                            !(nav.Input().mIsAe && bot.SavesMudokons() && Domain::ShutBetween(nav, world, sl.mX, abe.mX, sl.mY, abe.mHalfScale)));
        }
        if (slog || mEscape)
        {
            const s32 abeX = abe.mX;
            const s32 abeY = abe.mY;
            const bool ahead = mJumpLeft;
            const s32 cam = nav.CameraOf(abeX, abeY - 5);
            // (the danger of that floor let to him on the way off it)
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[e.mTo];
                s32 sw = 0;
                s32 value = 0;
                if (std::abs(to.mY - abeY) <= 10 && std::abs(to.mX - abeX) <= 300 && nav.Condition(e, &sw, &value) && sw > 1 && world.Switch(sw) != value)
                {
                    bot.LetDanger(sw, bot.Abe().mFrame + 3);
                }
            }
            if (!mEscape)
            {
                mEscape = true;
                bot.Log("down by a Slog after the jump through the sack: on and up off its floor");
                mGo = std::make_unique<GoToTask>("up off the Slog's floor", [&bot, abeX, abeY, ahead, cam](s32 n)
                                                 {
                                                     const NavNode& node = bot.Nav().Nodes()[n];
                                                     return node.mY <= abeY - 60 && std::abs(node.mX - abeX) <= 300 && (node.mX < abeX) == ahead && bot.Nav().CameraOf(node.mX, node.mY - 5) == cam;
                                                 });
                mGo->SetHurry(true);
            }
            if (mGo)
            {
                TaskStep go;
                if (!RunGo(mGo, bot, lastFailed, go))
                {
                    return go;
                }
                mGo.reset();
            }
            mWaits = 30;
        }
    }
    if (rock)
    {
        s32 left = nav.NodeAt(rock->mX - cell, rock->mY, rock->mHalf, 12);
        s32 right = nav.NodeAt(rock->mX + cell, rock->mY, rock->mHalf, 12);
        // (not from a cell a hoist goes down from, where there is another: down to pick them up there, he went over
        // the edge. Zulag 5's bones at 1061 by the ledge's end at 1037, the Slog under it.)
        const auto hoistsDown = [&nav](s32 node)
        {
            bool down = false;
            for (const NavEdge& e : nav.Edges())
            {
                down = down || (e.mFrom == node && e.mKind == EdgeKind::eHoistDown);
            }
            return down;
        };
        if (left >= 0 && right >= 0 && hoistsDown(left) != hoistsDown(right))
        {
            (hoistsDown(left) ? left : right) = -1;
        }
        // Out of the shadow he went back into from a boom machine's button: when the Slig that stands guard has
        // just turned its back again, and sneaked all the way (a walk is heard, and it turns at once: the
        // Barracks' path 7, shot at 664 three cells from the grenade)
        if (mHid && mHideX != 0 && sack->mInputs[1] == 2 && (left >= 0 || right >= 0) && nav.Nodes()[cur].mLine == nav.Nodes()[left >= 0 ? left : right].mLine)
        {
            if (!mOut)
            {
                const SligAt* guard = nullptr;
                for (const SligAt& slig : world.mSligs)
                {
                    if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == sack->mHalf && std::abs(slig.mY - abe.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(rock->mX, rock->mY - 5))
                    {
                        guard = &slig;
                    }
                }
                const bool away = guard && guard->mFacingLeft == (guard->mX < abe.mX);
                const bool turned = !guard || (away && mOutSeen && !mOutAway && guard->mMotion == 0);
                mOutSeen = true;
                mOutAway = away;
                if (!turned && ++mOutFrames < 1200)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("out of the shadow at " + std::to_string(abe.mX) + " for the grenade at " + std::to_string(rock->mX));
                mOut = true;
            }
            if (cur != left && cur != right)
            {
                const s32 to = left < 0 ? right : right < 0 ? left : std::abs(nav.Nodes()[left].mX - abe.mX) < std::abs(nav.Nodes()[right].mX - abe.mX) ? left : right;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[to].mX, Gait::eSneak));
            }
        }
        // AO: the grenade of a boom machine on the screen of a Slig that sees him anywhere there (AoGuard), left lying as he
        // ran off: in again at a sneak from the screen before to the cell beside it on the far side (where the sneak
        // stops), turned to it, down and picked up, and off again (GetRocksTask's start). The Rupture Farms return's
        // path 4: in from 3687 to 4386, the grenade at 4365 picked up facing left, back at a roll; the Slig still had its
        // back to him. A grenade lying there is kept while he is off the screen.
        const s32 machineUnder = Domain::UseNode(nav, *sack, nullptr);
        const s32 outside = AoGuard(bot, *sack, machineUnder);
        if (outside >= 0 && (left >= 0 || right >= 0) && cur != left && cur != right)
        {
            const s32 machineCam = nav.CameraOf(nav.Nodes()[machineUnder].mX, nav.Nodes()[machineUnder].mY - 5);
            const s32 far = left < 0 ? right : right < 0 ? left : std::abs(nav.Nodes()[left].mX - nav.Nodes()[outside].mX) > std::abs(nav.Nodes()[right].mX - nav.Nodes()[outside].mX) ? left : right;
            if (nav.CameraOf(abe.mX, abe.mY - 5) != machineCam && cur != outside)
            {
                mGo = GoToNode(outside);
                return Next(bot, "");
            }
            if (abe.mMove == Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[far].mX, Gait::eSneak));
        }
        if (cur != left && cur != right)
        {
            if (left < 0 && right < 0)
            {
                return TaskStep::Failed("nowhere to stand by the rocks");
            }
            mGo = std::make_unique<GoToTask>("to the rocks", [left, right](s32 n)
                                             { return n == left || n == right; });
            return Next(bot, "");
        }
        const bool faceLeft = cur == right;
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        if (abe.mMove != Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        // (one that will not come up, left be for the sack itself: Bonewerkz' path 4, a rock thrown at a mine
        // lay near the sack at 2537 and the pick was tried for good)
        if (++mPicks > 6)
        {
            if (rock && mUnpicked.size() < 4)
            {
                bot.Log("the rock at " + std::to_string(rock->mX) + "," + std::to_string(rock->mY) + " won't be picked up: the sack instead");
                mUnpicked.push_back({rock->mX, rock->mY});
                mPicks = 0;
                return abe.mMove == Move::eCrouch ? TaskStep::Do(Prim::Press(Btn::eUp)) : Next(bot, "");
            }
            return TaskStep::Failed("the rocks wouldn't be picked up");
        }
        return TaskStep::Do(Prim::Press(Btn::eAction, 20));
    }

    const s32 under = Domain::UseNode(nav, *sack, nullptr);
    if (under < 0)
    {
        return TaskStep::Failed("no floor under the sack");
    }
    // They take a while to fall, roll and come to rest (and after a jump through a sack over a gap Abe is no
    // longer where he jumped from)
    if (mJumps > 0 && mWaits < 30)
    {
        mWaits++;
        return TaskStep::Do(Prim::Wait(10));
    }
    // A boom machine with a Slig that stands guard on its floor and screen, and a shadow by the machine: into
    // the shadow first, and out to the button only as the Slig turns its back. All of the time it then stands
    // that way is ahead, and he needs most of it: the grenade is heard as it lands and the Slig says "What?"
    // and looks, which is slow; but when its own time to turn comes first it turns, sees him and shoots at once
    // (Slig.cpp Brain_15_Idle). Seen both ways in the Barracks' path 7: the button 44 frames after it turned
    // away, off the screen in time; the button 130 frames after, shot at the machine.
    if (sack->mInputs[1] == 2 && mJumps == 0 && !mPrimed)
    {
        const s32 cam = nav.CameraOf(nav.Nodes()[under].mX, nav.Nodes()[under].mY - 5);
        const SligAt* guard = nullptr;
        for (const SligAt& slig : world.mSligs)
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == sack->mHalf && std::abs(slig.mY - nav.Nodes()[under].mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                guard = &slig;
            }
        }
        s32 hide = -1;
        for (std::size_t n = 0; guard && n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mLine == nav.Nodes()[under].mLine && node.mHidden && !node.mHazard && std::abs(node.mX - nav.Nodes()[under].mX) <= 4 * cell && (hide < 0 || std::abs(node.mX - nav.Nodes()[under].mX) < std::abs(nav.Nodes()[hide].mX - nav.Nodes()[under].mX)))
            {
                hide = static_cast<s32>(n);
            }
        }
        if (hide < 0)
        {
            mPrimed = true;
        }
        else if (cur != hide && !mHid)
        {
            mGo = GoToNode(hide);
            return Next(bot, "");
        }
        else
        {
            mHid = true;
            mHideX = abe.mX;
            const bool away = guard->mFacingLeft == (guard->mX < abe.mX);
            const bool turned = away && mGuardSeen && !mGuardAway && guard->mMotion == 0;
            mGuardSeen = true;
            mGuardAway = away;
            if (turned || ++mHidFrames > 1200)
            {
                bot.Log("the Slig at " + std::to_string(guard->mX) + " has turned its back: out of the shadow at " + std::to_string(abe.mX) + " to the button of the boom machine");
                mPrimed = true;
            }
            else
            {
                if (abe.mMove == Move::eCrouch)
                {
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    // AO: a boom machine on the screen of a Slig awake that sees him anywhere there (AoGuard): in from the screen before at
    // a sneak (a walk is heard: it turns at once), the button, and off that screen at a run at once, the grenade left to
    // lie (it is had on the next visit). Its back is to him for 57..71 frames from when he comes in: in from 3687 to the
    // button at 4411 and out again at 3687 took 80, and it had not shot (the Rupture Farms return's path 4). Walked in,
    // he was shot at the machine.
    const s32 outside = AoGuard(bot, *sack, under);
    if (outside >= 0 && cur != under)
    {
        const NavNode& at = nav.Nodes()[under];
        if (nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(at.mX, at.mY - 5) && cur != outside)
        {
            mGo = GoToNode(outside);
            return Next(bot, "");
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        return TaskStep::Do(Prim::MoveTo(at.mX, Gait::eSneak));
    }
    if (cur != under)
    {
        if (mPrimed && mHid && nav.Nodes()[cur].mLine == nav.Nodes()[under].mLine)
        {
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[under].mX, Gait::eSneak));
        }
        mGo = GoToNode(under);
        return Next(bot, "");
    }
    // AO: a sack gives nothing while some of what it gave is out of his hands (MeatSack.cpp: the throwables' count):
    // meat thrown for a Paramite is gone once eaten, or after 600 frames lying (Meat.cpp). Waited out at the sack.
    if (!bot.IsAe() && sack->mInputs[1] == 1 && world.mThrowablesOut > 0 && world.mRocks == 0 && mOutWaits < 700)
    {
        mOutWaits += 5;
        return TaskStep::Do(Prim::Wait(5));
    }
    if (WaitsForWhatIsOut(bot.IsAe(), nav.Input().mSaves, world, *sack) && mOutWaits < 700)
    {
        if (mOutWaits == 0)
        {
            bot.Log("a rock of his is still out: the sack at " + std::to_string(sack->CentreX()) + " gives nothing yet, waiting");
        }
        mOutWaits += 5;
        return TaskStep::Do(Prim::Wait(5));
    }
    if (mJumps >= 3)
    {
        return TaskStep::Failed("nothing came out of the sack", FailWhy::eSackEmpty);
    }
    mJumps++;
    mWaits = 0;
    s32 from = -1;
    s32 takeoffX = 0;
    bool left = false;
    if (Domain::AoSackOverGap(nav, *sack, &from, &takeoffX, &left) || (std::abs(nav.Nodes()[under].mX - sack->CentreX()) > cell && Domain::SackJump(nav, *sack, &from, &takeoffX, &left)))
    {
        // It hangs over a gap: through it with a running jump off the ledge, and down to where the rocks fall
        if (abe.mFacingLeft != left)
        {
            mJumps--;
            return TaskStep::Do(Prim::Face(left));
        }
        bot.Log("running and jumping through the rock sack at " + std::to_string(sack->CentreX()));
        mJumpLeft = left;
        Prim jump = Prim::RunJump(takeoffX, left);
        // (down on a floor a Slog is awake on: on at a run from the landing into a jump up off it, the way he
        // jumped. Zulag 5: "jump to hit the sack and keep running, jumping up to the left ledge". Stopped where
        // he came down, the Slog had him.)
        // (the floor he comes down on: the nearest under the sack)
        s32 landing = under;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf == sack->mHalf && std::abs(node.mX - sack->CentreX()) <= cell && node.mY > nav.Nodes()[under].mY + 40 &&
                (landing == under || node.mY < nav.Nodes()[landing].mY))
            {
                landing = static_cast<s32>(n);
            }
        }
        const NavNode& down = nav.Nodes()[landing];
        bool slog = false;
        for (const Entity& e : world.mEntities)
        {
            slog = slog || (e.mKind == EntityKind::eSlog && !e.mGone && world.mFleechKilled.count(e.mId) == 0 && e.mHalf == down.mHalf && std::abs(e.mY2 - down.mY) <= 30 && std::abs(e.CentreX() - down.mX) < 400);
        }
        s32 best = -1;
        for (std::size_t i = 0; slog && i < nav.Edges().size(); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& a = nav.Nodes()[e.mFrom];
            const NavNode& b = nav.Nodes()[e.mTo];
            const s32 dir = left ? -1 : 1;
            if (e.mKind == EdgeKind::eRunJump && a.mLine == down.mLine && b.mY <= a.mY - 60 && (b.mX - a.mX) * dir > 0 && (e.mX - down.mX) * dir >= cell &&
                (best < 0 || (e.mX - down.mX) * dir < (nav.Edges()[best].mX - down.mX) * dir))
            {
                best = static_cast<s32>(i);
            }
        }
        // (and only once the Slogs of that floor have come under him, behind where he comes down: a Slog follows
        // him along its floor from under the ledge. Jumped at once, it was coming back from the far end and met
        // him as he landed.)
        if (slog && mSlogWaits < 600)
        {
            const s32 dir = left ? -1 : 1;
            bool behind = true;
            bool seen = false;
            for (const SlogAt& sl : world.mSlogs)
            {
                if (!sl.mAsleep && std::abs(sl.mY - down.mY) <= 30 && std::abs(sl.mX - down.mX) < 400)
                {
                    seen = true;
                    behind = behind && (sl.mX - down.mX) * dir < -2 * cell && sl.mMotion == 0;
                }
            }
            if (!seen || !behind)
            {
                mJumps--;
                mSlogWaits += 2;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        if (best >= 0)
        {
            jump.mX2 = nav.Edges()[best].mX;
            bot.Log("and on from the landing into a jump up to " + std::to_string(nav.Nodes()[nav.Edges()[best].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[best].mTo].mY) + ", off the Slog's floor");
        }
        return TaskStep::Do(jump);
    }
    // A boom machine with a Slig awake on its floor and screen: the button and off that screen at once, at a run
    // (the machine is heard: it turns to look, and shoots what it has seen even into a shadow). The walkthrough
    // of the Barracks' Slig bunks: "hit the button and run and roll to the right, stopping as soon as you cross
    // to the next screen. Sneak back."
    if (sack->mInputs[1] == 2)
    {
        const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
        for (const SligAt& slig : world.mSligs)
        {
            mRetreat = mRetreat || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == abe.mHalfScale && std::abs(slig.mY - abe.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == cam);
        }
        if (mRetreat)
        {
            // (to the nearest cell of his floor on another screen, faced before the button is pressed: a turn
            // after it is ten frames the Slig's own turn does not leave)
            s32 best = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mLine == nav.Nodes()[cur].mLine && !node.mHazard && nav.CameraOf(node.mX, node.mY - 5) != cam &&
                    (best < 0 || std::abs(node.mX - abe.mX) < std::abs(nav.Nodes()[best].mX - abe.mX)))
                {
                    best = static_cast<s32>(n);
                }
            }
            // (and on past it for two cells more where the floor goes on: he is across the edge of the screen
            // at a run then, not slowing to stand)
            for (s32 more = 0; best >= 0 && more < 2; more++)
            {
                const s32 next = nav.NodeAt(nav.Nodes()[best].mX + (nav.Nodes()[best].mX > abe.mX ? cell : -cell), nav.Nodes()[best].mY, sack->mHalf, 12);
                if (next < 0 || nav.Nodes()[next].mLine != nav.Nodes()[cur].mLine || nav.Nodes()[next].mHazard)
                {
                    break;
                }
                best = next;
            }
            // (but back into the shadow he came out of, when there is one: he is all in it long before the Slig
            // has said its "What?" and looked, and the next screen may be another Slig's. The Barracks' path 7:
            // off to 812 he met the Slig of 1012 to 1262 there, at the near end of its beat.)
            if (mHid && mHideX != 0)
            {
                best = nav.NodeAt(mHideX, nav.Nodes()[cur].mY, sack->mHalf, 12);
            }
            mRetreatX = best >= 0 ? nav.Nodes()[best].mX : 0;
            if (best >= 0 && abe.mFacingLeft != (mRetreatX < abe.mX))
            {
                mRetreat = false;
                mJumps--;
                return TaskStep::Do(Prim::Face(mRetreatX < abe.mX));
            }
            bot.Log("the button of the boom machine at " + std::to_string(sack->CentreX()) + ", and off its screen to " + std::to_string(mRetreatX) + " before the Slig there has turned");
            return TaskStep::Do(Prim::Press(Btn::eUp, 6));
        }
    }
    if (outside >= 0)
    {
        mRetreat = true;
        mRetreatX = nav.Nodes()[outside].mX;
        bot.Log("the button of the boom machine at " + std::to_string(sack->CentreX()) + " with a Slig on its screen, and off it at once to " + std::to_string(mRetreatX) + "; the grenade is had after");
        return TaskStep::Do(Prim::Press(Btn::eUp, 30));
    }
    // (AO: a bird portal on this screen that the plan goes through later, under a claw: chanted open first, while he holds
    // nothing the claw's zap would scatter, GoToTask::ClawScattersThrowables)
    // (and waited for him to stand first: come down onto the sack's ledge from the pull ring's trap door, he jumped at once)
    const bool later = mPortalChants < 40 && bot.PlanLater("Cross portal ");
    const s32 before = PortalBeforeSack(world, nav, abe, later);
    // (or its doves seen: come onto its screen in a fall, they were not yet, and he jumped at the sack)
    if (mPortalChants == 0 && mPortalStandWaits < 30 && (!abe.Settled() || before < 0) && PortalBeforeSack(world, nav, abe, later, true) >= 0)
    {
        mPortalStandWaits += 2;
        mJumps--;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (before >= 0 && abe.Settled())
    {
        const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(before)];
        if (mPortalChants++ == 0)
        {
            bot.Log("the bird portal at " + std::to_string((portal.mX1 + portal.mX2) / 2) + " chanted open before the sack: the claw on this screen would zap a chant with throwables in hand");
        }
        mJumps--;
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    bot.Log("jumping into the rock sack at " + std::to_string(sack->CentreX()));
    return TaskStep::Do(Prim::Press(Btn::eUp, 30));
}

} // namespace Bot

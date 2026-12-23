#include <cmath>
#include "../TaskBase.hpp"
#include "BlowMine.hpp"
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

BlowMineTask::~BlowMineTask() = default;

u32 BlowMineTask::AimBits(ThrowSpot::Kind kind, bool facingLeft)
{
    switch (kind)
    {
        case ThrowSpot::eUp: return Btn::eUp;
        case ThrowSpot::eLob: return facingLeft ? Btn::eRight : Btn::eLeft;
        case ThrowSpot::eForward: return facingLeft ? Btn::eLeft : Btn::eRight;
        case ThrowSpot::eDown: return Btn::eDown;
        case ThrowSpot::eCrouched: return facingLeft ? Btn::eLeft : Btn::eRight;
    }
    return 0;
}

s32 BlowMineTask::LiveMines(const World& world)
{
    s32 count = 0;
    for (const Entity& e : world.mEntities)
    {
        count += e.mKind == EntityKind::eMine && !e.mGone ? 1 : 0;
    }
    return count;
}

TaskStep BlowMineTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* mine = world.Find(mMine);
    if (!mine)
    {
        return TaskStep::Failed("no such entity");
    }
    // AO, the plan's throw at a group of mines (Domain's MineGroupThrows): done once it has taken them all, and taken
    // back for another place to throw from when it took only some. Which of two mines the rock meets at once is the one
    // first in the game's list (Rock::OnCollision), and that order is the order things were made and died in, which a
    // plan can't know. The Stock Yards' way back, path 3: from 4436,697 the forward throw at the mines by the bird portal
    // took 4565, 4589 and 4612 when the mines were made on their own screen, and only 4589 and 4565 after the run in
    // from the left; from 4411 it took the three then, and he came into path 2 with a rock for its Mine#4010.
    const bool group = !bot.IsAe() && mKind >= 0 && mFrom >= 0 && !mAlso.empty();
    if (group && mGroupTakenBack)
    {
        mGroupTakenBack = false;
        if (world.mRocks >= mRocksAtThrow)
        {
            return TaskStep::Failed("the throw at the group from there took only some of it: from another place");
        }
        // (not put back, with no save from before it: what it did is kept)
        bot.ThrowOver();
    }
    if (mine->mGone && !(group && mPhase == 2))
    {
        bot.ThrowHit();
        // Let the blast die down before walking into it
        if (mSettle++ < 4)
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        return TaskStep::Done();
    }
    if (mPhase == 2)
    {
        // It bounces a few times before it is spent
        mWait += 5;
        if (mWait < 100)
        {
            return TaskStep::Do(Prim::Wait(5));
        }
        mPhase = 0;
        // (AO: a Slog that ran onto the mines while the rock was in the air, and died of one, is kept, missed or not.
        // Its body is in the way of the rock: the Stock Yards' path 4 on the way out, the throw from 1414,316 at the
        // mines over him met the Slog at 1426,215 as it turned to come after him, and it ran on onto the mine of 1364.
        // Taken back, the Slog was let live and came down to him on every try after. "Stand beneath the Slog on the
        // ledge above and toss some rocks up to take out the bombs and the Slog.")
        if (!bot.IsAe() && static_cast<s32>(world.mSlogs.size()) < mSlogsAtThrow)
        {
            s32 gone = 0;
            for (const Entity& e : world.mEntities)
            {
                gone += e.mKind == EntityKind::eMine && e.mGone && std::find(mLiveAtThrow.begin(), mLiveAtThrow.end(), e.mSwitch) != mLiveAtThrow.end() ? 1 : 0;
            }
            if (gone > 0)
            {
                bot.Log("a Slog died on the mines while the rock was in the air at the one at " + std::to_string(mine->CentreX()) + ": kept");
                bot.ThrowOver();
                return TaskStep::Done();
            }
        }
        if (group)
        {
            // (what it did, kept for the planner: the same throw does the same while the mines are as they were)
            std::vector<s32> gone;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eMine && e.mGone && std::find(mLiveAtThrow.begin(), mLiveAtThrow.end(), e.mSwitch) != mLiveAtThrow.end())
                {
                    gone.push_back(e.mSwitch);
                }
            }
            std::sort(gone.begin(), gone.end());
            bot.GroupThrowSeen(mFrom, mKind, gone);
            s32 left = 0;
            for (const Entity& e : world.mEntities)
            {
                left += e.mKind == EntityKind::eMine && !e.mGone && std::find(mAlso.begin(), mAlso.end(), e.mSwitch) != mAlso.end() ? 1 : 0;
            }
            if (mine->mGone && left == 0)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("the throw at the group of the mine at " + std::to_string(mine->CentreX()) + (mine->mGone ? " left " + std::to_string(left) + " of the others" : " missed that one") + ": taken back");
            bot.ThrowMissed();
            bot.WantMissRewind();
            mGroupTakenBack = true;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AO, with one rock or none left: not kept, taken back as a miss, for a throw that gets the one aimed at and the
        // mines with it. The Stock Yards' way back, path 3: the throw from 4436 at the mine of 4612 by the bird portal set
        // off the one at 4565 instead, the next rock went on the mine of 4635 left over, and he came into path 2 with none for
        // its Mine#4010. "Throw a rock to take out 3 of the bombs by the portal.")
        if (LiveMines(world) < mLiveBefore && (bot.IsAe() || world.mRocks > 1))
        {
            // Not the one aimed at, but one less all the same: that is kept. It was in the rock's way, so the
            // same throw may well do for this one now.
            bot.Log("the rock set off another mine on its way to the one at " + std::to_string(mine->CentreX()));
            bot.ThrowOver();
            return TaskStep::Done();
        }
        bot.Log("the rock missed the mine at " + std::to_string(mine->CentreX()));
        bot.ThrowMissed();
        bot.WantMissRewind();
        return TaskStep::Do(Prim::Wait(1));
    }
    if (world.mRocks <= 0 && mPhase == 0)
    {
        return TaskStep::Failed("out of rocks");
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        mNoWay.push_back(mGoNode);
    }
    if (abe.mMove == Move::eHang && mPhase == 0)
    {
        // Hanging from a ledge: crouching at the top of a hoist is climbing down it, so no crouched throw
        // from this cell. Up again first.
        if (bot.AbeNode() >= 0 && std::find(mNoWay.begin(), mNoWay.end(), bot.AbeNode()) == mNoWay.end())
        {
            mNoWay.push_back(bot.AbeNode());
        }
        if (++mLost > 20)
        {
            return TaskStep::Failed("left hanging");
        }
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }

    // The place to throw from: one the rock is sure to hit from first
    std::vector<ThrowSpot> spots = Domain::ThrowSpots(nav, mine->CentreX(), mine->mY2, mine->mHalf, &bot.GetWorld());
    // (the plan's throw at a group of mines first, from its very cell: ThrowSpots' own flights know of one mine only)
    if (mKind >= 0 && mFrom >= 0 && mFrom < static_cast<s32>(nav.Nodes().size()))
    {
        ThrowSpot group;
        group.mNode = mFrom;
        group.mKind = static_cast<ThrowSpot::Kind>(mKind);
        group.mSure = true;
        spots.insert(spots.begin(), group);
    }
    const ThrowSpot* spot = nullptr;
    // From where he can get back from before anywhere else: a drop to a lower ledge is one way, and there may be
    // nothing to throw from down there
    const std::vector<s32> regions = nav.Regions();
    const s32 here = mFrom >= 0 && mFrom < static_cast<s32>(regions.size()) ? mFrom : bot.AbeNode();
    // (and past a running drill only when there is nowhere else)
    // Why there was nowhere, for the log: spots thrown from already, not got to, with a mine too near, and
    // those and the ones with a mine in the way
    s32 why[4] = {0, 0, 0, 0};
    for (s32 pass = mKind >= 0 && mFrom >= 0 ? -1 : 0; pass < 8 && !spot; pass++)
    {
        for (const ThrowSpot& s : spots)
        {
            if (pass < 0 && (s.mNode != mFrom || static_cast<s32>(s.mKind) != mKind))
            {
                continue;
            }
            if (pass == 7)
            {
                why[0] += bot.ThrowIsBad(mMine, s) ? 1 : 0;
                why[1] += std::find(mNoWay.begin(), mNoWay.end(), s.mNode) != mNoWay.end() ? 1 : 0;
            }
            if (bot.ThrowIsBad(mMine, s) || std::find(mNoWay.begin(), mNoWay.end(), s.mNode) != mNoWay.end() || (pass % 2 == 0 && !s.mSure) || (pass < 4 && here >= 0 && regions[s.mNode] != regions[here]))
            {
                continue;
            }
            const Entity* drill = s.mDrill ? world.Find(s.mDrill) : nullptr;
            if ((pass / 2) % 2 == 0 && drill && world.SweepLive(*drill))
            {
                continue;
            }
            // (a mine in between would take the rock)
            bool blocked = false;
            why[2] += pass == 7 && blocked ? 1 : 0;
            for (s32 need : s.mNeeds)
            {
                blocked = blocked || world.Switch(need) == 0;
            }
            for (const std::pair<s32, s32>& open : s.mOpen)
            {
                blocked = blocked || world.Switch(open.first) != open.second;
            }
            if (blocked)
            {
                why[3] += pass == 7 ? 1 : 0;
                continue;
            }
            spot = &s;
            break;
        }
    }
    if (!spot || mThrows >= 30)
    {
        return TaskStep::Failed("nowhere left to throw at the mine from (" + std::to_string(spots.size()) + " places: " + std::to_string(why[0]) + " missed from, " + std::to_string(why[1]) + " not got to, " + std::to_string(why[2]) + " with a mine too near, " + std::to_string(why[3] - why[2]) + " with a mine in the way, " + std::to_string(mThrows) + " throws)");
    }
    const s32 cur = bot.AbeNode();
    if (cur < 0)
    {
        // (put back in the middle of a climb: up it)
        if (++mLost > 60)
        {
            return TaskStep::Failed("off the nav graph");
        }
        return TaskStep::Do(abe.mMove == Move::eHang ? Prim::Press(Btn::eUp) : Prim::Wait(4));
    }
    mLost = 0;
    const bool crouched = spot->mKind == ThrowSpot::eCrouched;
    if (cur != spot->mNode)
    {
        mGoNode = spot->mNode;
        mGo = GoToNode(spot->mNode);
        return Next(bot, "");
    }
    const bool faceLeft = mine->CentreX() < abe.mX;
    // (AO: a bird portal of his by the mine, not open yet, on his screen: chanted open first, from here when that is three cells
    // off it or more. The blast scares its doves off, and it is gone until its screen is come back to. The Stock Yards' way
    // back, path 3: the mines by the portal of 4660 blown up first, it never opened: "Chant to open the bird portal then
    // throw a rock to take out 3 of the bombs by the portal".)
    if (mPhase == 0 && !bot.IsAe() && abe.Settled() && mPortalChants < 40)
    {
        const s32 cell = NavGraph::GridStep(abe.mHalfScale);
        for (const NavFeature& portal : nav.Input().mFeatures)
        {
            const s32 px = (portal.mX1 + portal.mX2) / 2;
            if (portal.mKind != FeatureKind::ePortal || portal.mHalf != mine->mHalf || std::abs(px - mine->CentreX()) > 200 || std::abs(portal.mY2 - mine->mY2) > 60 ||
                std::abs(px - abe.mX) < 3 * cell || nav.CameraOf(px, portal.mY2 - 5) != nav.CameraOf(abe.mX, abe.mY - 5))
            {
                continue;
            }
            bool open = false;
            for (const RockAt& at : world.mPortalsOpen)
            {
                open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
            }
            if (open)
            {
                continue;
            }
            if (mPortalChants++ == 0)
            {
                bot.Log("the bird portal at " + std::to_string(px) + " by the mine is not open yet: chanted open before the blast scares its doves off");
            }
            if (abe.mFacingLeft != (px < abe.mX))
            {
                return TaskStep::Do(Prim::Face(px < abe.mX));
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
    }
    if (mPhase == 0)
    {
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        if (crouched != (abe.mMove == Move::eCrouch))
        {
            return TaskStep::Do(Prim::Press(crouched ? Btn::eDown : Btn::eUp));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // The rock comes to hand over a few frames, and goes when a direction is held as well
        mPhase = 1;
        mThrows++;
        mLiveBefore = LiveMines(world);
        mRocksAtThrow = world.mRocks;
        mSlogsAtThrow = static_cast<s32>(world.mSlogs.size());
        mLiveAtThrow.clear();
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eMine && !e.mGone)
            {
                mLiveAtThrow.push_back(e.mSwitch);
            }
        }
        bot.ThrowBegun(mMine, *spot);
        bot.Log("throwing a rock at the mine at " + std::to_string(mine->CentreX()) + "," + std::to_string(mine->mY2) + " from " + std::to_string(spot->mCells) + " cells" + (spot->mLevel < 0 ? " below" : spot->mLevel > 0 ? " above" : "") + ", throw " + std::to_string(static_cast<s32>(spot->mKind)));
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    mPhase = 2;
    mWait = 0;
    return TaskStep::Do(Prim::Wait(6, Btn::eThrow | AimBits(spot->mKind, abe.mFacingLeft)));
}

} // namespace Bot

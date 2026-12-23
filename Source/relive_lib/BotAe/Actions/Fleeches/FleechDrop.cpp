#include <cmath>
#include "../TaskBase.hpp"
#include "FleechDrop.hpp"
#include "../Mudokons/Recruit.hpp"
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

FleechDropTask::~FleechDropTask() = default;

TaskStep FleechDropTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* lever = world.Find(mLever);
    if (!lever)
    {
        return TaskStep::Failed("no such entity");
    }
    if (!mFound)
    {
        if (!Domain::FleechDrops(nav, world, *lever, &mDrop))
        {
            return TaskStep::Failed("no Fleeches to drop");
        }
        mFound = true;
    }
    if (++mFrames > 9000)
    {
        return TaskStep::Failed("the Fleeches took too long");
    }
    const NavNode& stand = nav.Nodes()[mDrop.mStand];
    const s32 dir = mDrop.mPortalLeft ? 1 : -1;
    // A Mudokon still to be saved, and whether it stands where the gate opening lets it to the portal
    const auto placed = [&](const Entity& m)
    {
        const s32 mx = m.mLive ? m.mLiveX : m.CentreX();
        const s32 my = m.mLive ? m.mLiveY : m.mY2;
        return std::abs(my - mDrop.mFloorY) <= 12 && (mx - mDrop.mGateX) * dir < (mDrop.mRoomX - mDrop.mGateX) * dir - 12;
    };
    std::vector<const Entity*> muds;
    for (u32 id : mDrop.mMuds)
    {
        const Entity* m = world.Find(id);
        if (m && !m->mGone)
        {
            muds.push_back(m);
        }
    }
    switch (mPhase)
    {
        case 0:
        case 1:
        {
            // (the first not yet by the gate)
            const Entity* away = nullptr;
            for (const Entity* m : muds)
            {
                away = away ? away : (!placed(*m) ? m : nullptr);
            }
            bool all = true;
            for (const Entity* m : muds)
            {
                all = all && placed(*m);
            }
            if (mPhase == 0 && all)
            {
                bot.Log("the Mudokons of the portal's floor are by its gate: up to Lever#" + std::to_string(mLever));
                mPhase = 2;
                mGo.reset();
                return Next(bot, lastFailed);
            }
            if (mPhase == 0)
            {
                // Fetched: one that is not after him is gone to (a wired one tags along once he is by it; one that is not is
                // told to follow), and then all are led to the gate
                if (away && (!away->mLive || !away->mFollowing))
                {
                    if (away->mLive && away->mMood != MudMood::eWired)
                    {
                        if (!mRecruit)
                        {
                            if (++mFetches > 6)
                            {
                                return TaskStep::Failed("Mudokon#" + std::to_string(away->mId) + " does not follow");
                            }
                            mRecruit = std::make_unique<RecruitTask>(away->mId);
                        }
                        const TaskStep step = mRecruit->Next(bot, lastFailed);
                        if (step.mKind == TaskStep::Kind::ePrim)
                        {
                            return step;
                        }
                        mRecruit.reset();
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    if (!mGo && !mAtMud)
                    {
                        if (++mFetches > 6)
                        {
                            return TaskStep::Failed("Mudokon#" + std::to_string(away->mId) + " does not follow");
                        }
                        const s32 mx = away->mLive ? away->mLiveX : away->CentreX();
                        const s32 cell = NavGraph::GridStep(away->mHalf);
                        s32 by = nav.NodeAt(mx - dir * 2 * cell, mDrop.mFloorY, away->mHalf, 12);
                        by = by >= 0 && nav.Nodes()[by].mY == mDrop.mFloorY ? by : nav.NodeAt(mx, mDrop.mFloorY, away->mHalf, 12);
                        if (by < 0)
                        {
                            return TaskStep::Failed("no way to Mudokon#" + std::to_string(away->mId));
                        }
                        bot.Log("to Mudokon#" + std::to_string(away->mId) + " at " + std::to_string(mx) + " for it to tag along, from " + std::to_string(nav.Nodes()[by].mX));
                        mGo = GoToNode(by);
                    }
                    if (mGo)
                    {
                        TaskStep step;
                        if (!RunGo(mGo, bot, lastFailed, step))
                        {
                            return step;
                        }
                        if (step.mKind == TaskStep::Kind::eFailed)
                        {
                            return step;
                        }
                        mAtMud = true;
                        mWaits = 0;
                    }
                    // (there: a while for it to see him)
                    if (++mWaits < 40)
                    {
                        return TaskStep::Do(Prim::Wait(1));
                    }
                    mAtMud = false;
                    mWaits = 0;
                    if (away->mLive && away->mFollowing)
                    {
                        mPhase = 1;
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
                mPhase = 1;
                mWaits = 0;
            }
            // Led to the gate: to the cell beside it, and a while for them to come up
            if (!mGo && bot.AbeNode() != mDrop.mGather)
            {
                if (++mLeads > 6)
                {
                    return TaskStep::Failed("the Mudokons are not brought to the gate");
                }
                bot.Log("the Mudokons led to " + std::to_string(nav.Nodes()[mDrop.mGather].mX) + "," + std::to_string(nav.Nodes()[mDrop.mGather].mY) + ", by the portal's gate");
                mGo = GoToNode(mDrop.mGather);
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
            if (!all && ++mWaits < 250)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mWaits = 0;
            mPhase = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 2:
        {
            if (world.Switch(lever->mSwitch, true) != 0)
            {
                bot.Log("Lever#" + std::to_string(mLever) + " pulled: the chant, at once");
                mUse.reset();
                mPhase = 3;
                mChants = 0;
                mLastPull = mFrames;
                return Next(bot, lastFailed);
            }
            if (!mUse)
            {
                mUse = std::make_unique<UseTask>(mLever, 1);
                mUse->FixSide(mDrop.mSide);
            }
            const TaskStep step = mUse->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return step;
            }
            mUse.reset();
            if (step.mKind == TaskStep::Kind::eFailed || world.Switch(lever->mSwitch, true) == 0)
            {
                return TaskStep::Failed("the lever was not pulled" + (step.mWhy.empty() ? std::string() : ": " + step.mWhy), step);
            }
            return Next(bot, lastFailed);
        }
        default:
            break;
    }
    // The Fleeches about: where they are, and how many are left
    std::vector<RockAt> fleeches;
    for (const std::vector<RockAt>* list : {&world.mFleechesAwake, &world.mFleechesAsleep})
    {
        for (const RockAt& f : *list)
        {
            if (f.mHalf == stand.mHalf && std::abs(f.mX - stand.mX) <= 500 && f.mY >= mDrop.mGapY - 40 && f.mY <= mDrop.mFloorY + 30)
            {
                fleeches.push_back(f);
            }
        }
    }
    s32 left = 0;
    for (u32 id : mDrop.mFleeches)
    {
        const Entity* f = world.Find(id);
        left += f && !f->mGone && world.mFleechKilled.count(id) == 0 ? 1 : 0;
    }
    // (one on his ledge on its way to him that is past the trap door's far end by little enough to be on it when it opens)
    const s32 from = stand.mX < mDrop.mGapX1 ? 1 : -1;
    const s32 nearEnd = from > 0 ? mDrop.mGapX1 : mDrop.mGapX2;
    const s32 farEnd = from > 0 ? mDrop.mGapX2 : mDrop.mGapX1;
    const RockAt* coming = nullptr;
    for (const RockAt& f : fleeches)
    {
        if (!f.mClimbing && std::abs(f.mY - mDrop.mGapY) <= 8 && (f.mX - nearEnd) * from >= 4 && (f.mX - farEnd) * from <= 80)
        {
            coming = &f;
        }
    }
    if (mPhase == 3)
    {
        bool all = world.Find(mDrop.mDropped) == nullptr || world.Find(mDrop.mDropped)->mGone;
        for (const Entity* m : muds)
        {
            all = all && m->mGone;
        }
        if (!all && !coming && ++mChants < 450)
        {
            return TaskStep::Do(Prim::Wait(4, Btn::eChant));
        }
        bot.Log(all ? "the Mudokons are in: now the Fleeches (" + std::to_string(left) + ")" : coming ? "a Fleech comes at " + std::to_string(coming->mX) + "," + std::to_string(coming->mY) + ": the chant left off" : "the chant left off: not all are in");
        mPhase = 4;
        mWaits = 0;
    }
    // Shut in: all down on the portal's floor on its side of the gate, the switch off and a while gone by
    s32 in = 0;
    for (const RockAt& f : fleeches)
    {
        in += std::abs(f.mY - mDrop.mFloorY) <= 12 && (f.mX - mDrop.mGateX) * dir < -8 ? 1 : 0;
    }
    const bool allIn = left > 0 && in >= left;
    const s32 sw = world.Switch(lever->mSwitch, true);
    if (left == 0 || (allIn && sw == 0 && mFrames - mLastPull > 30))
    {
        if (left > 0 && ++mShut < 40)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log("the Fleeches are shut in by the portal (" + std::to_string(mPulls) + " pulls)");
        for (u32 id : mDrop.mFleeches)
        {
            bot.FleechKilled(id);
        }
        return TaskStep::Done();
    }
    mShut = 0;
    if (bot.AbeNode() != mDrop.mStand)
    {
        return TaskStep::Failed("off the cell the lever is pulled from");
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    const bool faceLeft = mDrop.mSide > 0;
    if (abe.mFacingLeft != faceLeft)
    {
        return TaskStep::Do(Prim::Face(faceLeft));
    }
    // (not again while the trap door is still open from the last: a second change of the switch shuts it at once)
    if (mFrames - mLastPull > 45 && (coming || (allIn && sw != 0)))
    {
        mPulls++;
        mLastPull = mFrames;
        bot.Log(coming ? "a Fleech at " + std::to_string(coming->mX) + "," + std::to_string(coming->mY) + " comes onto the trap door: the lever, pull " + std::to_string(mPulls)
                       : "the Fleeches are all down by the portal: the lever to shut them in, pull " + std::to_string(mPulls));
        return TaskStep::Do(Prim::Press(Btn::eAction));
    }
    if (++mWaits % 100 == 0)
    {
        std::string where;
        for (const RockAt& f : fleeches)
        {
            where += " " + std::to_string(f.mX) + "," + std::to_string(f.mY) + (f.mClimbing ? "c" : "");
        }
        bot.Log("waiting for the Fleeches (" + std::to_string(left) + " left, " + std::to_string(in) + " shut in, switch " + std::to_string(sw) + "):" + where);
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe

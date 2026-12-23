#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "FeedSlogs.hpp"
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

FeedSlogsTask::~FeedSlogsTask() = default;

s32 FeedSlogsTask::RunFrames(s32 eatTime, s32 lying, bool out)
{
    return out ? 200 : std::max<s32>(eatTime, 30) * std::max<s32>(lying, 1);
}

TaskStep FeedSlogsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    const World& world = bot.GetWorld();
    const Entity* slog = mDyn ? nullptr : world.Find(mSlog);
    if (!slog && !mDyn)
    {
        return TaskStep::Failed("no such Slog");
    }
    // (the stretch: a pen's, or where loose Slogs are)
    const s32 px1 = slog ? slog->mInputs[2] : mPen[0];
    const s32 px2 = slog ? slog->mInputs[3] : mPen[1];
    const s32 py = slog ? slog->mInputs[4] : mPen[2];
    if (mHad < 0)
    {
        // (a Slog awake and near on his floor on the way there: thrown from where he is, at it. One goes for a bone
        // that has landed at its height on the screen shown, Slog.cpp. Bonewerkz' path 2: the Slog by 2876 woke as
        // he came and leapt at him at 2719, short of where he was to throw from at 2762.)
        // (along the floor it is thrown from a cell at a time, for that to be looked at as he goes)
        const NavGraph& feedNav = bot.Nav();
        const s32 here = bot.AbeNode();
        // (only with a Slog about on that floor, and not after a step there has failed: then by the way as ever)
        bool slogAbout = false;
        for (const SlogAt& s : world.mSlogs)
        {
            slogAbout = slogAbout || (std::abs(s.mY - abe.mY) <= 30 && std::abs(s.mX - abe.mX) < 400);
        }
        mStepFailed = mStepFailed || !lastFailed.empty();
        bool onStandFloor = slogAbout && !mStepFailed && here >= 0 && here != mStand && feedNav.Nodes()[here].mLine == feedNav.Nodes()[mStand].mLine && !mInHand;
        for (const NavNode& n : onStandFloor ? feedNav.Nodes() : NoneOf<NavNode>())
        {
            // (with nothing on the way: a mine, say, is the way's business)
            const s32 lo = std::min(abe.mX, feedNav.Nodes()[mStand].mX);
            const s32 hi = std::max(abe.mX, feedNav.Nodes()[mStand].mX);
            onStandFloor = onStandFloor && !(n.mLine == feedNav.Nodes()[mStand].mLine && n.mX > lo && n.mX <= hi && (n.mHazard || n.mLow));
        }
        if ((mGo || onStandFloor) && here >= 0 && world.mRocks > 0)
        {
            for (const SlogAt& s : world.mSlogs)
            {
                // (not one behind a shut slam door, which it cannot come through. Bonewerkz' path 2, Annex 6:
                // the Slogs are behind slam door #14000 (2801..2826) until the foot switch; thrown from 2662 at the awake one
                // of 2876, the bone hit the door and lay at 2788, on his side, and he walked in after it to his death)
                if (Domain::SlogCanGetTo(feedNav, world, s, abe.mX, abe.mHalfScale) && !s.mAsleep && std::abs(s.mY - abe.mY) <= 30 && std::abs(s.mX - abe.mX) < 220)
                {
                    bot.Log("a Slog awake at " + std::to_string(s.mX) + " on the way to where the bone is thrown from: thrown from here");
                    mGo.reset();
                    mStand = bot.AbeNode();
                    mLeft = s.mX < abe.mX;
                    // (with the aim from here: the one in hand is from where he was going to. Bonewerkz' path 2: from 2712 with the
                    // aim from 2762 it came down short of the stretch of 2827..2950, and the throw was taken for a failed one)
                    u32 aim = 0;
                    s32 frames = 0;
                    mAtSlog = true;
                    // (not one thrown past a plate for a Slog to run over it: FeeCo's path 9, FootSwitch#12012)
                    if (mPlate <= 1 && Domain::BoneThrow(feedNav, mStand, s.mX - 150, s.mX + 150, s.mY, aim, frames))
                    {
                        mKind = static_cast<ThrowSpot::Kind>((aim & 255) / 2);
                        mLeft = aim % 2 == 1;
                    }
                    break;
                }
            }
        }
        if (onStandFloor && bot.AbeNode() != mStand && abe.Settled())
        {
            mGo.reset();
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            const s32 toX = feedNav.Nodes()[mStand].mX;
            return TaskStep::Do(Prim::MoveTo(std::abs(toX - abe.mX) <= cell ? toX : abe.mX + (toX > abe.mX ? cell : -cell), Gait::eWalk));
        }
        // (a bone in his hand is thrown, whatever else: with the throw key let go and no direction held the game puts it away again
        // (Abe::Motion_104_RockThrowStandingHold). FeeCo's path 4, at the lever of 37,1240: 30 frames of waiting to be at rest with
        // the bone out, then a throw of nothing, and the Slogs were there first.)
        if (!mInHand && (bot.AbeNode() != mStand || !abe.Settled()))
        {
            if (!mGo)
            {
                const s32 stand = mStand;
                mGo = std::make_unique<GoToTask>("to where the bone is thrown from", [stand](s32 n)
                                                 { return n == stand; });
            }
            const TaskStep step = mGo->Next(bot, lastFailed);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mGo.reset();
        }
        // (the last one is out of the count once it is in his hand)
        if (world.mRocks <= 0 && !mInHand)
        {
            return TaskStep::Failed("no bone to throw");
        }
        if (abe.mMove != Move::eIdle && !mInHand)
        {
            // (hung from the cell's edge he is at the cell as far as the way there goes: up)
            return TaskStep::Do(abe.mMove == Move::eCrouch || abe.mMove == Move::eHang ? Prim::Press(Btn::eUp) : Prim::Wait(1));
        }
        if (abe.mFacingLeft != mLeft && !mInHand)
        {
            return TaskStep::Do(Prim::Face(mLeft));
        }
        if (!abe.Settled() && !mInHand)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // From a cover, with Sligs in the background, and the way down to the Slogs from this very cell: the
        // bone is eaten in the time a wait for the Sligs takes, so that wait comes first. The way down is asked
        // when it would go, with the throw's 34 frames before it; then the throw, and down as the bone flies.
        // (FeeCo's path 9: "Throw down your last bone and run to the exit". Thrown first, he watched the Sligs
        // from the ledge while the Sloggie ate it.)
        if (!mInHand && !mAsked)
        {
            const NavGraph& nav = bot.Nav();
            mAsked = true;
            mDown = -1;
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[e.mTo];
                if (mPlate <= 1 && nav.Nodes()[mStand].mZCover && e.mFrom == mStand && to.mX >= px1 && to.mX <= px2 && std::abs(to.mY - py) <= 10 &&
                    (e.mKind == EdgeKind::eFall || (mDown < 0 && (e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eHop))))
                {
                    mDown = e.mTo;
                }
            }
            if (mDown >= 0)
            {
                const s32 down = mDown;
                mLeap = std::make_unique<GoToTask>("down to the Slogs", [down](s32 n)
                                                   { return n == down; });
                mLeap->SetZHold(34);
            }
        }
        if (!mInHand && mLeap && mLeapWaits < 2000)
        {
            const TaskStep ask = mLeap->Next(bot, "");
            if (ask.mKind == TaskStep::Kind::ePrim && ask.mPrim.mKind == Prim::Kind::eWait && ask.mPrim.mBits == 0)
            {
                mLeapWaits++;
                return ask;
            }
            mLeap.reset();
        }
        // (AE, saving them: stood up and still first. The wait for the Sligs of the background (mLeap's ZHold) leaves him
        // crouched in the cover; the bone came to hand as he got up and was never thrown. Bonewerkz' path 2, Annex 6, from
        // 2662,440 after a rewind: the throw "did not come" every 86 frames for 13,700 frames.)
        if (!mInHand && (abe.mMove != Move::eIdle || !abe.Settled()))
        {
            return TaskStep::Do(abe.mMove == Move::eCrouch || abe.mMove == Move::eHang ? Prim::Press(Btn::eUp) : Prim::Wait(1));
        }
        // (it comes to hand over a few frames, and goes when a direction is held as well: as a rock does)
        if (!mInHand)
        {
            mInHand = true;
            mHad = -world.mRocks - 1;
            bot.Log("a bone for the Slogs at " + std::to_string(px1) + ".." + std::to_string(px2) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", " + std::to_string(world.mRocks) + " in hand (aim " + std::to_string(static_cast<s32>(mKind)) + (mLeft ? " left)" : " right)"));
            return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
        }
        mInHand = false;
        mHad = -mHad - 1;
        mFrames = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(mKind, abe.mFacingLeft)));
    }
    // Thrown, and the way down is from here: down at once, at a run and without another look at the Sligs
    if (mDown >= 0 && world.mRocks < mHad)
    {
        if (!mGo)
        {
            const s32 down = mDown;
            mGo = std::make_unique<GoToTask>("down to the Slogs", [down](s32 n)
                                             { return n == down; });
            mGo->SetHurry(true);
        }
        return mGo->Next(bot, lastFailed);
    }
    // Thrown: until it lies among them (the stretch's switch, World::Switch) and has come to rest
    mFrames++;
    bool down = false;
    for (const RockAt& bone : world.mBones)
    {
        // (or nearly: he is a while on his way down to them himself)
        down = down || (bone.mX >= px1 && bone.mX <= px2 && bone.mY >= py - 70 && bone.mY <= py + 14);
    }
    // (thrown at one that came for him: every Slog after him goes for a bone at its height on the screen shown, Slog::FindBone)
    down = down || (mAtSlog && mFrames > 10 && world.BoneShownOn(py, false));
    if (world.mRocks >= mHad && mFrames > 40)
    {
        // (the throw did not come: once more)
        // (AE, saving them: three times at most. Bonewerkz' path 2, Annex 6 after a rewind: from 2662,440 with a Slog
        // awake at 2876 the bone never left his hand, and the task began again every 86 frames for 13,700 frames.)
        if (++mNoThrows >= 3)
        {
            return TaskStep::Failed("the throw does not come");
        }
        mHad = -1;
        return TaskStep::Do(Prim::Wait(1));
    }
    // (thrown past a plate: until a Slog has gone over it. Waited for where he threw from: in FeeCo's path 9
    // that ledge is cover from the Sligs of the background, and the way back down from it is not.)
    if (mPlate > 1 ? world.Switch(mPlate) != 0 : down)
    {
        // (the bone is eaten in the time the Slog takes: the way on, if it is past them, is run)
        if (mPlate <= 1 && mDown < 0 && !bot.Nav().Nodes()[mStand].mZCover && (mDyn || world.mSligs.empty() || (slog && world.SlogsOut(*slog))))
        {
            if (slog || mRun > 0)
            {
                // (with them after him, for as long as the bones he has for it last: he is down among them)
                // (AE, saving them: every bone that lies on their floor is eaten in its turn)
                s32 lying = 1;
                if (slog)
                {
                    lying = 0;
                    for (const RockAt& bone : world.mBones)
                    {
                        lying += bone.mX >= slog->mInputs[2] && bone.mX <= slog->mInputs[3] && bone.mY <= slog->mInputs[4] + 10 && bone.mY >= slog->mInputs[4] - 140 ? 1 : 0;
                    }
                }
                bot.RunFor(slog ? RunFrames(slog->mInputs[0], lying, world.SlogsOut(*slog)) : mRun, true);
            }
        }
        return TaskStep::Done();
    }
    if (mFrames > (mPlate > 1 ? 400 : 120))
    {
        return TaskStep::Failed(mPlate > 1 ? "no Slog went over the plate for the bone" : "the bone did not come down among the Slogs");
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe

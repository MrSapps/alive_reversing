#include <cmath>
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "WallFry.hpp"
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

WallFryTask::~WallFryTask() = default;

TaskStep WallFryTask::Next(Bot& bot, const std::string& lastFailed)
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
        if (!Domain::WallFleeches(nav, world, *lever, &mFry))
        {
            return TaskStep::Failed("no Fleeches for the wall");
        }
        mFound = true;
    }
    if (++mFrames > 3000)
    {
        return TaskStep::Failed("the Fleeches did not all come through the wall");
    }
    const NavNode& stand = nav.Nodes()[mFry.mStand];
    const bool wallRight = mFry.mBeamX1 > stand.mX;
    // (the ones left: a dead one's TLV is deleted, Fleech::~Fleech)
    s32 left = 0;
    for (u32 id : mFry.mFleeches)
    {
        const Entity* f = world.Find(id);
        left += f && !f->mGone && world.mFleechKilled.count(id) == 0 ? 1 : 0;
    }
    // Those about on the floor of the wall, and how fast each comes (by where the nearest was the frame before)
    std::vector<RockAt> now;
    for (const RockAt& f : world.mFleechesAwake)
    {
        if (f.mHalf == stand.mHalf && std::abs(f.mX - (mFry.mBeamX1 + mFry.mBeamX2) / 2) <= 500 && f.mY >= mFry.mWallY - 120 && f.mY <= mFry.mFloorY + 30)
        {
            now.push_back(f);
        }
    }
    const std::vector<RockAt> last = mLast;
    mLast = now;
    const auto speedOf = [&last](const RockAt& f)
    {
        const RockAt* was = nullptr;
        for (const RockAt& l : last)
        {
            if (std::abs(l.mY - f.mY) <= 6 && std::abs(l.mX - f.mX) <= 10 && (!was || std::abs(l.mX - f.mX) < std::abs(was->mX - f.mX)))
            {
                was = &l;
            }
        }
        return was ? f.mX - was->mX : 0;
    };
    if (left == 0 && mPhase < 5)
    {
        bot.Log("the Fleeches are dead (" + std::to_string(mPulls) + " pulls): until the gates their foot switch's clocks open are open");
        mPhase = 5;
        mWaits = 0;
        mGo.reset();
        mUse.reset();
    }
    switch (mPhase)
    {
        case 0:
        {
            if (mFry.mFarLever == 0 || world.Switch(mFry.mFarSwitch, true) != 0)
            {
                mPhase = 1;
                return Next(bot, lastFailed);
            }
            if (!mUse)
            {
                // (its lever is down by the Mudokons' bird portal (Secret 14's of 1339,1240): the way down scares the doves
                // off, but he goes back over the top off its screen at once, and they are there again for the rescue)
                const Entity* farLever = world.Find(mFry.mFarLever);
                bot.LetDovesDownTo(farLever ? Domain::UseNode(nav, *farLever, nullptr) : -1);
                mUse = std::make_unique<UseTask>(mFry.mFarLever, 1);
            }
            // (pulled, and on his feet again: off at once, they are on their way)
            const bool pulled = world.Switch(mFry.mFarSwitch, true) != 0 && abe.Settled();
            const TaskStep step = pulled ? TaskStep::Done() : mUse->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mUse.reset();
            bot.Log("the gate beyond the Fleeches is open: back over the top to Lever#" + std::to_string(mLever) + " at " + std::to_string(stand.mX) + "," + std::to_string(stand.mY));
            mPhase = 1;
            return Next(bot, lastFailed);
        }
        case 1:
        {
            if (!mGo && bot.AbeNode() != mFry.mStand)
            {
                mGo = GoToNode(mFry.mStand);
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
            mPhase = 2;
            mIdle = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 2:
        {
            if (bot.AbeNode() != mFry.mStand)
            {
                mPhase = 1;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (abe.mFacingLeft != mFry.mFaceLeft)
            {
                return TaskStep::Do(Prim::Face(mFry.mFaceLeft));
            }
            // One that will be in a beam's flash when the press sets the switch
            bool coming = false;
            for (const RockAt& f : now)
            {
                if (std::abs(f.mY - mFry.mWallY) > 6 || f.mClimbing)
                {
                    continue;
                }
                const s32 v = speedOf(f);
                const s32 x = f.mX + v * kFlashLead;
                // (towards him, or still)
                const bool toward = wallRight ? v <= 0 : v >= 0;
                coming = coming || (toward && (wallRight ? f.mX > stand.mX : f.mX < stand.mX));
                if (toward && x >= mFry.mBeamX1 - 6 && x <= mFry.mBeamX2 + 4)
                {
                    mPulls++;
                    bot.Log("a Fleech at " + std::to_string(f.mX) + "," + std::to_string(f.mY) + " (" + std::to_string(v) + " a frame) comes into the wall: the lever, pull " + std::to_string(mPulls));
                    return TaskStep::Do(Prim::Press(Btn::eAction));
                }
            }
            // (none on its way for a while: out beyond the wall to be seen, and back)
            mIdle = coming ? 0 : mIdle + 1;
            if (mIdle > 250)
            {
                if (++mLures > 3)
                {
                    return TaskStep::Failed("the last Fleeches do not come through the wall");
                }
                const s32 cell = NavGraph::GridStep(stand.mHalf);
                s32 out = -1;
                for (s32 k = 3; k <= 8 && out < 0; k++)
                {
                    const s32 n = nav.NodeAt(wallRight ? mFry.mBeamX2 + k * cell : mFry.mBeamX1 - k * cell, mFry.mWallY, stand.mHalf, 12);
                    out = n >= 0 && nav.Nodes()[n].mY == mFry.mWallY ? n : -1;
                }
                if (out < 0)
                {
                    return TaskStep::Failed("no place beyond the wall to be seen from");
                }
                bot.Log(std::to_string(left) + " Fleeches left and none coming: out to " + std::to_string(nav.Nodes()[out].mX) + "," + std::to_string(nav.Nodes()[out].mY) + " to be seen");
                mGo = GoToNode(out);
                mPhase = 3;
                mWaits = 0;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        case 3:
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
            mPhase = 4;
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 4:
        {
            // (until one comes up or along after him, or a while)
            bool seen = false;
            for (const RockAt& f : now)
            {
                seen = seen || f.mClimbing || (f.mChasing && std::abs(f.mY - mFry.mWallY) <= 6);
            }
            if (!seen && ++mWaits < 200)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log(seen ? "a Fleech is after him: back to the lever" : "no Fleech came: back to the lever");
            mPhase = 1;
            mIdle = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        default:
        {
            bool open = true;
            for (s32 sw : mFry.mClocked)
            {
                open = open && world.Switch(sw, true) != 0;
            }
            if (!open && ++mWaits < 800)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            for (u32 id : mFry.mFleeches)
            {
                bot.FleechKilled(id);
            }
            return TaskStep::Done();
        }
    }
}

} // namespace BotAe

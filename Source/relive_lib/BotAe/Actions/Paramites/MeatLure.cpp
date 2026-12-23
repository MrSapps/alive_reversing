#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "MeatLure.hpp"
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

MeatLureTask::~MeatLureTask() = default;

TaskStep MeatLureTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* entity = world.Find(mEntity);
    const ParamiteAt* para = nullptr;
    for (const ParamiteAt& p : world.mParamites)
    {
        para = p.mId == mParamite ? &p : para;
    }
    const s32 lockNode = entity ? Domain::UseNode(nav, *entity, nullptr) : -1;
    if (!entity || lockNode < 0)
    {
        return TaskStep::Failed("no such entity");
    }
    if (++mFrames > 1500)
    {
        return TaskStep::Failed("the meat took too long");
    }
    const NavNode& lock = nav.Nodes()[lockNode];
    const s32 cell = NavGraph::GridStep(lock.mHalf);
    switch (mPhase)
    {
        case 0:
        {
            if (!para)
            {
                // (not seen yet: its screen comes in on the way)
                if (!mGo)
                {
                    mGo = GoToNode(lockNode);
                }
            }
            else if (mSpot < 0)
            {
                // From the side he comes from, far enough from it that it is not cornered into striking, and
                // thrown on away from it: the meat has to come down on its floor, on the screen he is on
                mSide = abe.mX >= para->mX ? 1 : -1;
                // (as far from the thing as a throw that stays on the screen lets him be: it backs off as he
                // comes, to the end of its floor by the thing)
                for (s32 k = 14; k >= 5 && mSpot < 0; k--)
                {
                    const s32 x = lock.mX + mSide * k * cell;
                    const s32 n = nav.NodeAt(x, lock.mY, lock.mHalf, 6);
                    if (n < 0 || nav.Nodes()[n].mLine != lock.mLine || nav.Nodes()[n].mLow || nav.Nodes()[n].mHazard)
                    {
                        continue;
                    }
                    for (ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob})
                    {
                    if (mSpot >= 0)
                    {
                        break;
                    }
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, nav.Nodes()[n].mX, lock.mY, lock.mHalf, mSide < 0, kind);
                    for (const ThrowArc::Point& p : flight.mPoints)
                    {
                        if (p.mY >= lock.mY - 12 && (p.mX - nav.Nodes()[n].mX) * mSide > 0)
                        {
                            const s32 land = nav.NodeAt(p.mX, lock.mY, lock.mHalf, 6);
                            if (land >= 0 && nav.Nodes()[land].mLine == lock.mLine && nav.CameraOf(p.mX, lock.mY - 5) == nav.CameraOf(nav.Nodes()[n].mX, lock.mY - 5))
                            {
                                // (Paramite::FindMeat looks for a wall between at the height of its own y above
                                // its feet, which is nowhere: no wall keeps it from seeing the meat)
                                mSpot = n;
                                mKind = kind;
                                bot.Log("meat for the Paramite at " + std::to_string(para->mX) + "," + std::to_string(para->mY) + ": thrown from " + std::to_string(nav.Nodes()[n].mX) + " to about " + std::to_string(p.mX));
                            }
                            bot.Log("meat from " + std::to_string(nav.Nodes()[n].mX) + " kind " + std::to_string(static_cast<s32>(kind)) + " comes down at " + std::to_string(p.mX) + "," + std::to_string(p.mY) + (mSpot >= 0 ? "" : ": no good"));
                            break;
                        }
                    }
                    }
                }
                if (mSpot < 0)
                {
                    return TaskStep::Failed("nowhere to throw the meat from");
                }
                mGo = GoToNode(mSpot);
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
            if (mSpot < 0)
            {
                return para ? TaskStep::Do(Prim::Wait(1)) : TaskStep::Failed("the Paramite is not there");
            }
            mPhase = 1;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 1:
            if (world.mRocks <= 0)
            {
                return TaskStep::Failed("no meat");
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (abe.mFacingLeft != (mSide < 0))
            {
                return TaskStep::Do(Prim::Face(mSide < 0));
            }
            // (it comes to hand over a few frames, and goes when a direction is held as well)
            mPhase = 2;
            return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
        case 2:
            mPhase = 3;
            mFrames = 0;
            return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(mKind, abe.mFacingLeft)));
        case 3:
            // Until it is past him, at the meat
            if (para && (para->mX - abe.mX) * mSide > cell)
            {
                bot.Log("the Paramite is at the meat at " + std::to_string(para->mX) + ": to #" + std::to_string(mEntity));
                mPhase = 4;
                mUse = std::make_unique<UseTask>(mEntity, mWant);
                mUse->FixSide(mSide);
                return TaskStep::Do(Prim::Wait(1));
            }
            if (mFrames > 300)
            {
                return TaskStep::Failed("the Paramite did not go for the meat");
            }
            return TaskStep::Do(Prim::Wait(1));
        case 4:
            return mUse->Next(bot, lastFailed);
    }
    return TaskStep::Failed("lost its place");
}

} // namespace BotAe

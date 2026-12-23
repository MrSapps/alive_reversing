#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "MeatFeed.hpp"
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

MeatFeedTask::~MeatFeedTask() = default;

TaskStep MeatFeedTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (++mFrames > 1500)
    {
        return TaskStep::Failed("the meat took too long");
    }
    switch (mPhase)
    {
        case 0:
        {
            if (mSpot < 0)
            {
                std::vector<s32> path;
                const s32 cur = bot.AbeNode();
                if (cur < 0 || !nav.FindPath(cur, mTarget, bot.EdgeCostFn(), path))
                {
                    return TaskStep::Failed("no way to where the meat is for");
                }
                std::size_t at = path.size();
                for (std::size_t i = 0; i < path.size() && at == path.size(); i++)
                {
                    at = Domain::PackLevel(nav, world, nav.Edges()[path[i]].mTo) ? i : at;
                }
                if (at == path.size())
                {
                    bot.Log("no Paramites' level on the way: no meat thrown");
                    return TaskStep::Done();
                }
                mSpot = nav.Edges()[path[at]].mFrom;
                mOnto = nav.Edges()[path[at]].mTo;
                const NavNode& onto = nav.Nodes()[mOnto];
                // The way he goes on their level: to where the way leaves it
                s32 leave = onto.mX;
                for (std::size_t i = at + 1; i < path.size(); i++)
                {
                    const NavNode& to = nav.Nodes()[nav.Edges()[path[i]].mTo];
                    if (std::abs(to.mY - onto.mY) > 30)
                    {
                        break;
                    }
                    leave = to.mX;
                }
                if (leave == onto.mX)
                {
                    leave = nav.Nodes()[mTarget].mX;
                }
                mDir = leave < onto.mX ? -1 : 1;
                // The throw that puts it down on their level, the furthest from the way
                const NavNode& spot = nav.Nodes()[mSpot];
                const s32 cell = NavGraph::GridStep(spot.mHalf);
                s32 best = 0;
                mMeatSide = -mDir;
                mPastX = onto.mX;
                // (AO: where the way ends a cell or two onto their level, at a door or a well: past where it ends will do,
                // two cells and more. The Paramonian Temple's escape, cam 11: the hop from the ledge comes down in the door
                // at 440, the Paramites are under the ledge, and the walkthrough throws the meat on past the door.)
                const NavNode& end = nav.Nodes()[mTarget];
                if (!bot.IsAe() && std::abs(end.mY - onto.mY) <= 10 && std::abs(end.mX - onto.mX) <= 2 * cell)
                {
                    for (ThrowSpot::Kind kind : {ThrowSpot::eUp, ThrowSpot::eForward, ThrowSpot::eLob})
                    {
                        const ThrowArc::Flight flight = ThrowArc::Throw(nav, spot.mX, spot.mY, spot.mHalf, mDir < 0, kind);
                        for (std::size_t i = 1; i < flight.mPoints.size(); i++)
                        {
                            const ThrowArc::Point& p = flight.mPoints[i];
                            if (p.mY <= flight.mPoints[i - 1].mY)
                            {
                                continue;
                            }
                            const s32 land = nav.NodeAt(p.mX, p.mY, spot.mHalf, 14);
                            if (land < 0)
                            {
                                continue;
                            }
                            const NavNode& on = nav.Nodes()[land];
                            const s32 off = (on.mX - end.mX) * mDir;
                            bot.Log("meat from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY) + " kind " + std::to_string(static_cast<s32>(kind)) + " past the end comes down at " + std::to_string(on.mX) + "," + std::to_string(on.mY));
                            if (std::abs(on.mY - onto.mY) * (spot.mHalf ? 2 : 1) <= 20 && nav.CameraOf(on.mX, on.mY - 5) == nav.CameraOf(onto.mX, onto.mY - 5) && off >= 2 * cell && off > best)
                            {
                                best = off;
                                mKind = kind;
                                mMeatSide = mDir;
                                mPastX = end.mX;
                            }
                            break;
                        }
                    }
                }
                for (ThrowSpot::Kind kind : {ThrowSpot::eUp, ThrowSpot::eLob, ThrowSpot::eForward})
                {
                    // (past the end found: that)
                    if (mMeatSide == mDir)
                    {
                        break;
                    }
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, spot.mX, spot.mY, spot.mHalf, mDir > 0, kind);
                    for (std::size_t i = 1; i < flight.mPoints.size(); i++)
                    {
                        const ThrowArc::Point& p = flight.mPoints[i];
                        if (p.mY <= flight.mPoints[i - 1].mY)
                        {
                            continue;
                        }
                        const s32 land = nav.NodeAt(p.mX, p.mY, spot.mHalf, 14);
                        if (land < 0)
                        {
                            continue;
                        }
                        const NavNode& on = nav.Nodes()[land];
                        const s32 off = (on.mX - onto.mX) * -mDir;
                        bot.Log("meat from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY) + " kind " + std::to_string(static_cast<s32>(kind)) + " comes down at " + std::to_string(on.mX) + "," + std::to_string(on.mY));
                        if (std::abs(on.mY - onto.mY) * (spot.mHalf ? 2 : 1) <= 20 && nav.CameraOf(on.mX, on.mY - 5) == nav.CameraOf(onto.mX, onto.mY - 5) && off >= 2 * cell && off > best)
                        {
                            best = off;
                            mKind = kind;
                        }
                        break;
                    }
                }
                if (best == 0)
                {
                    return TaskStep::Failed("no throw puts the meat on the Paramites' level away from the way");
                }
                mLeft = mMeatSide < 0;
                // (one for each of them on that level, as far as he has them: "throw BOTH pieces of meat")
                mWant = 0;
                for (const ParamiteAt& p : world.mParamites)
                {
                    mWant += !p.mPossessed && !p.Hidden() && p.mHalf == onto.mHalf && std::abs(p.mY - onto.mY) * (onto.mHalf ? 2 : 1) <= 40 && nav.CameraOf(p.mX, p.mY - 5) == nav.CameraOf(onto.mX, onto.mY - 5) ? 1 : 0;
                }
                mWant = std::max(1, std::min(mWant, world.mRocks));
                bot.Log("Paramites team up on the level at " + std::to_string(onto.mX) + "," + std::to_string(onto.mY) + ": meat for them from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY) + ", " + std::to_string(best) + " off the way");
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
            if (abe.mFacingLeft != mLeft)
            {
                return TaskStep::Do(Prim::Face(mLeft));
            }
            mPhase = 2;
            return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
        case 2:
            mPhase = 3;
            mFrames = 0;
            mThrown++;
            return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(mKind, abe.mFacingLeft)));
        default:
        {
            // (the next piece, once the last is well on its way)
            if (mThrown < mWant && world.mRocks > 0 && mFrames >= 25)
            {
                mPhase = 1;
                return TaskStep::Do(Prim::Wait(1));
            }
            // Until every one of them on that level is past where he comes onto it, on the meat's side
            const NavNode& onto = nav.Nodes()[mOnto];
            const s32 cell = NavGraph::GridStep(onto.mHalf);
            s32 seen = 0;
            bool off = true;
            for (const ParamiteAt& p : world.mParamites)
            {
                if (p.mPossessed || p.Hidden() || p.mHalf != onto.mHalf || std::abs(p.mY - onto.mY) * (onto.mHalf ? 2 : 1) > 40 || nav.CameraOf(p.mX, p.mY - 5) != nav.CameraOf(onto.mX, onto.mY - 5))
                {
                    continue;
                }
                seen++;
                off = off && (p.mX - mPastX) * mMeatSide > cell;
            }
            if (seen > 0 && off)
            {
                bot.Log("the Paramites are off after the meat: on");
                return TaskStep::Done();
            }
            if (mFrames > 300)
            {
                return TaskStep::Failed("the Paramites did not go for the meat");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
}

} // namespace BotAe

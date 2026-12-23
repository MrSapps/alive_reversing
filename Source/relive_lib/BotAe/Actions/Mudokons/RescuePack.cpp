#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "Rescue.hpp"
#include "../Scrabs/ScrabWary.hpp"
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

bool RescueTask::ChantPortalGone(const World& world, const NavGraph& nav, const Entity& portal, const AbeState& abe)
{
    // (a Mudokons' portal is no feature of the map's, NavGraph: only Abe's own are. Told as GoToTask::DovesGone tells one.)
    const s32 px = portal.CentreX();
    if (nav.Input().mIsAe || nav.CameraOf(px, portal.mY2 - 5) != nav.CameraOf(abe.mX, abe.mY - 5))
    {
        return false;
    }
    for (const RockAt& at : world.mPortalsOpen)
    {
        if (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120)
        {
            return false;
        }
    }
    for (const RockAt& at : world.mAoPortalsIdle)
    {
        if (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 60)
        {
            return false;
        }
    }
    return true;
}

// (AO) Meat for Paramites that team up on the level of the cell he chants from (by), put down on his own screen on the far side
// from that cell, before he goes: AO Paramite::FindMeat looks for meat on the screen shown wherever the Paramite is, so all
// of them go after it, and he goes the other way past them as they run and eat. The Paramonian Temple's path 2, Secret A:
// "jump to knock some meat to the floor and immediately jump down and do a running roll into the tube returning to the left
// side where you can stand and chant". A step while it is under way; any other kind once it is done (or can't be).
TaskStep RescueTask::PackMeatStep(Bot& bot, s32 by)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32 cur = bot.AbeNode();
    if (mPackPhase == 0)
    {
        if (cur < 0 || !abe.Settled())
        {
            return abe.Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
        const NavNode& here = nav.Nodes()[static_cast<std::size_t>(cur)];
        const NavNode& to = nav.Nodes()[static_cast<std::size_t>(by)];
        const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
        const s32 cell = NavGraph::GridStep(here.mHalf);
        const bool left = to.mX > here.mX;
        s32 best = 0;
        for (ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob})
        {
            const ThrowArc::Flight flight = ThrowArc::Throw(nav, here.mX, here.mY, here.mHalf, left, kind);
            for (std::size_t i = 1; i < flight.mPoints.size(); i++)
            {
                const ThrowArc::Point& p = flight.mPoints[i];
                if (p.mY <= flight.mPoints[i - 1].mY)
                {
                    continue;
                }
                const s32 land = nav.NodeAt(p.mX, p.mY, here.mHalf, 14);
                if (land < 0)
                {
                    continue;
                }
                const NavNode& on = nav.Nodes()[static_cast<std::size_t>(land)];
                // (on his screen, on their level (a Paramite goes for meat on a floor within 100 of its own), away from his way)
                const s32 off = (on.mX - here.mX) * (left ? -1 : 1);
                if (nav.CameraOf(on.mX, on.mY - 5) == cam && std::abs(on.mY - to.mY) * (here.mHalf ? 2 : 1) <= 30 && off >= cell && off > best)
                {
                    best = off;
                    mPackKind = static_cast<s32>(kind);
                }
                break;
            }
        }
        mPackFed = true;
        mPackRescuedAt = world.mRescued;
        if (best == 0)
        {
            bot.Log("no throw from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " puts meat down on his screen away from the way to " + std::to_string(to.mX) + ": none for the Paramites");
            return TaskStep::Done();
        }
        mPackLeft = left;
        mPackPhase = 1;
        mPackFrames = 0;
        bot.Log("Paramites team up on the level he chants from at " + std::to_string(to.mX) + "," + std::to_string(to.mY) + ": meat for them on his screen first, " + std::to_string(best) + " off his way");
    }
    switch (mPackPhase)
    {
        case 1:
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (abe.mFacingLeft != mPackLeft)
            {
                return TaskStep::Do(Prim::Face(mPackLeft));
            }
            mPackPhase = 2;
            return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
        case 2:
            mPackPhase = 3;
            mPackFrames = 0;
            return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(static_cast<ThrowSpot::Kind>(mPackKind), abe.mFacingLeft)));
        default:
        {
            // Until the ones of their level are after it (brain 5), or a while: then on, whatever
            bool after = true;
            s32 seen = 0;
            const NavNode& to = nav.Nodes()[static_cast<std::size_t>(by)];
            for (const ParamiteAt& p : world.mParamites)
            {
                if (p.mPossessed || p.Hidden() || p.mHalf != to.mHalf || std::abs(p.mY - to.mY) * (to.mHalf ? 2 : 1) > 40)
                {
                    continue;
                }
                seen++;
                after = after && p.mBrain == 5;
            }
            if (++mPackFrames > 90 || (seen > 0 && after && mPackFrames > 10))
            {
                bot.Log(std::string(seen > 0 && after ? "the Paramites are after the meat" : "on without the Paramites all after the meat") + ": on to chant from " + std::to_string(to.mX) + "," + std::to_string(to.mY));
                mPackPhase = 0;
                return TaskStep::Done();
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
}

// (AO) The same for Paramites that team up with no meat in hand: the meat sack hanging over their floor (Domain::KnockSack) is knocked down from
// its ledge, a jump straight up under it (GetRocksTask's press), and he stays up there till they are after what fell. The Paramonian Temple's
// path 2, Secret A, the second and third trips: "jump to the ledge, jump to knock some meat". A step while it is under way; any other kind
// once it is done (or can't be).
bool RescueTask::PackAfterTheMeat(const World& world, const NavNode& to)
{
    bool after = true;
    for (const ParamiteAt& p : world.mParamites)
    {
        if (p.mPossessed || p.Hidden() || p.mHalf != to.mHalf || std::abs(p.mY - to.mY) * (to.mHalf ? 2 : 1) > 40)
        {
            continue;
        }
        after = after && p.mBrain == 5;
    }
    return after;
}

// (what he goes by is what he sees of them, all at the meat, for some frames: a few to be sure of what he sees)
bool RescueTask::PackSackLeaves(bool after, s32 frames)
{
    return after && frames > 10;
}

bool RescueTask::SackMealWaits(bool ae, s32 rocks, s32 phase, s32 waited, bool meal)
{
    return !ae && rocks <= 0 && phase == 0 && waited < 500 && meal;
}

bool RescueTask::MudokonStood(bool there, bool packFed, s32 liveX, s32 byX)
{
    return there && (packFed || liveX == byX);
}

TaskStep RescueTask::PackSackStep(Bot& bot, s32 by)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32 cur = bot.AbeNode();
    if (mSackPhase == 0)
    {
        s32 under = -1;
        const Entity* sack = Domain::KnockSack(nav, world, &under, cur, nullptr, true);
        if (!sack || cur < 0)
        {
            mPackFed = true;
            mPackRescuedAt = world.mRescued;
            return TaskStep::Done();
        }
        mPackFed = true;
        mPackRescuedAt = world.mRescued;
        mSackPhase = 1;
        mSackFrames = 0;
        bot.Log("Paramites team up on the level he chants from and he has no meat: the sack at " + std::to_string(sack->CentreX()) + " over them knocked down for them first");
    }
    if (mSackPhase == 1)
    {
        s32 under = -1;
        bool meal = false;
        const Entity* sack = Domain::KnockSack(nav, world, &under, cur, &meal, true);
        if (!sack || cur < 0 || ++mSackFrames > 500)
        {
            mSackPhase = 0;
            return TaskStep::Done();
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (cur != under)
        {
            if (nav.Nodes()[cur].mLine == nav.Nodes()[under].mLine)
            {
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[under].mX, Gait::eWalk));
            }
            mSackPhase = 0;
            return TaskStep::Done();
        }
        // (under it, he waits for their meal to be eaten: what the pack sees to is what it was after, a sound of them eating, m23 in the list)
        if (meal)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mSackPhase = 2;
        mSackFrames = 0;
        return TaskStep::Do(Prim::Press(Btn::eUp, 30));
    }
    // Until the ones of their level are after what fell (brain 5), or a while: then on
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(by)];
    const bool after = PackAfterTheMeat(world, to);
    // (what he goes by is what he sees of them, all at the meat; the 400 frames are only that he does not wait on a pack that was never there)
    if (++mSackFrames > 400 || PackSackLeaves(after, mSackFrames))
    {
        bot.Log(std::string(after ? "the Paramites are after the meat from the sack" : "on without the Paramites all after the meat from the sack") + ": on to chant from " + std::to_string(to.mX) + "," + std::to_string(to.mY));
        mSackPhase = 0;
        return TaskStep::Done();
    }
    return TaskStep::Do(Prim::Wait(1));
}

void RescueTask::NoteFarTell(const std::set<s32>& farTell)
{
    // (told from below even when he already stands on a cell of the set: the remote hello is then the first step)
    mUnderFar = mUnderFar || !farTell.empty();
}

void RescueTask::SwapMud(u32 id)
{
    mMud = id;
    // (the follower state of the one sent off goes with it: the next is walked to and said hello to, not waited for as one behind him)
    mWasFollowing = false;
    mOffWaits = 0;
    mUnderFar = false;
    mUnderGo.reset();
}

std::set<s32> RescueTask::AoFarTellCells(const NavGraph& nav, s32 mudNode, bool half, s32 portalX, const World* world)
{
    std::set<s32> cells;
    if (nav.Input().mIsAe || mudNode < 0)
    {
        return cells;
    }
    const NavNode& m = nav.Nodes()[static_cast<std::size_t>(mudNode)];
    const s32 cam = nav.CameraOf(m.mX, m.mY - 5);
    const std::vector<bool> reach = Domain::AoMudReach(nav, mudNode);
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        if (n.mHalf == half && n.mLine != m.mLine && reach[i] && !n.mLow && !n.mHazard && !n.mRide && nav.CameraOf(n.mX, n.mY - 5) == cam && std::abs(n.mX - m.mX) <= 150 &&
            Domain::AoFarOnto(nav, static_cast<s32>(i), mudNode))
        {
            cells.insert(static_cast<s32>(i));
        }
    }
    // (preferring the cells on the side of the Mudokon its way to the portal leaves by, at least a cell off its x, and not under a
    // bird portal's run-up: the Stock Yards' path 2, #9006 at 4636,675 told from 4686..4711 on the 796 floor, not from 4588 where
    // the exit portal is shut, nor west of it toward Mine#8005. Each only where other cells are left.)
    const auto narrow = [&cells](const std::function<bool(s32)>& keep)
    {
        std::set<s32> kept;
        for (const s32 c : cells)
        {
            if (keep(c))
            {
                kept.insert(c);
            }
        }
        if (!kept.empty())
        {
            cells = kept;
        }
    };
    if (portalX != kNoX)
    {
        const s32 side = portalX < m.mX ? -1 : 1;
        narrow([&](s32 c)
               { return (nav.Nodes()[static_cast<std::size_t>(c)].mX - m.mX) * side >= 24; });
    }
    // (not past a live mine of the floor between its x and the cell: it is walked to there, and Mine#8005 at 4562 lies west of #9006's
    // 4636 on the 796 floor's way)
    if (world)
    {
        narrow([&](s32 c)
               {
                   const NavNode& n = nav.Nodes()[static_cast<std::size_t>(c)];
                   for (const Entity& e : world->mEntities)
                   {
                       const s32 ex = e.CentreX();
                       if ((e.mKind == EntityKind::eMine || e.mKind == EntityKind::eUxb) && !e.mGone && e.mHalf == n.mHalf && std::abs(e.mY2 - n.mY) <= 15 &&
                           ex >= std::min(m.mX, n.mX) && ex <= std::max(m.mX, n.mX))
                       {
                           return false;
                       }
                   }
                   return true;
               });
    }
    narrow([&](s32 c)
           {
               const NavNode& n = nav.Nodes()[static_cast<std::size_t>(c)];
               for (const NavNode& p : nav.Nodes())
               {
                   if (p.mLine != n.mLine || std::abs(p.mX - n.mX) > 125)
                   {
                       continue;
                   }
                   for (s32 k = 0; k < p.mEdgeCount; k++)
                   {
                       if (nav.Edges()[static_cast<std::size_t>(p.mFirstEdge + k)].mKind == EdgeKind::ePortal)
                       {
                           return false;
                       }
                   }
               }
               return true;
           });
    return cells;
}

s32 RescueTask::HangTripFoot(const NavGraph& nav, s32 from, s32 cam, const NavGraph::EdgeCost& cost, s32* footCost)
{
    if (nav.Input().mIsAe || from < 0 || from >= static_cast<s32>(nav.Nodes().size()))
    {
        return -1;
    }
    const auto camOf = [&nav](s32 n)
    {
        const NavNode& at = nav.Nodes()[static_cast<std::size_t>(n)];
        return nav.CameraOf(at.mX, at.mY - 5);
    };
    if (camOf(from) != cam)
    {
        return -1;
    }
    // (the feet of the hoists up off the screen, on it)
    std::set<s32> feet;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mKind == EdgeKind::eHoistUp && camOf(e.mFrom) == cam && camOf(e.mTo) != cam)
        {
            feet.insert(e.mFrom);
        }
    }
    if (feet.empty())
    {
        return -1;
    }
    // (there by a way that stays on the screen)
    std::vector<s32> way;
    s32 there = 0;
    const bool found = nav.FindPath(from, [&feet](s32 n) { return feet.count(n) > 0; },
                                    [&nav, &camOf, &cost, cam](const NavEdge& e) { return camOf(e.mTo) != cam ? -1 : cost(e); }, way, &there);
    if (!found)
    {
        return -1;
    }
    // (and nearer than the nearest cell off the screen by any way: that way is the one, as before)
    std::vector<s32> off;
    s32 offCost = 0;
    if (nav.FindPath(from, [&camOf, cam](s32 n) { return camOf(n) != cam; }, cost, off, &offCost) && offCost <= there)
    {
        return -1;
    }
    if (footCost)
    {
        *footCost = there;
    }
    return way.empty() ? from : nav.Edges()[static_cast<std::size_t>(way.back())].mTo;
}

bool RescueTask::StartHangTrip(Bot& bot, s32 cam, bool sayWait)
{
    const s32 foot = mHangTrips < 2 ? HangTripFoot(bot.Nav(), bot.AbeNode(), cam, bot.EdgeCostFn()) : -1;
    if (foot < 0)
    {
        return false;
    }
    mHangTrips++;
    mHangStage = 1;
    mHangFoot = foot;
    mHangCam = cam;
    mHangFrames = sayWait ? -1 : 0;
    mGo = GoToNode(foot);
    // (by a way that stays on the screen)
    const NavGraph* g = &bot.Nav();
    mGo->SetRefuse([g, cam](s32 n) { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
    const NavNode& at = bot.Nav().Nodes()[static_cast<std::size_t>(foot)];
    bot.Log("off the portal's screen and back by the hoist up at " + std::to_string(at.mX) + "," + std::to_string(at.mY) + ", let go of as the screen changes");
    return true;
}

// true: out is what to do now; false: the trip is over (or given up), on with the rest
bool RescueTask::ChantFromWhereBack(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 from, s32 chantFrom, s32 portalX1, s32 portalY2, bool half)
{
    const auto scares = [&nav, portalX1, portalY2, half](s32 n)
    {
        const NavNode& at = nav.Nodes()[static_cast<std::size_t>(n)];
        return at.mHalf == half && Domain::AoDovesScared(at.mX, at.mY, portalX1, portalY2, half);
    };
    if (from < 0 || chantFrom < 0 || from == chantFrom || scares(from) || scares(chantFrom))
    {
        return false;
    }
    std::vector<s32> way;
    // (none at all: on as before, to fail there)
    if (!nav.FindPath(from, chantFrom, cost, way))
    {
        return false;
    }
    // (the way he goes, the cheapest: GoToTask takes no other)
    for (const s32 k : way)
    {
        if (scares(nav.Edges()[static_cast<std::size_t>(k)].mTo))
        {
            return true;
        }
    }
    return false;
}

bool RescueTask::HangTripStep(Bot& bot, const std::string& lastFailed, TaskStep& out)
{
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const s32 abeCam = nav.CameraOf(abe.mX, abe.mY - 5);
    const auto giveUp = [&](const std::string& why)
    {
        bot.Log("(the hoist off the portal's screen: " + why + ")");
        mHangStage = 0;
        mGo.reset();
        return false;
    };
    if (mHangStage == 1)
    {
        // (the one led told to wait first: it would come up after him)
        if (mHangFrames < 0)
        {
            mHangFrames = 0;
            out = TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            return true;
        }
        if (!RunGo(mGo, bot, lastFailed, out))
        {
            return true;
        }
        if (out.mKind == TaskStep::Kind::eFailed)
        {
            return giveUp("no way to its foot: " + out.mWhy);
        }
        if (!abe.Settled())
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (bot.AbeNode() != mHangFoot)
        {
            return giveUp("not at its foot");
        }
        mHangStage = 2;
        mHangFrames = 0;
    }
    if (mHangStage == 2)
    {
        // up, till the screen changes: then let go (down held)
        if (abeCam != mHangCam)
        {
            mHangStage = 3;
            mHangFrames = 0;
            out = TaskStep::Do(Prim::Wait(1, Btn::eDown));
            return true;
        }
        if (++mHangFrames > 90)
        {
            return giveUp("the screen never changed");
        }
        // (up held while he stands, from a crouch too; once he is off, nothing)
        out = TaskStep::Do(abe.Settled() && abe.mOnGround && abe.mMove != Move::eHang ? Prim::Wait(1, Btn::eUp) : Prim::Wait(1));
        return true;
    }
    if (mHangStage == 3)
    {
        if (abeCam == mHangCam && abe.Settled() && abe.mOnGround)
        {
            bot.Log("back on the portal's screen at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
            mHangStage = 0;
            return false;
        }
        if (++mHangFrames > 150)
        {
            return giveUp("not back down");
        }
        // (down held till he is on his way back down onto the screen; hung from the ledge, down lets go)
        out = TaskStep::Do(abeCam != mHangCam || abe.mMove == Move::eHang ? Prim::Wait(1, Btn::eDown) : Prim::Wait(1));
        return true;
    }
    mHangStage = 0;
    return false;
}

bool RescueTask::PocketStep(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& out)
{
    const NavGraph& g = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const s32 mudNode = g.NodeAt(mud.mLiveX, mud.mLiveY, mud.mHalf, 20);
    const s32 pnode = Domain::UseNode(g, portal, nullptr);
    const s32 edge = mudNode >= 0 && pnode >= 0 ? Domain::AoScreenDropEdge(g, mudNode, pnode, &world) : -1;
    const s32 toX = edge >= 0 ? g.Nodes()[g.Edges()[edge].mFrom].mX : portal.CentreX();
    s32 abeCell = -1;
    s32 mudCell = -1;
    const SweepAt* far = nullptr;
    if (mPocketStage == 0)
    {
        // (before it is led: once it follows him, the lead is under way)
        if (mud.mFollowing || !PocketBeforeSaw(g, world.mSweeps, mud.mLiveX, toX, mud.mLiveY, mud.mHalf, abeCell, mudCell, &far, &mPocketPast))
        {
            return false;
        }
        mPocketAbe = abeCell;
        mPocketMud = mudCell;
        mPocketStage = 1;
        mPocketWaits = 0;
        bot.Log("a saw of switch " + std::to_string(far->mFlipSwitch) + " over Mudokon#" + std::to_string(mMud) + "'s way at " + std::to_string(far->mX1) + ".." + std::to_string(far->mX2) +
                " never rests, behind one that does only as it is: led to " + std::to_string(g.Nodes()[mudCell].mX) + " first, from " + std::to_string(g.Nodes()[abeCell].mX) + ", and told to wait there");
        mPocketGo = GoToNode(abeCell);
    }
    // (turned: on past the far saw as it rests now, ahead of the Mudokon, to the cell it is called off its floor's end from (as
    // the drop below has it, AoScreenDropCallCell), else the first cell past the saw; and "follow me" from there timed so that
    // it walks under the saw as that rests. Told from beside the saw's far side, it walked after him to a cell back, under it.)
    if (mPocketStage == 6)
    {
        s32 target = mPocketPast;
        if (edge >= 0 && bot.AbeNode() >= 0)
        {
            const s32 from = bot.AbeNode();
            const NavGraph::EdgeCost all = bot.EdgeCostFn();
            const s32 call = Domain::AoScreenDropCallCell(g, g.Edges()[edge], [&g, from, &all](s32 n)
                                                          {
                                                              std::vector<s32> way;
                                                              return n == from || (g.FindPath(from, n, all, way) && Domain::NearWay(g, way));
                                                          });
            target = call >= 0 && call != g.Edges()[edge].mFrom ? call : target;
        }
        if (target < 0)
        {
            mPocketStage = 11;
            return false;
        }
        mPocketTarget = target;
        mPocketGo = GoToNode(target);
        mPocketStage = 7;
    }
    if (mPocketStage == 7)
    {
        TaskStep step;
        if (!RunGo(mPocketGo, bot, lastFailed, step))
        {
            out = step;
            return true;
        }
        if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != mPocketTarget)
        {
            mPocketStage = 11;
            bot.Log("(past the saw ahead of Mudokon#" + std::to_string(mMud) + ": " + (step.mKind == TaskStep::Kind::eFailed ? step.mWhy : std::string("not at the cell")) + ")");
            return false;
        }
        mPocketStage = 8;
    }
    if (mPocketStage >= 8 && mPocketStage <= 10 && !abe.Settled())
    {
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (mPocketStage == 8)
    {
        mPocketStage = 9;
        mPocketWaits = -60;
        bot.Log("hello to Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud.mLiveX) + " from past the saw at " + std::to_string(abe.mX));
        out = TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
        return true;
    }
    if (mPocketStage == 9)
    {
        // (where it stops: the end of its floor, or a cell back from him)
        const s32 stopX = edge >= 0 ? toX : abe.mX + (mud.mLiveX > abe.mX ? 1 : -1) * NavGraph::GridStep(mud.mHalf);
        const bool swept = FollowerSweptSetOff(world.mSweeps, mud.mLiveX, stopX, mud.mLiveY, mud.mHalf, kFarSetOff - 4, kFarSetOff + 6);
        if (++mPocketWaits < 0 || (swept && mPocketWaits < 600))
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mPocketStage = 11;
        bot.Log("follow me to Mudokon#" + std::to_string(mMud) + " from past the saw" + (swept ? ", the saw's rest not found" : ", timed past the saw"));
        out = TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        return true;
    }
    if (mPocketStage >= 5)
    {
        return false;
    }
    const s32 mudX = g.Nodes()[mPocketMud].mX;
    if (mPocketStage == 1)
    {
        TaskStep step;
        if (!RunGo(mPocketGo, bot, lastFailed, step))
        {
            out = step;
            return true;
        }
        if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != mPocketAbe)
        {
            bot.Log("(the cell to lead Mudokon#" + std::to_string(mMud) + " past the saw from: " + (step.mKind == TaskStep::Kind::eFailed ? step.mWhy : std::string("not got to")) + ")");
            mPocketStage = -1;
            return false;
        }
        mPocketStage = 2;
    }
    if (!abe.Settled())
    {
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (mPocketStage == 2)
    {
        // (a hello first, whatever it is doing: its answer is over some 30 frames on)
        mPocketStage = 3;
        mPocketWaits = -60;
        bot.Log("hello to Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud.mLiveX) + " from " + std::to_string(abe.mX));
        out = TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
        return true;
    }
    if (mPocketStage == 3)
    {
        // ("follow me" timed so that it walks under the near saw as that rests. Said from more than two cells off, it sets off some
        // 42 frames after the press (its "OK" first): measured at 1489 with #15005 at 1614, RuptureFarms' path 15)
        const bool swept = FollowerSweptSetOff(world.mSweeps, mud.mLiveX, mudX, mud.mLiveY, mud.mHalf, kFarSetOff - 4, kFarSetOff + 6);
        if (++mPocketWaits < 0 || (swept && mPocketWaits < 600))
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mPocketStage = 4;
        mPocketWaits = 0;
        bot.Log("follow me to Mudokon#" + std::to_string(mMud) + (swept ? ", the saw's rest not found" : ", timed past the saw"));
        out = TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        return true;
    }
    if (mPocketStage == 4)
    {
        // (until it stands at its cell, then "wait")
        const bool there = std::abs(mud.mLiveX - mudX) <= 12 && mud.mLiveX == mPocketLastX;
        mPocketLastX = mud.mLiveX;
        if (!there && ++mPocketWaits < 240)
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mPocketStage = 5;
        if (!there)
        {
            bot.Log("(Mudokon#" + std::to_string(mMud) + " did not come to " + std::to_string(mudX) + ": at " + std::to_string(mud.mLiveX) + ")");
            return false;
        }
        const SweepAt* gapless = GaplessSaw(world.mSweeps, mud.mLiveX, toX, mud.mLiveY, mud.mHalf);
        if (gapless && SawFlipLever(bot, *gapless))
        {
            // (SawFlipLever says "wait" to it first)
            mPocketStage = 6;
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        bot.Log("(no lever to turn the saw's switch from where Mudokon#" + std::to_string(mMud) + " waits)");
    }
    return false;
}

// AO: the cell of a Mudokon's screen to tell it from over a Scrab's floor: standing on plain floor (no low or hazard cell) of the Mudokon's scale,
// not below it, out of any Scrab's reach and a stint to it wanted, the nearest to the Mudokon's x. The Scrabanian Temple's path 8, the ledge of 1564.
s32 RescueTask::SafeLedge(const Bot& bot, bool half, s32 cam, s32 underX, s32 liveY)
{
    const NavGraph& ng = bot.Nav();
    s32 safe = -1;
    for (std::size_t i = 0; i < ng.Nodes().size(); i++)
    {
        const NavNode& at = ng.Nodes()[i];
        if (at.mHalf == half && !at.mLow && !at.mHazard && ng.CameraOf(at.mX, at.mY - 5) == cam && at.mY < liveY + 20 &&
            !Domain::ScrabReaches(ng, bot.GetWorld(), at.mX, at.mY, at.mHalf, false) && (safe < 0 || std::abs(at.mX - underX) < std::abs(ng.Nodes()[static_cast<std::size_t>(safe)].mX - underX)) &&
            ScrabWaryTask::Wanted(bot, static_cast<s32>(i), 0))
        {
            safe = static_cast<s32>(i);
        }
    }
    return safe;
}

} // namespace BotAe

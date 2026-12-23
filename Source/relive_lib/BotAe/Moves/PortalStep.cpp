#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"
#include "../../MapWrapper.hpp"

namespace BotAe {

std::function<bool(s32 node)> GoToTask::PortalLandingGoal(const NavGraph& nav, s32 edge, s32 next, std::function<bool(s32 node)> goal, bool watched)
{
    if (edge < 0 || edge >= static_cast<s32>(nav.Edges().size()) || nav.Edges()[edge].mKind != EdgeKind::ePortal)
    {
        return goal;
    }
    const NavNode& land = nav.Nodes()[nav.Edges()[edge].mTo];
    std::vector<char> ok(nav.Nodes().size(), 0);
    if (watched && land.mLine >= 0)
    {
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            ok[n] = c.mLine == land.mLine && c.mHalf == land.mHalf && std::abs(c.mX - land.mX) <= 3 * NavGraph::GridStep(land.mHalf);
        }
    }
    else
    {
        if (next < 0 || next >= static_cast<s32>(nav.Edges().size()))
        {
            return goal;
        }
        const NavEdge& on = nav.Edges()[next];
        if (on.mKind == EdgeKind::eWalk || land.mLine < 0 || nav.Nodes()[on.mFrom].mLine != land.mLine || nav.Nodes()[on.mFrom].mHalf != land.mHalf)
        {
            return goal;
        }
        ok[on.mFrom] = 1;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            for (s32 k = 0; c.mLine == land.mLine && c.mHalf == land.mHalf && k < c.mEdgeCount; k++)
            {
                const NavEdge& w = nav.Edges()[c.mFirstEdge + k];
                ok[n] = ok[n] || (w.mTo == on.mTo && w.mKind != EdgeKind::eWalk);
            }
        }
    }
    return [goal, ok](s32 n)
    {
        return (n >= 0 && n < static_cast<s32>(ok.size()) && ok[n]) || (goal && goal(n));
    };
}

TaskStep GoToTask::TeleRunOffStep(Bot& bot, const std::string& lastFailed)
{
    const TaskStep step = mTeleRunOff->Next(bot, lastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        bot.Log("the run off the floor: " + step.mWhy);
    }
    mTeleRunOff.reset();
    bot.TeleRun(0, 0, bot.TeleLandX(), bot.TeleLandY());
    if (mTeleRunOffAtGoal)
    {
        mTeleRunOffAtGoal = false;
        return TaskStep::Done();
    }
    mSteps--;
    return TaskStep::Do(Prim::Wait(1));
}

bool GoToTask::ChantScaresPortal(const NavFeature& portal, s32 x, s32 y)
{
    const s32 cell = NavGraph::GridStep(portal.mHalf);
    return std::abs((portal.mX1 + portal.mX2) / 2 - x) < 3 * cell + cell / 2 && std::abs(portal.mY2 - y) < 30;
}

// AO: where a running jump into his own open bird portal is taken from: 60 before its near edge, from where he stands up to 50 past it and within
// eight cells short of it, and only if the portal is within the game's three cells (Abe::CheckForPortalAndRunJump) of where the jump is accepted
bool GoToTask::PortalJump(const World& world, const NavGraph& nav, const NavEdge& portalEdge, s32 abeX, bool left, bool half, s32* takeoff)
{
    if (portalEdge.mKind != EdgeKind::ePortal || portalEdge.mFeature < 0)
    {
        return false;
    }
    const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(portalEdge.mFeature)];
    const s32 dir = left ? -1 : 1;
    const s32 at = left ? portal.mX2 + 60 : portal.mX1 - 60;
    const s32 acceptAt = std::max(abeX * dir, at * dir) * dir;
    if ((at - abeX) * dir >= -50 && (at - abeX) * dir <= 8 * NavGraph::GridStep(half) && OpenPortalWithin(world, nav, acceptAt, nav.Nodes()[portalEdge.mFrom].mY, left, half, 3))
    {
        *takeoff = at;
        return true;
    }
    return false;
}

bool GoToTask::JumpIntoOpenPortal(const World& world, const NavGraph& nav, s32 takeoff, s32 y, bool left, bool half)
{
    const s32 cell = NavGraph::GridStep(half);
    const s32 dir = left ? -1 : 1;
    for (const NavFeature& portal : nav.Input().mFeatures)
    {
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        if (portal.mKind != FeatureKind::ePortal || portal.mHalf != half || std::abs(portal.mY2 - y) > 30 || (px - takeoff) * dir < 0 || (px - takeoff) * dir > 4 * cell)
        {
            continue;
        }
        for (const RockAt& at : world.mPortalsOpen)
        {
            if (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120)
            {
                return true;
            }
        }
    }
    return false;
}

// AO: a running jump asked for at x is taken into an open portal of his own that is within three cells ahead of him at that moment
// (Abe::CheckForPortalAndRunJump, BaseAliveGameObject::VIntoBirdPortal(3): the portal's x less his, no more than three cells, within ten of its
// floor), and Motion_33_RunJumpMid then flies him into it without a look at any hoist on the way: the Scrabanian Temple's path 8, the
// ledge at 1553..1577 and his portal at 1603.
bool GoToTask::OpenPortalWithin(const World& world, const NavGraph& nav, s32 x, s32 y, bool left, bool half, s32 cells)
{
    const s32 reach = cells * NavGraph::GridStep(half);
    const s32 dir = left ? -1 : 1;
    for (const NavFeature& portal : nav.Input().mFeatures)
    {
        if (portal.mKind != FeatureKind::ePortal || portal.mHalf != half || std::abs(portal.mY2 - y) > 30)
        {
            continue;
        }
        for (const RockAt& at : world.mPortalsOpen)
        {
            if (std::abs(at.mX - (portal.mX1 + portal.mX2) / 2) <= 40 && std::abs(at.mY - portal.mY2) <= 120 && (at.mX - x) * dir >= 0 && (at.mX - x) * dir <= reach)
            {
                return true;
            }
        }
    }
    return false;
}

bool GoToTask::RunPastWell(const NavGraph& nav, const NavNode& from, const NavNode& to)
{
    if (from.mHalf || to.mY - from.mY >= kDeadlyFall)
    {
        return false;
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 wx = (f.mX1 + f.mX2) / 2;
        if ((f.mKind == FeatureKind::eWellLocal || f.mKind == FeatureKind::eWellExpress) && f.mHalf == to.mHalf && std::abs(f.mY2 - to.mY) <= 30 && wx > std::min(from.mX, to.mX) && wx < std::max(from.mX, to.mX))
        {
            return true;
        }
    }
    return false;
}

// (AO: Task.hpp)
s32 GoToTask::PortalHopX(const NavGraph& nav, s32 px, s32 side, s32 y, bool half)
{
    const s32 cell = NavGraph::GridStep(half);
    const s32 n = nav.NodeAt(px + side * 2 * cell, y, half, 12);
    return n >= 0 && std::abs(nav.Nodes()[n].mX - (px + side * 2 * cell)) <= cell / 2 ? nav.Nodes()[n].mX : -1;
}

TaskStep GoToTask::PortalStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    // Chanted open from at least three cells off (nearer, its doves are scared away and it is gone until
    // the screen is come back to), then hopped into from two cells off: it takes the hop itself
    const NavFeature& portal = nav.Input().mFeatures[first.mFeature];
    const s32 px = (portal.mX1 + portal.mX2) / 2;
    const s32 cell = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
    const s32 side = portal.mDir == 0 ? -1 : 1;
    bool open = false;
    for (const RockAt& at : bot.GetWorld().mPortalsOpen)
    {
        open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
    }
    if (!open)
    {
        // (a little over three cells will do: a portal whose middle is between two cells has him 87 off
        // in the cell he is sent to, and with half a cell more asked he was sent there again from the cell
        // the way to the portal begins in, to and fro for good. The Mudomo trial's last room in the run
        // from the Mines.)
        if (std::abs(abe.mX - px) < 3 * cell + cell / 5)
        {
            // (sent off to chant over and over: the way brings him back nearer each time. Given up on, as above.)
            if (++mPortalOffs > 8 && bot.IsAe() && bot.SavesMudokons())
            {
                return TaskStep::Failed("to and fro before the bird portal, never chanted open");
            }
            mSteps--;
            return TaskStep::Do(Prim::MoveTo(px + side * 4 * cell, Gait::eWalk));
        }
        if (abe.mFacingLeft != first.mLeft)
        {
            return TaskStep::Do(Prim::Face(first.mLeft));
        }
        if (!bot.IsAe() && bot.SavesMudokons() && DovesGone(bot.GetWorld(), nav, portal, abe))
        {
            TaskStep off;
            if (DovesOffStep(bot, portal, off))
            {
                return off;
            }
            return TaskStep::Failed("the bird portal's doves are gone: its screen has to be come back to");
        }
        if (++mPortalChants > 40)
        {
            return TaskStep::Failed("the bird portal did not open", FailWhy::ePortalShut);
        }
        mSteps--;
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    // (sent there twice and here again, in a cell the way into it begins in: the cell two off has no such
    // way just now. From here then. Necrum's path 3 in the run from the Mines: to and fro between 2387 and
    // 2412 before the open portal at 2462 for seventy thousand frames.)
    // (AO: no cell two off, a hole there: hopped into from three off, where the way into it begins (NavGraph), the hop going over
    // the hole. PortalHopX.)
    const s32 hopX = bot.IsAe() ? px + side * 2 * cell : PortalHopX(nav, px, side, abe.mY, nav.Nodes()[cur].mHalf);
    // (AO, hurried (a Scrab or a pack awake on his floor after him): the way to the open portal is one move, the running jump from where he
    // is, a few cells short of it and as he runs, not a walk to a cell, a stop and a hop. The game takes a running jump into his own open
    // portal within three cells ahead (Abe::CheckForPortalAndRunJump), see PortalJump. The Scrabanian Temple's path 6, down onto the floor of
    // 797 and 75 px to the portal of 365 with the Scrab turning at 515.)
    if (!bot.IsAe() && mHurry && abe.mOnGround)
    {
        s32 takeoff = 0;
        if ((abe.Settled() || abe.mMove == Move::eRun) && PortalJump(bot.GetWorld(), nav, first, abe.mX, first.mLeft, abe.mHalfScale, &takeoff))
        {
            if (mRunIntoJumpTold != -1000 - path[0])
            {
                mRunIntoJumpTold = -1000 - path[0];
                bot.Log("hurried: a running jump into his open bird portal at " + std::to_string(px) + " from " + std::to_string(takeoff) + ", no stop");
            }
            mLastEdge = path[0];
            return TaskStep::Do(Prim::RunJump(takeoff, first.mLeft));
        }
        // (not within three cells of it yet: the run-up and the jump as one, at the first place from which the game takes the jump (up to 50 past its take-off))
        const s32 dirx = first.mLeft ? -1 : 1;
        const s32 from = first.mLeft ? portal.mX2 + 60 : portal.mX1 - 60;
        for (s32 k = 0; k <= 50 && (from - abe.mX) * dirx > 4; k += 5)
        {
            if (PortalJump(bot.GetWorld(), nav, first, from + dirx * k, first.mLeft, abe.mHalfScale, &takeoff))
            {
                if (mRunIntoJumpTold != -1000 - path[0])
                {
                    mRunIntoJumpTold = -1000 - path[0];
                    bot.Log("hurried: on at a run into a running jump into his open bird portal at " + std::to_string(px) + " from " + std::to_string(from + dirx * k) + ", no stop");
                }
                mLastEdge = path[0];
                return TaskStep::Do(Prim::RunJump(from + dirx * k, first.mLeft));
        }
    }
    }
    // (AO, saving them: with a pack of Paramites up and about on his floor, the way to the open portal's hop is a run into the running
    // jump from where he is, not a walk and a stop: the pack's meat is eaten in 220 frames from its first bite and each frame is
    // one they have. The Paramonian Temple's path 2: "run and jump into the portal" from 7683, the take-off 61 px from it.)
    if (!bot.IsAe() && bot.SavesMudokons() && hopX >= 0 && abe.mOnGround && abe.Settled() && std::abs(abe.mX - hopX) >= 2 * cell && (abe.mX - hopX) * side > 0 &&
        bot.AbeNode() >= 0 && Domain::PackAwakeNear(nav, bot.GetWorld(), bot.AbeNode()))
    {
        if (mRunIntoJumpTold != -1000 - path[0])
        {
            mRunIntoJumpTold = -1000 - path[0];
            bot.Log("a pack is up on his floor: a run into the running jump at " + std::to_string(hopX) + " into the open bird portal at " + std::to_string(px));
        }
        mLastEdge = path[0];
        return TaskStep::Do(Prim::RunJump(hopX, first.mLeft));
    }
    const bool overHole = hopX < 0 && std::abs(abe.mX - px) <= 3 * cell + cell / 5;
    if (!overHole && std::abs(abe.mX - px) > 2 * cell + cell / 2 && (mPortalBacks < 2 || std::abs(abe.mX - px) > 3 * cell + cell / 2))
    {
        // (sent nearer over and over: the way takes him off again each time (it goes into the portal from a cell
        // further off). Given up on, to be planned again, not to and fro for good. Mudanchee vault's path 8 after a
        // rewind: between 187 and 237 before the portal of 287,980.)
        if (++mPortalBacks > 8 && bot.IsAe() && bot.SavesMudokons())
        {
            return TaskStep::Failed("to and fro before the open bird portal");
        }
        mSteps--;
        return TaskStep::Do(Prim::MoveTo(hopX >= 0 ? hopX : px + side * 3 * cell, Gait::eWalk));
    }
    if (abe.mFacingLeft != first.mLeft)
    {
        return TaskStep::Do(Prim::Face(first.mLeft));
    }
    if (!abe.Settled())
    {
        mSteps--;
        return TaskStep::Do(Prim::Wait(4));
    }
    mPortalChants = 0;
    mLastEdge = path[0];
    return TaskStep::Do(Prim::Press(Btn::eHop));
}

s32 GoToTask::TeleBehind(const Bot& bot, const NavGraph& nav, s32 cur, const std::vector<s32>& path, std::string& why)
{
    if (path.empty() || nav.Edges()[path[0]].mKind != EdgeKind::eTeleport)
    {
        return -1;
    }
    const World& world = bot.GetWorld();
    NoteSligTurns(bot);
    const NavNode& here = nav.Nodes()[cur];
    const NavNode& land = nav.Nodes()[nav.Edges()[path[0]].mTo];
    const s32 cell = NavGraph::GridStep(land.mHalf);
    const s32 camW = nav.Input().mCamW;
    const s32 camLo = (land.mX / camW) * camW;
    const s32 camHi = camLo + camW - 1;
    mTeleOff = false;
    // (what is known of the Sligs where he lands: none seen there, no wait for them comes right)
    bool landSeen = false;
    for (const SligAt& slig : world.mSligs)
    {
        landSeen = landSeen || (slig.mSeen && !slig.mAsleep && slig.mHalf == land.mHalf && std::abs(slig.mY - land.mY) <= (land.mHalf ? 35 : 45) && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(land.mX, land.mY - 5));
    }
    // A Slig of the floor he waits on that faces him on his screen: no time to wait for the one where he goes
    bool urgent = false;
    bool goNow = false;
    std::string nowWhy;
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || !slig.mSeen || slig.mHalf != here.mHalf || std::abs(slig.mY - here.mY) > (here.mHalf ? 35 : 45) ||
            nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(here.mX, here.mY - 5))
        {
            continue;
        }
        if (slig.mFacingLeft == (slig.mX > here.mX))
        {
            // (it waits before it shoots: until then the way where he goes may come right. Secret 22's raised platform of
            // 615..667,400, the Slig of the floor of 430 under it turned to him as the one where he went faced his landing.)
            const s32 frame = static_cast<s32>(bot.Abe().mFrame);
            if (mUrgentSince < 0)
            {
                mUrgentSince = frame;
            }
            // (one of a floor a step under his, as the floor of 430 is under that platform: it is not known to see him there,
            // and in no run did it shoot him there; given longer. Not 40: dumps of a start 13 frames later, s22/var/d13: made to
            // go by the Slig of 537,429 facing the platform, he pulled the lever as the top Slig ended its beating at 587 and
            // turned to the landing, and was shot as he came out at 637; the one of 537 never shot. Twice in eight starts.)
            // (with none seen where he lands, now only for one of his own floor: one a step under his sends him no sooner, and
            // the Sligs there are timed as ever, SligComes. The Barracks' path 9, the teleporter of 1412,360: the Slig of the ledge
            // of 399 faced him, the bottom Slig was off that screen at 887, and he was sent down as it walked back to
            // the landing at 1262, 249 deaths there, s22f42rb.)
            const s32 grace = std::abs(slig.mY - here.mY) > 10 ? 600 : std::max(0, std::min(slig.mSightDelay, 30) - 14);
            if (!goNow && (landSeen ? frame - mUrgentSince >= grace : grace < 600))
            {
                nowWhy = "the Slig at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " of his own floor faces him: now";
                goNow = true;
            }
            urgent = true;
        }
    }
    if (!urgent)
    {
        mUrgentSince = -1;
    }
    // The stretch he is on that floor: the plan's way along it to where it leaves it, or its screen
    s32 lo = land.mX;
    s32 hi = land.mX;
    s32 standX = land.mX;
    s32 leave = -1;
    // (up a hoist onto a floor that Sligs of the landing's floor still see him on, and on from there by a teleporter: he is in
    // their sight all along, and waits there some more for the one where that teleporter goes. Secret 22's raised platform
    // of 615..667,400 over the floor of 430: the Slig of 430 turned at 563 to face him as he waited up there.)
    s32 upLine = -1;
    s32 extra = 0;
    for (std::size_t i = 1; i < path.size(); i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        const NavNode& to = nav.Nodes()[e.mTo];
        if (bot.IsAe() && upLine < 0 && e.mKind == EdgeKind::eHoistUp && to.mHalf == land.mHalf && std::abs(to.mY - land.mY) <= (land.mHalf ? 35 : 45) &&
            nav.CameraOf(to.mX, to.mY - 5) == nav.CameraOf(land.mX, land.mY - 5))
        {
            upLine = to.mLine;
            standX = to.mX;
            lo = std::min(lo, standX);
            hi = std::max(hi, standX);
            extra += 25;
            continue;
        }
        if (upLine >= 0 && e.mKind == EdgeKind::eTeleport)
        {
            // (AE, saving them: up there, a half scale's 30 over the floor, the Sligs of the floor are not on his level
            // (VOnSameYLevel: neither's middle in the other's height), and his wait there for the next is no time to be
            // out of their sight. Secret 22's platform at 615..667,400: the Slig of 430 faced him up there for 40 frames
            // and did not shoot, s22/var/d13; with the wait in, its back to the landing was 106 frames, a frame or two of
            // its walk each time, and every pull was forced.)
            leave = bot.IsAe() && bot.SavesMudokons() ? 1 : 30;
            break;
        }
        if (e.mKind == EdgeKind::eWalk && (to.mLine == land.mLine || (upLine >= 0 && to.mLine == upLine)))
        {
            // (off his screen is out of its sight)
            if (to.mX < camLo || to.mX > camHi)
            {
                leave = 0;
                break;
            }
            standX = to.mX;
            lo = std::min(lo, standX);
            hi = std::max(hi, standX);
            continue;
        }
        // (off it by a teleporter's lever, or up a hoist: some frames to face and pull, or to jump, before he is gone)
        leave = e.mKind == EdgeKind::eTeleport ? 30 : e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eRunJump ? 25 : e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop ? 15 : -1;
        break;
    }
    // (the plan's step ends as he lands: the nearest teleporter with a lever on that floor is the way on)
    if (path.size() == 1)
    {
        s32 best = -1;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            if (e.mKind != EdgeKind::eTeleport || e.mFeature < 0 || nav.Input().mFeatures[e.mFeature].mSwitch <= 1 || from.mLine != land.mLine || &e == &nav.Edges()[path[0]])
            {
                continue;
            }
            if (best < 0 || std::abs(from.mX - land.mX) < std::abs(best - land.mX))
            {
                best = from.mX;
            }
        }
        if (best >= 0)
        {
            standX = best;
            lo = std::min(lo, best);
            hi = std::max(hi, best);
            leave = 30;
        }
        // (or off its screen along that floor, the nearer way: Secret 22's top floor, "run right off the screen")
        for (s32 side = 0; side < 2 && best < 0; side++)
        {
            s32 far = -1;
            for (const NavNode& n : nav.Nodes())
            {
                if (n.mLine == land.mLine && (side == 0 ? n.mX > camHi : n.mX < camLo))
                {
                    far = side == 0 ? camHi : camLo;
                }
            }
            if (far >= 0 && (leave < 0 || std::abs(far - land.mX) < std::abs(standX - land.mX)))
            {
                standX = far;
                leave = 0;
            }
        }
        lo = std::min(lo, standX);
        hi = std::max(hi, standX);
    }
    mTeleOff = leave == 0;
    mTeleOffDir = !mTeleOff ? 0 : standX < land.mX ? -1 : 1;
    if (goNow)
    {
        why = nowWhy;
        return 1;
    }
    if (leave < 0)
    {
        return -1;
    }
    const s32 cells = std::abs(standX - land.mX) / cell;
    // (at a run, he hurries off it: GoToTask's mHurry, set as he goes)
    const s32 stay = (cells > 0 ? 6 + 4 * (cells - 1) : 0) + leave + extra;
    // (from the lever pulled to on his feet where it takes him: measured on Secret 22's first, 45)
    const s32 transit = 45;
    s32 result = -1;
    why = "landing " + std::to_string(land.mX) + "," + std::to_string(land.mY) + " stretch " + std::to_string(lo) + ".." + std::to_string(hi) + " stay " + std::to_string(stay);
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != land.mHalf || std::abs(slig.mY - land.mY) > (land.mHalf ? 35 : 45))
        {
            continue;
        }
        // (off the screen his way, along a floor whose Slig walks on past that edge: that is no way out of its sight, he walks
        // on after it. The Barracks' path 9, the teleporter of 1412,360 to 1262,460, and on left to 937 where the bottom Slig
        // walks 887..1187: sent as it walked off left, and shot as it came back, 247 deaths, s22f43rb. The old way, SligComes.)
        if (mTeleOff && (mTeleOffDir < 0 ? slig.mBeatMin < camLo && slig.mBeatMax >= camLo - camW : slig.mBeatMax > camHi && slig.mBeatMin <= camHi + camW))
        {
            why += "; Slig at " + std::to_string(slig.mX) + " walks off the screen his way";
            return -1;
        }
        if (slig.mBeatMax <= camLo || slig.mBeatMin >= camHi)
        {
            continue;
        }
        if (!slig.mSeen || slig.mBeatMin >= slig.mBeatMax)
        {
            why += "; a Slig not seen at " + std::to_string(slig.mX);
            return -1;
        }
        s32 endLo = slig.mBeatMin + 2 * cell;
        s32 endHi = slig.mBeatMax - 2 * cell;
        const auto seen = bot.SligTurnsSeen().find(slig.mId);
        if (seen != bot.SligTurnsSeen().end())
        {
            endLo = seen->second[0] != 0 ? seen->second[0] : endLo;
            endHi = seen->second[1] != 0 ? seen->second[1] : endHi;
        }
        // (frames per 11 of x: 2.75 a frame, half that at half scale)
        const s32 per = land.mHalf ? 8 : 4;
        const bool walks = slig.mMotion != 0 && slig.mMotion != 5;
        // (seen, it waits that long before it shoots)
        // (AE, saving them: off its screen at a run, 5 of the 10 to spare given up: Secret 22's top floor, "Teleport when the
        // top Slig in the foreground turns left, and run right off the screen", its beat of 587..637 gives 42 of 43 at its
        // turn and never more; every pull there was the 400 frames' wait running out, with it anywhere, s22/var/v32k67)
        const s32 spare = bot.IsAe() && bot.SavesMudokons() && mTeleOff ? 5 : 10;
        const s32 need = transit + stay + spare - std::max(0, std::min(slig.mSightDelay, 30));
        why += "; Slig at " + std::to_string(slig.mX) + (slig.mFacingLeft ? " L" : " R") + " m" + std::to_string(slig.mMotion) + " beat " + std::to_string(endLo) + ".." + std::to_string(endHi);
        if (!walks)
        {
            why += " stands";
            return 0;
        }
        const s32 move = transit * 11 / per;
        if (slig.mFacingLeft)
        {
            const s32 at = std::max(endLo, slig.mX - move);
            const s32 back = std::max(0, slig.mX - endLo) * per / 11 + slig.mPauseLeft + 9;
            if (at > lo - cell || back < need)
            {
                why += " not past or turns in " + std::to_string(back) + " of " + std::to_string(need);
                return 0;
            }
        }
        else
        {
            const s32 at = std::min(endHi, slig.mX + move);
            const s32 back = std::max(0, endHi - slig.mX) * per / 11 + slig.mPauseRight + 9;
            if (at < hi + cell || back < need)
            {
                why += " not past or turns in " + std::to_string(back) + " of " + std::to_string(need);
                return 0;
            }
        }
        result = 1;
    }
    return result;
}

TaskStep GoToTask::TeleportStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    // Onto a floor a Slig walks: when it cannot be on that screen with its face to him within 120
    // frames (SligComes), which is as it leaves. The Barracks' path 9: "use it when the bottom Slig has
    // left".
    // (AE, saving them: or where it never is that long off, when it has its back to where he lands and goes, timed to
    // be off that floor before it turns round: Bonewerkz' Secret 22, "Use it when the Slig starts to walk left. Sneak
    // right three steps and pull the next lever to teleport elsewhere.")
    // (only in Bonewerkz' path 7, Secret 22's, what it was made for: elsewhere SligComes as ever. The Barracks' path 9, the
    // teleporter of 1412,360: sent down by it twice where SligComes had got him through, s22f42rb and s22f43rb.)
    s32 behind = -1;
    if (nav.Input().mIsAe && bot.SavesMudokons() && mTeleWaits < 400 && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBonewerkz) && bot.Abe().mPath == 7)
    {
        std::string why;
        behind = TeleBehind(bot, nav, cur, path, why);
        if (why != mTeleWhy)
        {
            mTeleWhy = why;
            bot.Log("teleporter at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + ": " + why);
        }
        if (behind == 0)
        {
            mTeleWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (behind < 0 && nav.Input().mIsAe && mTeleWaits < 400 && SligComes(bot, nav, nav.Nodes()[first.mTo]) < 120)
    {
        mTeleWaits++;
        mSteps--;
        return TaskStep::Do(Prim::Wait(3));
    }
    // Its lever is a cell to one side of where he stands in it
    const NavFeature& tele = nav.Input().mFeatures[first.mFeature];
    const s32 cell = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
    for (const Entity& e : bot.GetWorld().mEntities)
    {
        if (e.mKind == EntityKind::eLever && e.mSwitch == tele.mSwitch && std::abs(e.CentreX() - abe.mX) <= 2 * cell)
        {
            // (stood up for it, under drills that go to and fro over his head as he is crouched there: as none
            // comes by in the time to stand, pull and go. Zulag 10's teleporter at 2787,720.)
            if (abe.mMove == Move::eCrouch)
            {
                const NavNode& here = nav.Nodes()[cur];
                const s32 tall = here.mHalf ? 30 : 60;
                bool comes = false;
                for (const SweepAt& sweep : bot.GetWorld().mSweeps)
                {
                    comes = comes || sweep.Hits(0, 50, here.mX - 6, here.mY - tall, here.mX + 6, here.mY);
                }
                if (comes && mTeleWaits++ < 900)
                {
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(1));
                }
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            const bool left = e.CentreX() < abe.mX;
            if (abe.mFacingLeft != left)
            {
                return TaskStep::Do(Prim::Face(left));
            }
            mLastEdge = path[0];
            if (nav.Input().mIsAe && bot.SavesMudokons() && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBonewerkz) && bot.Abe().mPath == 7)
            {
                // (onto a floor with a Slig awake on its screen: on off it at a run, Secret 22's "run past the Slig there and
                // jump up to the raised platform")
                const NavNode& land = nav.Nodes()[first.mTo];
                for (const SligAt& slig : bot.GetWorld().mSligs)
                {
                    if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == land.mHalf && std::abs(slig.mY - land.mY) <= (land.mHalf ? 35 : 45) &&
                        nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(land.mX, land.mY - 5))
                    {
                        mHurry = true;
                        // (and off its screen at a run, not sneaked, when that is the way on: Secret 22's top floor, sneaked
                        // to 725 behind the Slig of 637 it turned and shot. Sneaked where the way stays on the screen: a
                        // Slig with its back to him turns at a step it hears.)
                        if (mTeleOff)
                        {
                            bot.TeleRun(abe.mFrame + 150, mTeleOffDir, land.mX, land.mY);
                        }
                    }
                }
                bot.Log("pulls the lever of the teleporter at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + (mHurry ? ", to run on" : ""));
            }
            return TaskStep::Do(Prim::Press(Btn::eAction));
        }
    }
    // Or it goes off when its plate is stood on (the plate's switch the teleporter's own, or one of those
    // its switch is made of)
    std::set<s32> sets{tele.mSwitch};
    for (const Entity& logic : bot.GetWorld().mEntities)
    {
        if (logic.mKind == EntityKind::eSwitchLogic && logic.mSwitch == tele.mSwitch && tele.mSwitch > 1)
        {
            sets.insert(std::begin(logic.mInputs), std::end(logic.mInputs));
        }
    }
    sets.erase(0);
    sets.erase(1);
    for (const Entity& e : bot.GetWorld().mEntities)
    {
        if (e.mKind == EntityKind::eFootSwitch && sets.count(e.mSwitch) != 0 && e.mHalf == tele.mHalf && tele.Contains(e.CentreX(), std::min(e.mY2 - 2, tele.mY2)) && e.mY2 <= tele.mY2 + 12)
        {
            if (++mPlateSteps > 40)
            {
                return TaskStep::Failed("the teleporter's plate did nothing");
            }
            // (not an edge to judge by where he is a step later: it takes its time, and the game stands
            // still while the screen changes)
            if (std::abs(abe.mX - e.CentreX()) <= 3)
            {
                return TaskStep::Do(Prim::Wait(5));
            }
            return TaskStep::Do(Prim::MoveTo(e.CentreX(), Gait::eWalk));
        }
    }
    // (AE, saving them: a teleporter that is not his to work from where he stands is no way from there. Bonewerkz' Secret 22:
    // the box of the one of 1062,460 reaches up over the floor of 359, and the raid from 1062,359 was given up for it.)
    if (bot.IsAe() && bot.SavesMudokons() && !way.mPath.empty())
    {
        bot.Log("no lever nor plate for the teleporter at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": not a way from here");
        bot.BanEdge(way.mPath[0]);
        mSteps--;
        return TaskStep::Do(Prim::Wait(1));
    }
    return TaskStep::Failed("no lever at the teleporter");
}

} // namespace BotAe

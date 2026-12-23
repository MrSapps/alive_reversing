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

namespace Bot {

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
            mSteps--;
            return TaskStep::Do(Prim::MoveTo(px + side * 4 * cell, Gait::eWalk));
        }
        if (abe.mFacingLeft != first.mLeft)
        {
            return TaskStep::Do(Prim::Face(first.mLeft));
        }
        if (bot.SavesMudokons() && DovesGone(bot.GetWorld(), nav, portal, abe))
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
    const s32 hopX = PortalHopX(nav, px, side, abe.mY, nav.Nodes()[cur].mHalf);
    // (AO, hurried (a Scrab or a pack awake on his floor after him): the way to the open portal is one move, the running jump from where he
    // is, a few cells short of it and as he runs, not a walk to a cell, a stop and a hop. The game takes a running jump into his own open
    // portal within three cells ahead (Abe::CheckForPortalAndRunJump), see PortalJump. The Scrabanian Temple's path 6, down onto the floor of
    // 797 and 75 px to the portal of 365 with the Scrab turning at 515.)
    if (mHurry && abe.mOnGround)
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
    if (bot.SavesMudokons() && hopX >= 0 && abe.mOnGround && abe.Settled() && std::abs(abe.mX - hopX) >= 2 * cell && (abe.mX - hopX) * side > 0 &&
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
        // (counted for the "< 2" above: sent nearer twice, he goes in from where he is)
        mPortalBacks++;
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
    return TaskStep::Failed("no lever at the teleporter");
}

} // namespace Bot

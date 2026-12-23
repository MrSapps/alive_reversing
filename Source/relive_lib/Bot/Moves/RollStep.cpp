#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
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

namespace Bot {

TaskStep GoToTask::RollStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const std::size_t sweepStop = way.mSweepStop;
    const NavEdge& first = way.mFirst;
    // Not from the middle of a lift: down there takes hold of it, and he never goes down to roll. A cell on first,
    // walked as a drill there leaves it alone long enough. (Zulag 10, off the lift at 2912,720 under the drills.)
    {
        const NavNode& here = nav.Nodes()[cur];
        if (here.mLiftStop >= 0 && abe.mMove != Move::eCrouch)
        {
            const NavFeature& stop = nav.Input().mFeatures[here.mLiftStop];
            if (std::abs(abe.mX - (stop.mX1 + stop.mX2) / 2) * 2 < NavGraph::GridStep(here.mHalf))
            {
                if (abe.mMove == Move::eLiftIdle || !abe.Settled())
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                return SweepsClear(nav, bot.GetWorld(), path, 1, bot.SweepLate()) ? TaskStep::Do(Prim::MoveTo(nav.Nodes()[first.mTo].mX, Gait::eWalk)) : TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    std::size_t last = 0;
    while (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[last + 1]].mLeft == first.mLeft)
    {
        last++;
    }
    // Another low stretch the same way within three cells: rolled on to, not stood up for in between,
    // when there is no time for that (unseen for a while only)
    while (bot.GetWorld().mInvisible)
    {
        std::size_t j = last + 1;
        while (j < path.size() && j <= last + 3 && nav.Edges()[path[j]].mKind == EdgeKind::eWalk && nav.Edges()[path[j]].mLeft == first.mLeft)
        {
            j++;
        }
        if (j >= path.size() || j == last + 1 || nav.Edges()[path[j]].mKind != EdgeKind::eRoll || nav.Edges()[path[j]].mLeft != first.mLeft)
        {
            break;
        }
        last = j;
        while (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[last + 1]].mLeft == first.mLeft)
        {
            last++;
        }
    }
    if (sweepStop <= last)
    {
        last = sweepStop - 1;
    }
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[last + 1]].mLeft == first.mLeft && sweepStop > last &&
        std::abs(nav.Edges()[path[last + 1]].mX - nav.Nodes()[cur].mX) % (2 * NavGraph::GridStep(nav.Nodes()[cur].mHalf)) == 0)
    {
        // (from a roll, or down at least: upright he runs, and under something low that is his head
        // against it. The brewery's fourth Zulag: up from the lever at 1912,620 with its Sloggies let
        // out, he ran at the ceiling of 1901 and lay there for them. A short roll first, to where the
        // rest is a whole number of rolls.)
        if (abe.mMove != Move::eCrouch && abe.mMove != Move::eRoll)
        {
            for (std::size_t k = 0; k <= last; k++)
            {
                const s32 x = nav.Nodes()[nav.Edges()[path[k]].mTo].mX;
                if (std::abs(nav.Edges()[path[last + 1]].mX - x) % (2 * NavGraph::GridStep(nav.Nodes()[cur].mHalf)) == 0)
                {
                    return TaskStep::Do(Prim::MoveTo(x, Gait::eRoll));
                }
            }
        }
        mLastEdge = path[last + 1];
        return TaskStep::Do(Prim::RunJump(nav.Edges()[path[last + 1]].mX, first.mLeft));
    }
    Prim roll = Prim::MoveTo(nav.Nodes()[nav.Edges()[path[last]].mTo].mX, Gait::eRoll);
    // (at the top of a hoist down climbs down it: the Mudanchee vault's path 8, from 187,880)
    // (what the games look for under his feet when down is pressed)
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const NavNode& at = nav.Nodes()[cur];
        roll.mWalkIn = roll.mWalkIn || (f.mKind == FeatureKind::eHoist && at.mX >= f.mX1 && at.mX <= f.mX2 && at.mY + 16 >= f.mY1 && at.mY + 16 <= f.mY2);
    }
    return TaskStep::Do(roll);
}

bool GoToTask::RollAloneClear(std::size_t count, std::size_t lead, bool wholeClear, bool rollClear)
{
    return lead >= 1 && (lead < count || count == 0) && !wholeClear && rollClear;
}

std::vector<s32> GoToTask::RollOutPast(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t lead)
{
    std::vector<s32> out(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(std::min(lead, path.size())));
    if (out.empty())
    {
        return out;
    }
    const bool left = nav.Edges()[out[0]].mLeft;
    for (s32 more = 0; more < 4 && SweepOver(nav, world, nav.Edges()[out.back()].mTo); more++)
    {
        const NavNode& at = nav.Nodes()[nav.Edges()[out.back()].mTo];
        s32 next = -1;
        for (s32 k = 0; k < at.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[at.mFirstEdge + k];
            next = next < 0 && e.mKind == EdgeKind::eWalk && e.mLeft == left && !nav.Nodes()[e.mTo].mHazard ? at.mFirstEdge + k : next;
        }
        if (next < 0)
        {
            return {};
        }
        out.push_back(next);
    }
    return SweepOver(nav, world, nav.Edges()[out.back()].mTo) ? std::vector<s32>() : out;
}

bool GoToTask::RollClear(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t count)
{
    if (path.empty() || count == 0)
    {
        return false;
    }
    // Measured in the brewery's third Zulag (`br/z3.txt`, f=337 on): asked for on frame 0 he is where he was for
    // two more, then 6.24 a frame; his box is 34 high crouched, 33 on frames 1 and 2, 32 on 3, 28 on 4 and at most
    // 26 from then until he stops, crouched again. The drill's own test (Drill::DamageTouchingObjects): its box
    // over his, and his x within 3 of its sides. No margin: under the seven of the brewery's third Zulag the
    // moments are a frame long, some 100 frames apart.
    const NavNode& from = nav.Nodes()[nav.Edges()[path[0]].mFrom];
    const NavNode& to = nav.Nodes()[nav.Edges()[path[std::min(count, path.size()) - 1]].mTo];
    if (from.mHalf || std::abs(to.mY - from.mY) > 5)
    {
        return false;
    }
    const s32 dir = to.mX > from.mX ? 1 : -1;
    const s32 dist = std::abs(to.mX - from.mX);
    const s32 moving = dist * 100 / 624 + 1;
    for (s32 k = 0; k <= 2 + moving + 8; k++)
    {
        const s32 gone = k <= 2 ? 0 : std::min(dist, (k - 2) * 624 / 100);
        const s32 x = from.mX + dir * gone;
        const s32 tall = k == 0 || gone >= dist ? 34 : k <= 2 ? 33 : k == 3 ? 32 : k == 4 ? 28 : 26;
        for (const SweepAt& sweep : world.mSweeps)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            // (where the drill was the frame before: it looks for him before it moves, and he has moved by then.
            // Seen: under the drill at 1674, a frame on from where its box was 450 to 456 with his top at 454.)
            if (k > 0 && sweep.mHalf == from.mHalf && sweep.At(k - 1, x1, y1, x2, y2) && x + 3 >= x1 && x - 3 <= x2 && from.mY >= y1 && from.mY - tall <= y2)
            {
                return false;
            }
        }
    }
    return true;
}

} // namespace Bot

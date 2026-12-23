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
    // when there is no time for that (unseen for a while only, or a Fleech awake)
    while (bot.GetWorld().mInvisible || !bot.GetWorld().mFleechesAwake.empty())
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
    // Out of a tunnel by a fall at its end, onto a screen a flying Slig lives on. What the game does
    // (FlyingSlig.cpp), measured in the Barracks' path 14, out of the tunnel at 1437,1400 down to
    // 1412,1500:
    // - The flying Slig is made as he comes onto its screen in the tunnel, hangs facing the tunnel for
    //   105 frames, then goes round its track every 146: along under the tunnel's end and right over the
    //   floor he comes down on. It sees what is in front of it on its screen; 22 to 29 frames later it is
    //   after him, at 7 a frame to his 6 at a run, keeps 80 from him and throws. Run from, its grenades
    //   come down where he was; it is standing (the landing, a turn, a lever) that it gets him at.
    // - Dropped at once he is seen as he falls, and whether it has him at the lever 125 on turned on a
    //   few frames (out by f=3,104 or dead, with the start 12 frames later).
    // - Inside the tunnel, a cell short of its end, it never sees him (500 frames, measured).
    // So: the roll ends a cell short. There he watches it go round once, and goes on so that he
    // lands as it is as far off as its round takes it, its back to him all the way down: the thud stops
    // it there to listen (it hears a landing, and one it has just gone by it hangs over and finds him
    // at the lever), and from there it is not at him before the lever is pulled and he is off at a run.
    if (last >= 1 && last + 1 < path.size() && FlierUnderFall(bot, nav, path[last + 1]))
    {
        last--;
        bot.FlierTimedAt(nav.Edges()[path[last]].mTo);
    }
    else if (last == 0 && path.size() >= 2 && mFlierWaits < 900 && bot.Abe().mMove == Move::eCrouch && FlierUnderFall(bot, nav, path[1]))
    {
        const NavNode& to = nav.Nodes()[nav.Edges()[path[1]].mTo];
        const FlierAt* flier = nullptr;
        for (const FlierAt& f : bot.GetWorld().mFliers)
        {
            // (the one of that screen, where it goes off it too)
            if (f.mHalf == to.mHalf && std::abs(f.mX - to.mX) <= 500 && std::abs(f.mY - to.mY) <= 260 && (!flier || std::abs(f.mX - to.mX) < std::abs(flier->mX - to.mX)))
            {
                flier = &f;
            }
        }
        mFlierWatch.See(bot.Abe().mFrame, flier);
        // (and it is not hidden from meanwhile: it is on his screen for good, and what he does is timed
        // by it)
        bot.FlierDash(flier != nullptr);
        bot.FlierTimedAt(cur);
        // (from here he is in the air 27 frames on: the last cell, up, and off the end. Then 26 for
        // the fall and the landing.)
        const s32 kToAir = 27;
        const s32 kDown = 26;
        bool go = !flier;
        s32 fx = 0;
        s32 fy = 0;
        bool left = false;
        if (flier && mFlierWatch.Ahead(kToAir + kDown, fx, fy, left))
        {
            // (as far off as its round takes it when he lands, and its back to him all the way down)
            const s32 lands = std::abs(fx - to.mX);
            s32 far = 0;
            for (s32 t = 0; mFlierWatch.Ahead(t, fx, fy, left); t++)
            {
                far = std::max(far, std::abs(fx - to.mX));
            }
            go = lands >= far - 20;
            for (s32 t = kToAir; t <= kToAir + kDown && go; t++)
            {
                go = mFlierWatch.Ahead(t, fx, fy, left) && (left ? fx < to.mX : fx > to.mX);
            }
        }
        if (!go)
        {
            if (mFlierWaits++ == 0)
            {
                bot.Log("a flying Slig goes round under the tunnel's end at " + std::to_string(nav.Nodes()[first.mTo].mX) + "," + std::to_string(nav.Nodes()[first.mTo].mY) + ": out when it is at the far end of its round");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (mFlierWaits > 0)
        {
            bot.Log("the flying Slig will be at the far end as he lands: out of the tunnel after " + std::to_string(mFlierWaits) + " frames");
            mFlierWaits = 900;
        }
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

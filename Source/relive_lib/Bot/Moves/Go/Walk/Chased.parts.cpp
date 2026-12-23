#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// The way the run goes: left or right.
std::optional<TaskStep> GoToTask::NoteWhichWayTheRunGoes(Walking& walk)
{
    const Way& way = *walk.mWay;
    const NavEdge& first = way.mFirst;

    walk.mHeading = first.mLeft ? -1 : 1;
    return std::nullopt;
}

// HOW: up a hoist at the end of the run: by the running jump into it from here, if there is one.
std::optional<TaskStep> GoToTask::RunUpAHoistAtTheEndOfTheRunByARunningJump(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;

    // Up a hoist at the end of the run: by the running jump into it from here, if there is one, and
    // not to a stop under it (the walkthrough of the Mudomo trial's last screen: "run right and jump
    // up to the next door". Stopped under the hoist, three Paramites were on him as he stood up.)
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eHoistUp)
    {
        const s32 top = nav.Edges()[path[last + 1]].mTo;
        const NavGraph::EdgeCost cost = bot.EdgeCostFn();
        for (s32 i = here.mFirstEdge; i < here.mFirstEdge + here.mEdgeCount; i++)
        {
            const NavEdge& e = nav.Edges()[i];
            if (e.mKind == EdgeKind::eRunJump && e.mTo == top && e.mLeft == first.mLeft && cost(e) >= 0)
            {
                mLastEdge = i;
                return TaskStep::Do(Prim::RunJump(e.mX, e.mLeft));
            }
        }
    }
    return std::nullopt;
}

// HOW: off the end of the floor at the end of the run, where the way goes on down: without stopping.
std::optional<TaskStep> GoToTask::RunOffTheEndOfTheFloorWithoutStopping(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    // Off the end of the floor at the end of the run, where the way goes on down: without stopping
    // for it (the Mudomo vault's path 3: stopped at the end of the 860 floor to walk off it, the two
    // Paramites behind him had him)
    // (with nothing after him, only where the way goes on the same way below: run off, he comes down a
    // cell or two further out, and back from there is time lost. The Mudanchee trial's last room,
    // off 1762,360 for the teleporter behind him: 33 frames, and the power was gone at the lock.)
    // (nor down onto a floor a Scrab can get at him on, from one it cannot, with the power to go unseen in
    // hand and not yet called on: stopped at the end, where it is chanted for before the drop. The Scrab
    // vault's path 2, off 2462,360 to the lock at 2569,460: run off, he chanted on the Scrab's floor
    // and it had him, eight times over.)
    walk.mChantFirst = false;
    bool& chantFirst = walk.mChantFirst;
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall)
    {
        const NavNode& top = nav.Nodes()[nav.Edges()[path[last + 1]].mFrom];
        const NavNode& down = nav.Nodes()[nav.Edges()[path[last + 1]].mTo];
        const World& ww = bot.GetWorld();
        chantFirst = !ww.mInvisible && (ww.mInvisCharge || bot.InvisSaved()) && Domain::HuntedAt(nav, ww, down.mX, down.mY, down.mHalf) && !Domain::HuntedAt(nav, ww, top.mX, top.mY, top.mHalf);
    }
    return std::nullopt;
}

// WHERE: a run off the end carries him a quarter of the drop past the walk's landing.
std::optional<TaskStep> GoToTask::NoteWhetherTheRunCarriesIntoAWall(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const s32& heading = walk.mHeading;

    // (a run off the end carries him a quarter of the drop past the walk's landing (measured: 160 down, 40 on; 100 down, 25 on):
    // with a wall there it is a knock-back, 24 frames and no better than a walk off. Mudanchee's Secret 13, off 837,980 down to
    // 912,1140 with the wall of 952 by the landing; the drop to 812,1240 with the wall of 772 is not far enough to reach it.)
    walk.mRunIntoWall = false;
    bool& runIntoWall = walk.mRunIntoWall;
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall)
    {
        const NavNode& land = nav.Nodes()[nav.Edges()[path[last + 1]].mTo];
        runIntoWall = nav.Walled(land.mX, land.mX + heading * ((land.mY - nav.Nodes()[nav.Edges()[path[last + 1]].mFrom].mY + 8) / 4), land.mY, land.mHalf);
        if (runIntoWall)
        {
            bot.Log("a wall by the landing: walked off, not run off");
        }
    }
    walk.mOnTheSameWay = last + 2 < path.size() && nav.Edges()[path[last + 2]].mLeft == first.mLeft && (nav.Edges()[path[last + 2]].mKind == EdgeKind::eWalk || nav.Edges()[path[last + 2]].mKind == EdgeKind::eRoll || nav.Edges()[path[last + 2]].mKind == EdgeKind::eRunJump);
    return std::nullopt;
}

// HOW: run off the end into the fall the same way.
std::optional<TaskStep> GoToTask::RunOffTheEndOfTheFloorBeforeTheFallLandsOnTheWay(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    bool& unseenChase = walk.mUnseenChase;
    bool& chantFirst = walk.mChantFirst;
    bool& runIntoWall = walk.mRunIntoWall;
    const bool& onTheSameWay = walk.mOnTheSameWay;

    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall && nav.Edges()[path[last + 1]].mLeft == first.mLeft && !nav.Edges()[path[last + 1]].mCrouched &&
        !first.mCrouched && first.mKind == EdgeKind::eWalk && (!unseenChase || onTheSameWay) && !chantFirst && runIntoWall && bot.SavesMudokons() && bot.IsAe())
    {
        // (the wall by the landing: not run off, but walked off at once from here, without the stop at the last cell, and out of the
        // landing with the walk held: the hand run of Secret 13 was in the air 13 frames sooner than the bot that stopped at 887)
        bot.Log("a wall by the landing: walked off from here without a stop");
        Prim off = Prim::WalkOff(first.mLeft);
        off.mWalkMax = std::abs(nav.Nodes()[nav.Edges()[path[last + 1]].mFrom].mX - here.mX) + 3 * cell;
        off.mAfter = WalkOutOfLanding(bot, nav, path, last + 1, mPlanSecond);
        mLastEdge = -1;
        return TaskStep::Do(off);
    }
    return std::nullopt;
}

// HOW: run off the end of the floor and on after the fall.
std::optional<TaskStep> GoToTask::RunOffTheEndOfTheFloorAndOnAfterTheFall(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& run = walk.mRun;
    std::size_t& last = walk.mLast;
    bool& unseenChase = walk.mUnseenChase;
    const s32& heading = walk.mHeading;
    bool& chantFirst = walk.mChantFirst;
    bool& runIntoWall = walk.mRunIntoWall;
    const bool& onTheSameWay = walk.mOnTheSameWay;

    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall && nav.Edges()[path[last + 1]].mLeft == first.mLeft && !nav.Edges()[path[last + 1]].mCrouched &&
        !first.mCrouched && first.mKind == EdgeKind::eWalk && (!unseenChase || onTheSameWay) && !chantFirst && !runIntoWall)
    {
        bot.Log(std::string("chased: off the end of the floor at a run") + (bot.TimedRunOn() ? " (a timed run)" : bot.RecentlyChased() ? " (chased in this path a while ago)" : ""));
        Prim run = Prim::WalkOff(first.mLeft);
        run.mRunOff = 1;
        run.mAfter = WalkOutOfLanding(bot, nav, path, last + 1, mPlanSecond);
        mLastEdge = -1;
        // (at a run he comes down further out than the walk off that the fall was drawn as: where
        // the fall's end is what he was making for, anywhere on its floor past it will do, and not
        // back to it with them behind him)
        const s32 end = nav.Edges()[path[last + 1]].mTo;
        if (mIsGoal(end))
        {
            const std::function<bool(s32)> was = mIsGoal;
            const NavGraph* g = &nav;
            const s32 line = nav.Nodes()[end].mLine;
            const s32 endX = nav.Nodes()[end].mX;
            mIsGoal = [was, g, line, endX, heading](s32 n)
            {
                return was(n) || (n >= 0 && g->Nodes()[n].mLine == line && (g->Nodes()[n].mX - endX) * heading > 0 && (g->Nodes()[n].mX - endX) * heading <= 150);
            };
        }
        return TaskStep::Do(run);
    }
    return std::nullopt;
}

// HOW: into a well at the end of the run without stopping.
std::optional<TaskStep> GoToTask::RunIntoAWellAtTheEndOfTheRun(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    const s32& heading = walk.mHeading;

    // Into a well at the end of the run without stopping (the walkthrough of the Mudanchee vault's path
    // 5: "jumping into the well without stopping to position yourself, you have to do it on the fly")
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eWell && nav.Edges()[path[last + 1]].mWell >= 0 && (to.mX - here.mX) * heading >= 3 * cell)
    {
        const NavFeature& well = nav.Input().mFeatures[nav.Edges()[path[last + 1]].mWell];
        mLastEdge = path[last + 1];
        return TaskStep::Do(Prim::RunWell(heading > 0 ? well.mX1 : well.mX2, heading < 0));
    }
    // (on along the floor into a running jump a few cells on, where the stop the walk was cut at is short of it: one
    // move, the run into the jump. The Scrabanian Temple's door 8, the Scrab behind him: stopped at 6409, the first cell
    // past the screen's edge but one, short of the jump from 6434 up to the lever's ledge, he slid on to the hoist at
    // 6509 and was caught climbing.)
    {
        std::size_t k = last + 1;
        while (k < path.size() && k <= last + 4 && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft &&
               std::abs(nav.Nodes()[nav.Edges()[path[k]].mTo].mX - nav.Nodes()[nav.Edges()[path[k]].mFrom].mX) <= 3 * cell)
        {
            k++;
        }
        if (k > last + 1 && k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eRunJump && nav.Edges()[path[k]].mLeft == first.mLeft)
        {
            last = k - 1;
        }
    }
    return std::nullopt;
}

// WHERE: on under something low: from the run into the roll and through it.
std::optional<TaskStep> GoToTask::FindTheEndOfALowStretch(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;

    // On under something low: from the run into the roll and through it (the Mudanchee trial's first
    // screen, where the Scrab that drops in behind him is stopped by the block he rolls under)
    walk.mLowEnd = last;
    std::size_t& lowEnd = walk.mLowEnd;
    while (lowEnd + 1 < path.size() && nav.Edges()[path[lowEnd + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[lowEnd + 1]].mLeft == first.mLeft)
    {
        lowEnd++;
    }
    return std::nullopt;
}

// WHERE: and on under the next low thing a few cells on, and the next: one roll under the lot.
std::optional<TaskStep> GoToTask::RollUnderTheNextLowThingsInOne(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;
    std::size_t& lowEnd = walk.mLowEnd;

    // (and on under the next low thing a few cells on, and the next: one roll under the lot. The
    // walkthrough of the Mudomo trial: "Duck under the series of rocks. Be sure to let go of the 'Run'
    // button so you don't stand back up between them")
    for (bool more = lowEnd > last; more;)
    {
        more = false;
        std::size_t j = lowEnd + 1;
        while (j < path.size() && j <= lowEnd + 3 && nav.Edges()[path[j]].mKind == EdgeKind::eWalk && nav.Edges()[path[j]].mLeft == first.mLeft)
        {
            j++;
        }
        if (j < path.size() && j > lowEnd + 1 && nav.Edges()[path[j]].mKind == EdgeKind::eRoll && nav.Edges()[path[j]].mLeft == first.mLeft)
        {
            lowEnd = j;
            while (lowEnd + 1 < path.size() && nav.Edges()[path[lowEnd + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[lowEnd + 1]].mLeft == first.mLeft)
            {
                lowEnd++;
            }
            more = true;
        }
    }
    return std::nullopt;
}

// WHEN: through a gate only if it is one that stands open now.
std::optional<TaskStep> GoToTask::RunIntoTheRollOnlyThroughAGateThatIsOpen(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& lowEnd = walk.mLowEnd;

    // (through a gate only if it is one that stands open now: Feeco's path 3, the gap its fence is in)
    walk.mGateSwitch = 0;
    s32& gateSwitch = walk.mGateSwitch;
    walk.mGateOpen = 0;
    s32& gateOpen = walk.mGateOpen;
    walk.mGated = nav.Condition(nav.Edges()[path[lowEnd]], &gateSwitch, &gateOpen);
    return std::nullopt;
}

// HOW: from the run straight into the roll.
std::optional<TaskStep> GoToTask::RunIntoTheRollUnderTheLowThing(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    const s32& heading = walk.mHeading;
    std::size_t& lowEnd = walk.mLowEnd;
    s32& gateSwitch = walk.mGateSwitch;
    s32& gateOpen = walk.mGateOpen;
    const bool& gated = walk.mGated;

    if (lowEnd > last && (to.mX - here.mX) * heading >= 3 * cell && (!gated || bot.GetWorld().Switch(gateSwitch) == gateOpen))
    {
        Prim under = Prim::RunRoll(to.mX - heading * cell, nav.Nodes()[nav.Edges()[path[lowEnd]].mTo].mX);
        // (and out of it at a run where the way goes on along the floor: no stop to stand up)
        // (with six cells of floor to run on at least: into a wall two cells on he is knocked down)
        std::size_t on = lowEnd + 1;
        while (on < path.size() && nav.Edges()[path[on]].mKind == EdgeKind::eWalk && nav.Edges()[path[on]].mLeft == first.mLeft)
        {
            on++;
        }
        under.mRunOut = on >= lowEnd + 7;
        under.mFaceLeft = first.mLeft;
        // (AO, in a hurry, a roll that ends at the edge of a drop the way goes on down: on off it rolling and run on
        // as he lands, no stop crouched at the edge. "Begin rolling on the next screen and falling to the floor": the
        // Scrabs' nest's camera 10, whose Scrab's lead over him decides the hoist of camera 11.)
        if (mHurry && (!bot.IsAe() || mRollOff) && lowEnd + 1 < path.size())
        {
            const NavEdge& off = nav.Edges()[path[lowEnd + 1]];
            // (on after it the same way along the floor, or the way ends with the landing: on from there)
            const bool on = lowEnd + 2 >= path.size() || (nav.Edges()[path[lowEnd + 2]].mLeft == first.mLeft &&
                (nav.Edges()[path[lowEnd + 2]].mKind == EdgeKind::eWalk || nav.Edges()[path[lowEnd + 2]].mKind == EdgeKind::eRoll || nav.Edges()[path[lowEnd + 2]].mKind == EdgeKind::eRunJump));
            if (off.mKind == EdgeKind::eFall && off.mLeft == first.mLeft && on)
            {
                under.mX = nav.Nodes()[off.mTo].mX;
                under.mRunOut = false;
                under.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
                mLastEdge = path[lowEnd + 1];
                bot.Log("in a hurry: rolled on off the edge at " + std::to_string(nav.Nodes()[off.mFrom].mX));
            }
        }
        return TaskStep::Do(under);
    }
    return std::nullopt;
}

// HOW: the last cells of the way at a run.
std::optional<TaskStep> GoToTask::RunTheLastCellsOfTheWay(Walking& walk)
{
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    const s32& heading = walk.mHeading;

    if ((to.mX - here.mX) * heading >= 6 * cell)
    {
        return TaskStep::Do(Prim::RunRoll(to.mX - heading * 3 * cell, to.mX));
    }
    return std::nullopt;
}

} // namespace Bot

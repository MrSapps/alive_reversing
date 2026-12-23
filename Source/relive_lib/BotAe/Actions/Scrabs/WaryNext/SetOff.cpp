#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace BotAe {

// None of the Scrab's floor on the way: no waiting.
std::optional<TaskStep> ScrabWaryTask::SetOffAtOnceWhenNoneOfItsFloorIsOnTheWay(Waiting& waiting)
{
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    if (stint.mFirst < 0 && stint.mDrop < 0)
    {
        // None of its floor on the way
        return SetOffAlongTheWay(waiting);
    }
    return std::nullopt;
}

// The thing is used from a place off the Scrab's floor: to it first.
std::optional<TaskStep> ScrabWaryTask::WalkToTheTrapDoorItIsUsedFrom(Waiting& waiting)
{
    const s32& cur = waiting.mCur;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const s32& target = waiting.mTarget;

    if (stint.mFirst < 0 && cur != target)
    {
        // To the trap door it is used from
        mGo = GoToNode(target);
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// AO: onto it by a running jump from a run along his floor, with a Scrab near: no stop at the take-off to wait, from
// a run he slides on past it.
std::optional<TaskStep> ScrabWaryTask::RunAndJumpAsOneOverItsFloorWithTheScrabNear(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    // (AO: onto it by a running jump from a run along his floor, with a Scrab after him or over his floor: no stop at its
    // take-off to wait, from a run he slides on past it; the run and the jump as one, now. The Scrabanian Temple's door
    // 8: to 6434 for the jump up to the lever's ledge, he slid on to the hoist at 6509 and was caught by the Scrab
    // behind him.)
    if (!bot.IsAe() && stint.mFirst > 0 && !hot[cur] && nav.Edges()[stint.mPath[stint.mFirst]].mKind == EdgeKind::eRunJump)
    {
        bool scrabNear = false;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            scrabNear = scrabNear || (!scrab.mPossessed && scrab.mHalf == nav.Nodes()[cur].mHalf && scrab.mY - abe.mY <= 30 && abe.mY - scrab.mY <= 150 && std::abs(scrab.mX - abe.mX) < 1000);
        }
        if (scrabNear)
        {
            bot.Log("over the Scrab's floor by a running jump with it near: the run and the jump as one, now");
            mGo = GoToNode(nav.Edges()[stint.mPath[stint.mFirst]].mTo);
            return StartWhatComesNextInTheSameFrame(waiting);
        }
    }
    return std::nullopt;
}

// To where the stint starts from, by the way that was found: the quickest might lead over its floor.
std::optional<TaskStep> ScrabWaryTask::WalkToWhereTheWayOverItsFloorStarts(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    if (stint.mFirst > 0 && !hot[cur])
    {
        // To where the stint starts from, by the way that was found: the quickest might lead over its floor
        std::set<s32> edges;
        for (s32 i = 0; i < stint.mFirst; i++)
        {
            edges.insert(stint.mPath[i]);
        }
        bot.KeepTo(edges);
        mKept = &bot;
        mPrefix = true;
        mGo = GoToNode(nav.Edges()[stint.mPath[stint.mFirst - 1]].mTo);
        return StartWhatComesNextInTheSameFrame(waiting);
    }
    return std::nullopt;
}

// The way goes on from its end with a running jump: to where that comes down, so that the run off the Scrab's floor
// and the jump are one move; or down by the run-up's jump.
std::optional<TaskStep> ScrabWaryTask::GoOnToWhereTheWayLeavesItsFloor(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32& cur = waiting.mCur;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    if (stint.mExit >= 0)
    {
        // (where the way goes on from its end with a running jump: to where that comes down, so that the run off the
        // Scrab's floor and the jump are one move with no stop between. The Scrabanian Temple's door 8: to 6434 and the
        // jump up to the lever's ledge from there, he slid on to the hoist at 6509 and was caught climbing.)
        s32 exitTo = stint.mExit;
        for (std::size_t i = 0; i + 1 < stint.mPath.size(); i++)
        {
            const NavEdge& next = nav.Edges()[stint.mPath[i + 1]];
            if (nav.Edges()[stint.mPath[i]].mTo == stint.mExit && next.mKind == EdgeKind::eRunJump)
            {
                exitTo = next.mTo;
            }
        }
        if (stint.mRunUp >= 0 && stint.mFirst == 0 && !entity && cur == stint.mRunUp)
        {
            const NavEdge& hopEdge = nav.Edges()[static_cast<std::size_t>(stint.mPath[0])];
            if (abe.mFacingLeft != hopEdge.mLeft)
            {
                return TaskStep::Do(Prim::Face(hopEdge.mLeft));
            }
            // (down by the run-up, the jump and the run after it as one, the way and the run button held through all of it)
            Prim jump = Prim::RunJump(nav.Nodes()[static_cast<std::size_t>(hopEdge.mFrom)].mX, hopEdge.mLeft);
            jump.mRunOut = true;
            bot.Log("down by a running jump from the run-up at " + std::to_string(nav.Nodes()[static_cast<std::size_t>(stint.mRunUp)].mX) + ", the run held through the landing");
            return TaskStep::Do(jump);
        }
        mGo = GoToNode(exitTo);
        return StartWhatComesNextInTheSameFrame(waiting);
    }
    return std::nullopt;
}

} // namespace BotAe

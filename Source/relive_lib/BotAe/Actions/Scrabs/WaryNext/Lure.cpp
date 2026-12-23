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

// How many screens the way changes, whether a Scrab is seen on the floor he lands on, and the Scrab known to be on it
// (not seen) with the place he would be on its screen.
std::optional<TaskStep> ScrabWaryTask::WorkOutWhatThereIsToSeeOfTheScrabsOnTheLongFloor(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];

    const NavNode& landing = nav.Nodes()[dropEdge.mTo];
    waiting.mScreenChanges = 0;
    s32& screenChanges = waiting.mScreenChanges;
    for (const s32 edge : stint.mPath)
    {
        screenChanges += nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mFrom].mX, nav.Nodes()[nav.Edges()[edge].mFrom].mY - 5) != nav.CameraOf(nav.Nodes()[nav.Edges()[edge].mTo].mX, nav.Nodes()[nav.Edges()[edge].mTo].mY - 5) ? 1 : 0;
    }
    waiting.mSeenAny = false;
    bool& seenAny = waiting.mSeenAny;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        seenAny = seenAny || (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == landing.mHalf && std::abs(scrab.mY - landing.mY) <= 30);
    }
    waiting.mKnown = nullptr;
    const Entity*& known = waiting.mKnown;
    waiting.mEntryX = -1;
    s32& entryX = waiting.mEntryX;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eScrab || e.mHalf != landing.mHalf || std::abs(e.mY2 - landing.mY) > 30 || world.ScrabOf(e.mId))
        {
            continue;
        }
        for (const std::pair<s32, s32>& at : stint.mAt)
        {
            if (nav.CameraOf(at.first, landing.mY - 5) == nav.CameraOf(e.CentreX(), e.mY2 - 5))
            {
                known = &e;
                entryX = at.first;
                break;
            }
        }
        if (known)
        {
            break;
        }
    }
    return std::nullopt;
}

// The way out along the floor and back to the ledge is found by the plain edges: the lure begins, out along the
// floor.
std::optional<TaskStep> ScrabWaryTask::StartTheLureWhenItIsWanted(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cur = waiting.mCur;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];
    const NavNode& landing = nav.Nodes()[dropEdge.mTo];
    s32& screenChanges = waiting.mScreenChanges;
    bool& seenAny = waiting.mSeenAny;
    const Entity*& known = waiting.mKnown;
    s32& entryX = waiting.mEntryX;

    if (WantsLure(screenChanges, stint.mFrames, seenAny, known != nullptr, nav.Nodes()[cur].mLine != landing.mLine, static_cast<s32>(mLure)))
    {
        const s32 entry = nav.NodeAt(entryX, landing.mY, landing.mHalf, 12);
        // (the way out and the way back, by the plain edges: what the lead's costs refuse near a Scrab is no bar here, it is not seen yet)
        const NavGraph::EdgeCost plainWay = [](const NavEdge& e) -> s32
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown ? std::max<s32>(1, e.mCost) : -1;
        };
        std::vector<s32> outPath;
        std::vector<s32> backPath;
        const bool ways = entry >= 0 && nav.FindPath(cur, [entry](s32 n)
                                                     { return n == entry; }, plainWay, outPath) &&
                          nav.FindPath(entry, [cur](s32 n)
                                       { return n == cur; }, plainWay, backPath);
        if (ways)
        {
            std::set<s32> keepLure(outPath.begin(), outPath.end());
            keepLure.insert(backPath.begin(), backPath.end());
            bot.KeepTo(keepLure);
            mKept = &bot;
            mLure = Lure::eOutAlongTheFloor;
            mLureRefuge = cur;
            mLureEntry = entry;
            mLureScrab = known->mId;
            bot.Log("the lure: out along the floor to " + std::to_string(entryX) + " for the Scrab to come on his screen, back to the ledge at " + std::to_string(nav.Nodes()[cur].mX));
            return StartWhatComesNextInTheSameFrame(waiting);
        }
    }
    return std::nullopt;
}

// AO: the lure first, when the Scrab of a long floor of several screens is not seen from the ledge but is known to be
// on it.
std::optional<TaskStep> ScrabWaryTask::DrawAScrabOnToHisScreenByALure(Waiting& waiting)
{
    const bool& drops = waiting.mDrops;

    // AO: the lure first, when no Scrab of the long floor is seen from the ledge
    if (drops && mLure == Lure::eNotBegun)
    {
        if (const std::optional<TaskStep> outcome = WorkOutWhatThereIsToSeeOfTheScrabsOnTheLongFloor(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = StartTheLureWhenItIsWanted(waiting))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

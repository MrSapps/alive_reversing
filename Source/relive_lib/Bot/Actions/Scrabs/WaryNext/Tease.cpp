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

namespace Bot {

// The hoist down off his ledge onto its floor, whichever way the stint itself goes down.
std::optional<TaskStep> ScrabWaryTask::FindTheHoistDownOntoItsFloor(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;

    // (the hoist down off his ledge onto its floor, whichever way the stint itself goes down)
    waiting.mHoist = nullptr;
    const NavEdge*& hoist = waiting.mHoist;
    for (s32 k = nav.Nodes()[cur].mFirstEdge; k < nav.Nodes()[cur].mFirstEdge + nav.Nodes()[cur].mEdgeCount; k++)
    {
        const NavEdge& e = nav.Edges()[k];
        hoist = e.mKind == EdgeKind::eHoistDown && hot[e.mTo] ? &e : hoist;
    }
    return std::nullopt;
}

// The Scrab to tease over: one on another line of the floor than the landing's, on the hoist's side of it, on the screen he is on. One on the
// landing's own line ends it (it kills on reach as it runs). One that is on no floor cell at all (in a jump, or off a screen over, the return's
// Scrabania temple 8: 5785,798 for the 486 frames he waited) is no one to go by, and is left out: it had ended the pick for all of them.
u32 ScrabWaryTask::ScrabToTeaseOver(const NavGraph& nav, const World& world, const NavNode& land, s32 dir, const AbeState& abe)
{
    u32 pick = 0;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        if (scrab.mPossessed || scrab.mFighting || scrab.mHalf != land.mHalf || std::abs(scrab.mY - land.mY) > 30)
        {
            continue;
        }
        const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        if (at < 0)
        {
            continue;
        }
        if (nav.Nodes()[static_cast<std::size_t>(at)].mLine == land.mLine)
        {
            return 0;
        }
        if (nav.CameraOf(scrab.mX, scrab.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5) && (scrab.mX - land.mX) * dir > 0)
        {
            pick = scrab.mId;
        }
    }
    return pick;
}

// A Scrab on his screen on another line of the floor than the one under the hang that has to come over: facing the
// hoist, hung from it, the tease begun.
std::optional<TaskStep> ScrabWaryTask::HangFromTheHoistWhenAScrabIsOnTheFloorAhead(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const NavEdge*& hoist = waiting.mHoist;

    if (hoist && stint.mTarget >= 0)
    {
        const NavEdge& first = *hoist;
        const NavNode& land = nav.Nodes()[first.mTo];
        const s32 dir = nav.Nodes()[stint.mTarget].mX < land.mX ? -1 : 1;
        // (a Scrab on his screen on another line of the floor than the one under the hang, whose way to it ends in a gap's jump:
        // it has to come over. With one on the line under him: never, it kills on reach as it runs: measured, the second hang.)
        const u32 teased = ScrabToTeaseOver(nav, world, land, dir, abe);
        const bool ahead = teased != 0;
        if (ahead)
        {
            if (abe.mFacingLeft != first.mLeft)
            {
                // (facing the hoist's way, not the stint's)
                mTeaseFace = true;
                return TaskStep::Do(Prim::Face(first.mLeft));
            }
            mTeaseFace = false;
            mTease = 1;
            mTeases++;
            mTeaseTries = 0;
            mTeaseY = land.mY;
            mTeaseId = teased;
            mTeaseHalf = land.mHalf;
            bot.Log("no moment with the Scrab on the floor ahead of him: hung from the ledge to draw it over to his side");
            TaskStep tease;
            if (TeaseStep(bot, tease))
            {
                return tease;
            }
        }
    }
    return std::nullopt;
}

// AO: no moment, with the Scrab on the floor ahead of him and a hoist down to it from where he waits: it is teased
// over to his side first.
std::optional<TaskStep> ScrabWaryTask::HangFromTheLedgeToTeaseTheScrabOver(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const bool& after = waiting.mAfter;
    const bool& enough = waiting.mEnough;
    bool& bitten = waiting.mBitten;

    // (AO: no moment, with the Scrab on the floor ahead of him and a hoist down to it from where he waits: it is teased over to his
    // side first, TeaseStep)
    if (!bot.IsAe() && !entity && mTease == 0 && mTeases < 3 && mWaits >= 40 && stint.mFirst == 0 && abe.Settled() && abe.mMove == Move::eIdle && !bitten && (after || !enough))
    {
        if (const std::optional<TaskStep> outcome = FindTheHoistDownOntoItsFloor(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = HangFromTheHoistWhenAScrabIsOnTheFloorAhead(waiting))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace Bot

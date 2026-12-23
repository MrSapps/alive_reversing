#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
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

#include "Beside.hpp"

namespace BotAe {

// The cells on either side that are clear of the doves, along four cells, and that he has a way to.
std::optional<TaskStep> RescueTask::FindTheCellsClearOfWhatHeCannotStandOn(Rescuing& r, Beside& beside)
{
    Leading& leading = *beside.mLeading;
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;
    const s32& node = leading.mNode;
    s32& other = leading.mOther;

    beside.mG = &bot.Nav();
    const NavGraph& g = *beside.mG;
    beside.mPcell = NavGraph::GridStep(portal->mHalf);
    const s32& pcell = beside.mPcell;
    const auto clearOf = [&g, portal, pcell](s32 n) -> s32
    {
        if (n < 0)
        {
            return -1;
        }
        const NavNode& at = g.Nodes()[n];
        const s32 dir = at.mX < portal->CentreX() ? -1 : 1;
        for (s32 k = 0; k <= 4; k++)
        {
            const s32 m = k == 0 ? n : g.NodeAt(at.mX + dir * k * pcell, at.mY, portal->mHalf, 10);
            if (m < 0 || g.Nodes()[m].mLine != at.mLine || g.Nodes()[m].mHazard || g.Nodes()[m].mTrapDoor >= 0)
            {
                break;
            }
            if (!Domain::AoDovesScared(g.Nodes()[m].mX, g.Nodes()[m].mY, portal->mX1, portal->mY2, portal->mHalf))
            {
                return m;
            }
        }
        return -1;
    };
    beside.mA = clearOf(node);
    s32& a = beside.mA;
    beside.mB = clearOf(other);
    s32& b = beside.mB;
    // (not a clear cell he has no way to at all: the portal's floor as far out of his reach as the Mudokon's own. The
    // Paramonian Temple's path 2, Secret A: the portal's ledge of 7642..7963,213 over his floor of 313; Domain's AoLeadByX)
    const auto noWay = [&g, &bot](s32 n)
    {
        std::vector<s32> way;
        return n >= 0 && bot.AbeNode() >= 0 && !g.FindPath(bot.AbeNode(), n, [](const NavEdge& e) -> s32
                                                            { return e.mCost; }, way);
    };
    a = noWay(a) ? -1 : a;
    b = noWay(b) ? -1 : b;
    return std::nullopt;
}

// Says where the cells are, the first few times.
std::optional<TaskStep> RescueTask::LogWhereTheSidesAreTheFirstFewTimes(Rescuing& r, Beside& beside)
{
    Leading& leading = *beside.mLeading;
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;
    const s32& node = leading.mNode;
    s32& other = leading.mOther;
    const NavGraph& g = *beside.mG;
    s32& a = beside.mA;
    s32& b = beside.mB;

    // (and with neither side clear along four cells: the nearest cell of the portal's floor on either side that is, with one
    // behind it for the one that follows. The Scrabanian Temple's path 6, floor 518..774, portal 576: led to 540 four times,
    // 36 from the portal, with 690..765 on the right free.)
    if (mPortalLogs++ < 6)
    {
        bot.Log("(AO portal lead: used from cell " + std::to_string(node) + " " + std::to_string(g.Nodes()[node].mX) + "," + std::to_string(g.Nodes()[node].mY) + ", other " +
                std::to_string(other) + (other >= 0 ? " " + std::to_string(g.Nodes()[other].mX) : std::string()) + ", portal " + std::to_string(portal->mX1) + ".." + std::to_string(portal->mX2) + "," +
                std::to_string(portal->mY2) + ", clear cells " + std::to_string(a) + " and " + std::to_string(b) + ")");
    }
    return std::nullopt;
}

// Whether neither side is clear.
std::optional<TaskStep> RescueTask::NoteWhetherNoCellOfItsFloorIsClear(Rescuing& r, Beside& beside)
{
    s32& a = beside.mA;
    s32& b = beside.mB;

    beside.mNoneOnItsFloor = a < 0 && b < 0;
    return std::nullopt;
}

// With neither side clear along four cells: the nearest cell of the portal's floor on either side that is, with one
// behind it for the one that follows.
std::optional<TaskStep> RescueTask::LookForTheNearestClearCellOnEitherSide(Rescuing& r, Beside& beside)
{
    Leading& leading = *beside.mLeading;
    const Entity*& portal = r.mPortal;
    const s32& node = leading.mNode;
    const NavGraph& g = *beside.mG;
    const s32& pcell = beside.mPcell;
    s32& a = beside.mA;
    s32& b = beside.mB;

    if (a < 0 && b < 0 && node >= 0)
    {
        // (the same floor first; with none of it clear, a floor above or below on the screen: the doves care for his height too)
        for (const s32 k : Domain::AoChantCells(g, portal->mX1, portal->CentreX(), portal->mY2, portal->mHalf))
        {
            const NavNode& c = g.Nodes()[static_cast<std::size_t>(k)];
            const s32 away = c.mX < portal->CentreX() ? -1 : 1;
            const s32 behind = g.NodeAt(c.mX + away * pcell, c.mY, portal->mHalf, 10);
            if (behind >= 0 && g.Nodes()[static_cast<std::size_t>(behind)].mLine == c.mLine)
            {
                a = k;
                break;
            }
        }
    }
    return std::nullopt;
}

// A clear cell on either side: led to it.
std::optional<TaskStep> RescueTask::LeadItToTheClearCellOnEitherSide(Rescuing& r, Beside& beside)
{
    Leading& leading = *beside.mLeading;
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;
    const s32& node = leading.mNode;
    s32& other = leading.mOther;
    s32& leadNode = leading.mLeadNode;
    const NavGraph& g = *beside.mG;
    s32& a = beside.mA;
    s32& b = beside.mB;

    if ((a >= 0 || b >= 0) && (a != node || b != other))
    {
        leadNode = a >= 0 ? a : b;
        other = a >= 0 ? b : -1;
        bot.Log("(AO: the portal's doves fly off within 75 of its left edge at " + std::to_string(portal->mX1) + ": led to " + std::to_string(g.Nodes()[leadNode].mX) +
                (other >= 0 ? " or " + std::to_string(g.Nodes()[other].mX) : std::string()) + " instead)");
    }
    return std::nullopt;
}

} // namespace BotAe

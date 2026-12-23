#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "DomainHelpers.hpp"

namespace Bot {

bool Domain::TurnedOnTheWay(const NavGraph& nav, const World& world, s32 mudX, s32 floorY, bool half, s32 edgeX, s32 sw, s32 value)
{
    static_cast<void>(nav);
    const s32 tall = half ? 30 : 60;
    const s32 now = world.Switch(sw) ? 1 : 0;
    for (const SweepAt& saw : world.mSweeps)
    {
        if (saw.mFlipSwitch != sw || saw.mHalf != half || !saw.mVertical || saw.mY1 > floorY || saw.mY2 + saw.mOffset / 256 < floorY - tall || saw.mX2 < std::min(mudX, edgeX) || saw.mX1 > std::max(mudX, edgeX))
        {
            continue;
        }
        // (its rest with the switch as the way wants it, and the other way)
        const s32 restNow = saw.mNextRest >= 0 ? saw.mNextRest : saw.mRest;
        const s32 restWanted = now == value ? restNow : saw.mFlipRest;
        const s32 restOther = now == value ? saw.mFlipRest : restNow;
        if (restWanted > 0 || restOther < 30)
        {
            continue;
        }
        // (a lever of that switch, or of a timer that turns it, on the floor between the saw and the edge)
        const s32 sawX = (saw.mX1 + saw.mX2) / 2;
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mHalf != half || lever.mSwitch <= 1 || lever.mOp != 2 || std::abs(lever.mY2 - floorY) > 30)
            {
                continue;
            }
            bool turns = lever.mSwitch == sw;
            for (const Entity& logic : world.mEntities)
            {
                turns = turns || (logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mInputs[0] == lever.mSwitch && logic.mSwitch == sw);
            }
            const s32 lx = lever.CentreX();
            if (turns && lx > std::min(sawX, edgeX) && lx < std::max(sawX, edgeX))
            {
                return true;
            }
        }
    }
    return false;
}

const Entity* Domain::SwitchLever(const World& world, s32 sw, bool half, s32* leverSwitch)
{
    if (sw <= 1)
    {
        return nullptr;
    }
    s32 via = sw;
    for (const Entity& logic : world.mEntities)
    {
        via = logic.mKind == EntityKind::eSwitchLogic && logic.mHoldOnly && logic.mSwitch == sw && logic.mInputs[0] > 1 ? logic.mInputs[0] : via;
    }
    for (s32 pass = 0; pass < 2; pass++)
    {
        const s32 want = pass == 0 ? sw : via;
        for (const Entity& e : pass == 1 && via == sw ? NoneOf<Entity>() : world.mEntities)
        {
            if ((e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == want && e.mOp == 2 && e.mHalf == half)
            {
                *leverSwitch = want;
                return &e;
            }
        }
    }
    return nullptr;
}

std::vector<s32> Domain::PulledFirst(const NavGraph& nav, const World& world, const Entity& lever)
{
    // Levers that open a door between them, where pulling them wakes Fleeches (each its own, or the door's
    // switch all of them): the one the door is quickest to get to from is pulled last, so that he is through it
    // before a Fleech has crawled to him. The switches the others set come first.
    std::vector<s32> first;
    const auto wakes = [&](s32 sw)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eFleech && !e.mGone && sw > 1 && e.mSwitch == sw)
            {
                return true;
            }
        }
        return false;
    };
    for (const Entity& logic : world.mEntities)
    {
        if (logic.mKind != EntityKind::eSwitchLogic || std::find(std::begin(logic.mInputs), std::end(logic.mInputs), lever.mSwitch) == std::end(logic.mInputs))
        {
            continue;
        }
        bool fleeches = wakes(logic.mSwitch);
        for (s32 input : logic.mInputs)
        {
            fleeches = fleeches || wakes(input);
        }
        s32 door = -1;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eDoor && f.mSwitch == logic.mSwitch && door < 0)
            {
                door = nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30);
            }
        }
        if (!fleeches || door < 0)
        {
            continue;
        }
        const NavGraph::EdgeCost any = [](const NavEdge& e)
        {
            return e.mCost;
        };
        // (the last is one of those that wake a Fleech, if any does: the others are done before those)
        bool anyWakes = false;
        for (s32 input : logic.mInputs)
        {
            anyWakes = anyWakes || wakes(input);
        }
        s32 best = 0;
        s32 bestCost = -1;
        // (how far each is from the door, for the order of the rest: the furthest first, a sweep towards the door)
        std::vector<std::pair<s32, s32>> costs;
        for (const Entity& other : world.mEntities)
        {
            if ((other.mKind != EntityKind::eLever && other.mKind != EntityKind::ePullRing) || std::find(std::begin(logic.mInputs), std::end(logic.mInputs), other.mSwitch) == std::end(logic.mInputs) || other.mSwitch <= 1 || (anyWakes && !wakes(other.mSwitch)))
            {
                continue;
            }
            const s32 at = UseNode(nav, other, nullptr);
            std::vector<s32> way;
            s32 cost = 0;
            bool found = at >= 0 && nav.FindPath(at, door, any, way, &cost);
            // (in frames as he really takes them with a Fleech after him: a drop off a ledge is quicker than
            // three cells of floor, which the planner's costs have the other way round)
            cost = 0;
            for (s32 edge : way)
            {
                const NavEdge& e = nav.Edges()[edge];
                const s32 drop = std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY);
                cost += e.mKind == EdgeKind::eWalk ? 9 : (e.mKind == EdgeKind::eFall ? 12 + drop / 10 : (e.mKind == EdgeKind::eHop ? 23 : e.mCost));
            }
            if (found)
            {
                costs.push_back({other.mSwitch, cost});
            }
            if (found && (bestCost < 0 || cost < bestCost))
            {
                bestCost = cost;
                best = other.mSwitch;
            }
        }
        // And what wakes none (the walkthrough: "pull the rings first, because the levers wake up the Fleeches")
        // before what wakes one
        if (wakes(lever.mSwitch))
        {
            for (s32 input : logic.mInputs)
            {
                if (input > 1 && input != lever.mSwitch && !wakes(input))
                {
                    Goap::AddOnce(first, input);
                }
            }
        }
        s32 own = -1;
        for (const std::pair<s32, s32>& c : costs)
        {
            own = c.first == lever.mSwitch ? c.second : own;
        }
        for (const std::pair<s32, s32>& c : costs)
        {
            if (own >= 0 && c.first != lever.mSwitch && c.second > own)
            {
                Goap::AddOnce(first, c.first);
            }
        }
        if (best == lever.mSwitch)
        {
            for (s32 input : logic.mInputs)
            {
                if (input > 1 && input != lever.mSwitch)
                {
                    Goap::AddOnce(first, input);
                }
            }
        }
    }
    return first;
}

bool Domain::LeverWalkOfSlig(const NavGraph& nav, const World& world, const DomainStep& st, s32 from, std::vector<s32>& cells)
{
    cells.clear();
    s32 at = from;
    s32 opened = 0;
    for (const u32 plusOne : {st.mOther, st.mLever2})
    {
        const Entity* lever = plusOne != 0 ? world.Find(plusOne - 1) : nullptr;
        if (plusOne == 0 || at < 0)
        {
            break;
        }
        const s32 use = lever && lever->mKind == EntityKind::eLever ? SligUseNode(nav, world, *lever, at, opened, false, nullptr) : -1;
        std::vector<s32> way;
        if (use < 0 || (use != at && !nav.FindPath(at, [use](s32 n)
                                                   { return n == use; },
                                                   SligWaysPastWalls(nav, world, false, opened), way)))
        {
            cells.clear();
            return false;
        }
        cells.push_back(at);
        for (const s32 e : way)
        {
            cells.push_back(nav.Edges()[static_cast<std::size_t>(e)].mTo);
        }
        at = use;
        opened = lever->mSwitch;
    }
    return !cells.empty();
}

s32 Domain::RingMudLever(const World& world, const Entity& mud)
{
    // (the one a cell in front of it, Mudokon::Brain_6_LeverUse)
    const s32 dir = mud.mOp == 1 ? -1 : 1;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch > 1 && lever.mHalf == mud.mHalf && std::abs(lever.mY2 - mud.mY2) <= 30 &&
            (lever.CentreX() - mud.CentreX()) * dir > 0 && std::abs(lever.CentreX() - mud.CentreX()) <= 2 * NavGraph::GridStep(mud.mHalf))
        {
            return lever.mSwitch;
        }
    }
    return 0;
}

bool Domain::CrawlerFor(const NavInput& in, const World& world, const Entity& button, s32* x)
{
    // (the ones about; and the ones of the map whose screen is not: they are where the map has them)
    for (const RockAt& crawler : world.mCrawlers)
    {
        if (crawler.mHalf == button.mHalf && std::abs(crawler.mY - button.mY2) <= 20 && FloorOpen(in, world, crawler.mX, button.CentreX(), crawler.mY, crawler.mHalf))
        {
            if (x)
            {
                *x = crawler.mX;
            }
            return true;
        }
    }
    if (world.mCrawlers.empty() && !world.mCrawlerMine)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eCrawler && !e.mGone && e.mHalf == button.mHalf && std::abs(e.mY2 - button.mY2) <= 20 && FloorOpen(in, world, e.CentreX(), button.CentreX(), button.mY2, e.mHalf))
            {
                if (x)
                {
                    *x = e.CentreX();
                }
                return true;
            }
        }
    }
    return false;
}

} // namespace Bot

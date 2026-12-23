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

namespace BotAe {

std::vector<ThrowSpot> Domain::ThrowSpots(const NavGraph& nav, s32 x, s32 y, bool half, const World* world)
{
    // Which throw to like when several hit: the ones that roll along the floor are in the air the shortest
    // time, and a throw from the mine's own floor needs no climb
    static const ThrowSpot::Kind kKinds[] = {ThrowSpot::eDown, ThrowSpot::eCrouched, ThrowSpot::eUp, ThrowSpot::eForward, ThrowSpot::eLob};
    const s32 scale = half ? 2 : 1;
    // The mine sits in the middle of its cell, on its floor
    const s32 mineNode = nav.NodeAt(x, y, half, 12);
    const s32 mineX = mineNode >= 0 ? nav.Nodes()[mineNode].mX : x;
    const s32 mineY = mineNode >= 0 ? nav.Nodes()[mineNode].mY : y;
    std::vector<ThrowSpot> spots;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (where a mine was is a place to stand once it is gone)
        // (nor where a drill comes by: a throw takes too long)
        // (AO: nor a cell by a screen's edge, which he can't stop in coming from inside the screen (GoToTask::CellGoal): the
        // stop slides him over onto the next screen. The Stock Yards' way back, path 3: the throw at the mines by the bird
        // portal from the left end of the ledge at 4336,697 took him over onto the Slig's screen, where it shot him.)
        if (n.mHalf != half || (n.mHazard && n.mClear < 0) || (n.mSweep >= 0 && (!world || world->SweepOver(n.mX, n.mY, n.mHalf))) ||
            (!nav.Input().mIsAe && nav.AtScreenEdge(static_cast<s32>(i))))
        {
            continue;
        }
        const s32 dy = (n.mY - mineY) * scale;
        const s32 dx = std::abs(n.mX - mineX) * scale;
        if (dx == 0 || dx > 450 || std::abs(dy) > 200)
        {
            continue;
        }
        // Not from inside the blast
        if (dx <= ThrowArc::kBlastX && std::abs(dy) <= ThrowArc::kBlastY)
        {
            continue;
        }
        // Crouching at the top of a hoist is climbing down it
        bool hoistTop = false;
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            hoistTop = hoistTop || nav.Edges()[e].mKind == EdgeKind::eHoistDown;
        }
        const s32 level = std::abs(dy) <= 10 ? 0 : (dy > 0 ? -1 : 1);
        const s32 cells = (dx + 12) / 25;
        for (std::size_t k = 0; k < sizeof(kKinds) / sizeof(kKinds[0]); k++)
        {
            const ThrowSpot::Kind kind = kKinds[k];
            // (under a low ceiling there is only the crouched throw)
            if ((n.mLow && kind != ThrowSpot::eCrouched) || (hoistTop && kind == ThrowSpot::eCrouched))
            {
                continue;
            }
            const ThrowArc::Point target{mineX, mineY};
            const ThrowArc::Flight flight = ThrowArc::Throw(nav, n.mX, n.mY, half, mineX < n.mX, kind, &target);
            const s32 hit = flight.mHit;
            if (hit < 0)
            {
                continue;
            }
            // (AO: nor from where the grenade's own blast reaches him, where it lies when it goes off)
            if (!nav.Input().mIsAe && !flight.mPoints.empty())
            {
                const ThrowArc::Point& end = flight.mPoints.back();
                if (std::abs(end.mX - n.mX) * scale <= ThrowArc::kGrenadeKillX && (n.mY - end.mY) * scale >= -ThrowArc::kGrenadeKillUp && (n.mY - end.mY) * scale <= ThrowArc::kGrenadeKillDown)
                {
                    continue;
                }
            }
            ThrowSpot spot;
            spot.mSure = flight.mSure;
            spot.mNode = static_cast<s32>(i);
            spot.mKind = kind;
            spot.mCells = cells;
            spot.mLevel = level;
            // (the ones that may miss last)
            spot.mOrder = (flight.mSure ? 0 : 100000) + (level == 0 ? 0 : 1000) + static_cast<s32>(k) * 100 + hit;
            if (n.mClear >= 0)
            {
                spot.mNeeds.push_back(nav.Input().mFeatures[n.mClear].mSwitch);
            }
            for (const NavNode& other : nav.Nodes())
            {
                // (nor another cell of the same mine: at half scale a mine is over two cells, and the rock that
                // gets to the nearer of them first has got to the mine. Bonewerkz' path 3: the one at 2584,91 was to
                // be gone before it could be thrown at, and there was no way out of the path.)
                if (other.mClear < 0 || other.mHalf != half || (other.mX == mineX && other.mY == mineY) ||
                    (mineNode >= 0 && nav.Nodes()[mineNode].mClear >= 0 && nav.Input().mFeatures[other.mClear].mSwitch == nav.Input().mFeatures[nav.Nodes()[mineNode].mClear].mSwitch))
                {
                    continue;
                }
                // Any blast on the screen knocks Abe over if he is standing (not crouched), and he falls on a mine
                // that is a cell or two from him (measured: Mines path 4, the first throw, one cell behind him)
                const s32 swNear = nav.Input().mFeatures[other.mClear].mSwitch;
                if (kind != ThrowSpot::eCrouched && std::abs(other.mX - n.mX) * scale <= 62 && std::abs(other.mY - n.mY) * scale <= 30 && std::find(spot.mNeeds.begin(), spot.mNeeds.end(), swNear) == spot.mNeeds.end())
                {
                    spot.mNeeds.push_back(swNear);
                }
                // A mine the rock gets to first takes it, and one by where he stands that the rock comes to at
                // all takes him with it: those have to be gone. (A blast sets no other mine off.)
                const s32 first = ThrowArc::HitFrame(flight, other.mX, other.mY, half, false);
                const bool nearHim = std::abs(other.mX - n.mX) * scale <= ThrowArc::kBlastX && std::abs(other.mY - n.mY) * scale <= ThrowArc::kBlastY;
                const s32 sw = nav.Input().mFeatures[other.mClear].mSwitch;
                if (first >= 0 && (first <= hit || nearHim) && std::find(spot.mNeeds.begin(), spot.mNeeds.end(), sw) == spot.mNeeds.end())
                {
                    spot.mNeeds.push_back(sw);
                }
            }
            // A slam door in the rock's way has to be open: shut it is a wall, eighty high, a cell wide
            for (const NavFeature& door : nav.Input().mFeatures)
            {
                if (door.mKind != FeatureKind::eBarrier || !door.mSolid || door.mHalf != half)
                {
                    continue;
                }
                const s32 left = door.mX1 - 5;
                const s32 right = door.mX1 + NavGraph::GridStep(half) + 5;
                const s32 top = door.mY2 - 88 / scale;
                const s32 bottom = door.mY2 + 6;
                bool through = false;
                for (s32 f = 0; f + 1 <= hit && f + 1 < static_cast<s32>(flight.mPoints.size()); f++)
                {
                    const ThrowArc::Point& a = flight.mPoints[f];
                    const ThrowArc::Point& b = flight.mPoints[f + 1];
                    through = through || (std::max(a.mX, b.mX) >= left && std::min(a.mX, b.mX) <= right && std::max(a.mY, b.mY) >= top && std::min(a.mY, b.mY) <= bottom);
                }
                if (through)
                {
                    spot.mOpen.push_back({door.mSwitch, door.mStartClosed ? 1 : 0});
                }
            }
            // (a crouched throw along the floor goes under a drill that is overhead)
            const s32 top = std::min(n.mY, mineY) - (level == 0 && kind == ThrowSpot::eCrouched ? 30 : 70) / scale;
            for (const Entity& drill : world ? world->mEntities : NoneOf<Entity>())
            {
                if (drill.mKind == EntityKind::eDrill && drill.mHalf == half && drill.mX1 <= std::max(n.mX, mineX) && drill.mX2 >= std::min(n.mX, mineX) && drill.mY1 <= std::max(n.mY, mineY) && drill.mY2 >= top)
                {
                    spot.mDrill = drill.mId;
                }
            }
            spots.push_back(spot);
        }
    }
    std::stable_sort(spots.begin(), spots.end(), [](const ThrowSpot& a, const ThrowSpot& b)
                     { return a.mOrder < b.mOrder; });
    return spots;
}

} // namespace BotAe

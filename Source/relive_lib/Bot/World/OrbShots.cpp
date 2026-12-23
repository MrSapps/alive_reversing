#include "WorldView.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../Moves/GoTo.hpp"
#include "../NavGraph.hpp"
#include "../ThrowArc.hpp"
#include <algorithm>
#include <cstdlib>

namespace Bot {

WorldView::GrenadeShot WorldView::BestShotAtTheOrb(u32 orb, Cell planFrom, const std::vector<Cell>& cellsWithNoWay) const
{
    const NavGraph& nav = Map();
    const World& world = mBot.GetWorld();
    const AbeState& abe = Abe();
    const Entity* thing = world.Find(orb);
    const std::vector<Domain::OrbTarget> targets = Domain::OrbTargets(nav.Input(), world, &nav);
    const std::vector<s32> regions = nav.Regions();
    const s32 want = planFrom >= 0 && planFrom < static_cast<s32>(regions.size()) ? regions[planFrom] : -1;
    GrenadeShot best;
    s32 bestScore = 0;
    for (const Domain::OrbTarget& target : targets)
    {
        if (target.mOrb != orb)
        {
            continue;
        }
        best.mIsForAMovingBomb = target.mBomb;
        best.mBombX = target.mBombX;
        best.mBombY = target.mBombY;
        for (const Domain::OrbShot& shot : target.mShots)
        {
            const Cell cell = nav.NodeAt(shot.mX, shot.mY, thing->mHalf, 12);
            if (cell < 0 || (want >= 0 && regions[cell] != want) || std::find(cellsWithNoWay.begin(), cellsWithNoWay.end(), cell) != cellsWithNoWay.end())
            {
                continue;
            }
            // (AO: not a cell at a screen's edge, where the next screen's camera takes him on over it, if there is another cell to throw from)
            const s32 x = nav.Nodes()[cell].mX;
            const s32 local = x - (x >= 0 ? x / 1024 : (x - 1023) / 1024) * 1024;
            const bool atEdge = target.mAvoidsAScreensEdge && (local < 256 || local > 624);
            const s32 score = (shot.mHidden ? 0 : 100000) + (atEdge ? 50000 : 0) + std::abs(shot.mX - abe.mX) + std::abs(shot.mY - abe.mY);
            if (!best.mFound || score < bestScore)
            {
                best.mFound = true;
                best.mCell = cell;
                best.mFacesLeft = shot.mFaceLeft;
                best.mKind = static_cast<s32>(shot.mKind);
                best.mHold = shot.mHold;
                best.mAtX = shot.mAtX;
                best.mAtY = shot.mAtY;
                bestScore = score;
            }
        }
    }
    return best;
}

// AO: the grenade goes off some 90 frames from the first press of throw (held, then thrown, then its flight), and a mine waits at its stopper
// 30 to 60. So the press is when it is to come to the stopper and be 15 frames into its wait as the grenade goes off.
bool WorldView::MovingBombIsInTimeForTheGrenade(const GrenadeShot& shot) const
{
    const World& world = mBot.GetWorld();
    const AbeState& abe = Abe();
    const BombCycle& bombs = mBot.GetBombCycle();
    const s32 fuse = ::Grenade::kExplodeCountdown;
    s32 arrive = -1;
    for (const BombCycle::Seen& bomb : world.mBombs)
    {
        bool wasThere = true;
        for (s32 t = 0; t <= 400 && arrive < 0; t++)
        {
            BombCycle::Box box;
            if (!bombs.At(bomb.mId, t, box))
            {
                break;
            }
            const bool there = std::abs((box.mX1 + box.mX2) / 2 - shot.mBombX) <= 10 && std::abs(box.mY2 - shot.mBombY) <= 14;
            // (a coming to it, not the stay it is in now: that ends before the grenade can be there)
            if (there && !wasThere && t >= fuse - 15)
            {
                arrive = t;
            }
            wasThere = there;
        }
    }
    // (and nothing comes to where he stands the while: his box as he throws reaches some 32 to a side)
    GoToTask::Body stance;
    stance.mX = abe.mX;
    stance.mY = abe.mY;
    stance.mHalf = abe.mHalfScale;
    stance.mBack = 32;
    stance.mFront = 32;
    stance.mUp = 55;
    bool isSafe = true;
    for (s32 t = 0; t <= fuse + 5 && isSafe; t++)
    {
        isSafe = !bombs.HitsAnyWait(stance.mHalf, t, GoToTask::BombBody(stance));
    }
    return !(arrive < 0 || arrive + 15 - fuse > 0 || !isSafe);
}

bool WorldView::StandsAtTheTopOfAHoistDown() const
{
    bool isHoistDown = false;
    for (const NavEdge& edge : Map().Edges())
    {
        isHoistDown = isHoistDown || (edge.mFrom == AbeCell() && edge.mKind == EdgeKind::eHoistDown);
    }
    return isHoistDown;
}

} // namespace Bot

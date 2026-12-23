#include "WorldView.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../NavGraph.hpp"

namespace Bot {

bool Threats::Any() const
{
    return mBackgroundSlig || mFlyingMine || mDrillOrSaw || mDrillOverhead;
}

WorldView::WorldView(const Bot& bot)
    : mBot(bot)
{
}

const AbeState& WorldView::Abe() const
{
    return mBot.Abe();
}

const NavGraph& WorldView::Map() const
{
    return mBot.Nav();
}

Cell WorldView::AbeCell() const
{
    return mBot.AbeNode();
}

const Entity* WorldView::Find(u32 id) const
{
    return mBot.GetWorld().Find(id);
}

std::vector<const Entity*> WorldView::Things(EntityKind kind) const
{
    std::vector<const Entity*> out;
    for (const Entity& e : mBot.GetWorld().mEntities)
    {
        if (e.mKind == kind && !e.mGone)
        {
            out.push_back(&e);
        }
    }
    return out;
}

s32 WorldView::Switch(s32 id) const
{
    return mBot.GetWorld().Switch(id);
}

s32 WorldView::Rocks() const
{
    return mBot.GetWorld().mRocks;
}

std::vector<Cell> WorldView::RockCells() const
{
    std::vector<Cell> cells;
    for (const RockAt& rock : mBot.GetWorld().mLooseRocks)
    {
        const Cell cell = Map().NodeAt(rock.mX, rock.mY, rock.mHalf, 12);
        const NavNode* node = cell >= 0 ? &Map().Nodes()[cell] : nullptr;
        if (node && !node->mHazard && !node->mRide && std::abs(node->mX - rock.mX) <= NavGraph::GridStep(rock.mHalf) / 2)
        {
            cells.push_back(cell);
        }
    }
    return cells;
}

DirectionalStandSpot WorldView::SpotOnSide(const Entity& thing, s32 side) const
{
    DirectionalStandSpot spot;
    spot.mCell = Domain::UseNode(Map(), thing, &spot.mFaceLeft, side);
    return spot;
}

std::vector<DirectionalStandSpot> WorldView::SpotsToUse(const Entity& thing) const
{
    std::vector<DirectionalStandSpot> spots;
    for (const s32 side : {-1, 1})
    {
        const DirectionalStandSpot spot = SpotOnSide(thing, side);
        if (spot.mCell >= 0 && (spots.empty() || spots.front().mCell != spot.mCell))
        {
            spots.push_back(spot);
        }
    }
    return spots;
}

s32 WorldView::ValueAfterUse(const Entity& thing) const
{
    if (thing.mOp == 2)
    {
        return Switch(thing.mSwitch) != 0 ? 0 : 1;
    }
    return thing.mOp == 0 ? 1 : 0;
}

bool WorldView::FleechAwake() const
{
    return !mBot.GetWorld().mFleechesAwake.empty();
}

bool WorldView::GatePlateOn(Cell cell) const
{
    for (const Entity& plate : mBot.GetWorld().mEntities)
    {
        if (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mOp == 2 && plate.mSwitch > 1 && Map().NodeAt(plate.CentreX(), plate.mY2, plate.mHalf, 30) == cell)
        {
            return true;
        }
    }
    return false;
}

bool WorldView::GateGone(s32 sw) const
{
    return mBot.GetWorld().mGatesGone.count(sw) != 0;
}

bool WorldView::SetsSomethingGoing(const Entity& thing) const
{
    const s32 sw = thing.mSwitch;
    for (const Entity& e : mBot.GetWorld().mEntities)
    {
        const bool drill = e.mKind == EntityKind::eDrill && e.mSwitch == sw;
        const bool slig = e.mKind == EntityKind::eSlig && e.mSwitch == sw && sw > 1;
        const bool clock = e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] == sw && e.mInputs[5] > 0;
        if (drill || slig || clock)
        {
            return true;
        }
    }
    for (const NavFeature& f : Map().Input().mFeatures)
    {
        if ((f.mKind == FeatureKind::eFlyingMine && f.mA > 1 && f.mA == sw) || (f.mKind == FeatureKind::eLiftStop && f.mSwitch == sw))
        {
            return true;
        }
    }
    return false;
}

Threats WorldView::ThreatsAt(Cell cell) const
{
    const World& world = mBot.GetWorld();
    Threats threats;
    for (const SligAt& slig : world.mSligs)
    {
        threats.mBackgroundSlig = threats.mBackgroundSlig || slig.mZShoot;
    }
    for (const Entity& e : world.mEntities)
    {
        threats.mBackgroundSlig = threats.mBackgroundSlig || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf && e.mInputs[7] == 1);
    }
    threats.mFlyingMine = mBot.GetBombCycle().Any();
    threats.mDrillOrSaw = !world.mSweeps.empty();
    threats.mDrillOverhead = cell >= 0 && Map().Nodes()[cell].mSweepHigh >= 0;
    return threats;
}

} // namespace Bot

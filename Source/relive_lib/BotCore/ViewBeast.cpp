#include "View.hpp"
#include "Ride.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/World.hpp"
#include "../Bot/World/GameSide.hpp"
#include <cstdlib>

// What the game says of the beast he rides (AO's Elum), read from the world.
namespace BotCore {

static const s32 kOnTheSpot = 2; // the game: he gets on within two pixels of it (Abe::TryMountElum)

// The cell it stands in, alive in this path (-1: there is none here)
static Cell CellOfBeast(const Bot::World& world, const Bot::NavGraph& map)
{
    const Bot::World::MountAt& beast = world.mMount;
    if (!beast.mLive || beast.mPath != map.Input().mPath)
    {
        return -1;
    }
    return Ride::Under(map, beast.mX, beast.mY, false);
}

// It has come when it is where a way can find it: on it, or with it in a cell of the map (a bell makes it off his screen, and it comes down from there)
static bool HasCome(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map)
{
    return world.mMount.mLive && world.mMount.mPath == map.Input().mPath && (abe.mRiding || CellOfBeast(world, map) >= 0);
}

bool Beast::ComesTo(const Bot::NavGraph& map, Cell cell) const
{
    if (mCell < 0 || cell < 0)
    {
        return false;
    }
    if (mComesFrom != mCell)
    {
        mComesFrom = mCell;
        mComes.assign(map.Nodes().size(), false);
        std::vector<Cell> open = {mCell};
        mComes[static_cast<std::size_t>(mCell)] = true;
        while (!open.empty())
        {
            const Cell at = open.back();
            open.pop_back();
            for (const Bot::NavEdge& edge : map.Edges())
            {
                if (edge.mFrom == at && (edge.mKind == Bot::EdgeKind::eWalk || edge.mKind == Bot::EdgeKind::eFall) && !mComes[static_cast<std::size_t>(edge.mTo)])
                {
                    mComes[static_cast<std::size_t>(edge.mTo)] = true;
                    open.push_back(edge.mTo);
                }
            }
        }
    }
    // (it listens on the screen it stands on only: Elum::Brain_0_WithoutAbe, Is_In_Current_Camera)
    const std::vector<Bot::NavNode>& nodes = map.Nodes();
    const Bot::NavNode& to = nodes[static_cast<std::size_t>(cell)];
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(mCell)];
    return mComes[static_cast<std::size_t>(cell)] && map.CameraOf(to.mX, to.mY) == map.CameraOf(its.mX, its.mY);
}

// Where it stands, and while there is none the bells that bring one (BellHammer: rung, it makes the beast if the game has none)
void View::NoteBeast(const Bot::World& world, const Bot::AbeState& abe)
{
    mBeast.mCell = abe.mRiding || world.mMount.mRidden ? -1 : CellOfBeast(world, mMap);
    mBeast.mOnRails = world.mMount.mOnRails;
    mBeast.mX = world.mMount.mX;
    mBeast.mY = world.mMount.mY;
    if (mBeast.mOnRails && mBeast.mCell >= 0)
    {
        mPlaces.push_back({PlaceKind::eMount, 0});
        Put(In(Who::Abe(), {PlaceKind::eMount, 0}).mKey, mBeast.mCell == CellOf(Who::Abe()) ? 1 : 0);
    }
    Put(InWell().mKey, abe.mThrough == Bot::Through::eWell ? 1 : 0);
    Put(BeastCame().mKey, HasCome(world, abe, mMap) ? 1 : 0);
    Put(BeastEats().mKey, world.mMount.mEating ? 1 : 0);
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eHoney && !e.mGone && world.mMount.mLive && world.mMount.mPath == mMap.Input().mPath && !world.mMount.mStung)
        {
            mBeast.mHoneys.push_back({NumberOfGuid(e.mGuid), mMap.NodeAt(e.CentreX(), e.mY2, e.mHalf)});
        }
        if (e.mKind == Bot::EntityKind::eMountBell && !world.mMount.mLive)
        {
            mBeast.mBells.push_back({e.mGuid, e.mSwitch});
        }
    }
}

// It stands and listens: only then does it hear a word or let him on (not on its way to him, not at the honey)
bool View::LiveBeast(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    if (fact == BeastCame())
    {
        return HasCome(world, abe, map);
    }
    if (fact.mKey == HoldsBeast(0).mKey)
    {
        const u32 held = world.mHeldBeast.mId;
        return static_cast<u32>(fact.mValue) == held && (held == 0 || world.mHeldBeast.mStands);
    }
    if (fact.mKey == BeastReaches(0, false).mKey)
    {
        const s32 x = fact.mValue / 2; // packing: BeastReaches
        return world.mHeldBeast.mId != 0 && (fact.mValue % 2 != 0 ? world.mHeldBeast.mX <= x : world.mHeldBeast.mX >= x);
    }
    if (fact.mKey == HeReaches(0, false).mKey)
    {
        return abe.mValid && (fact.mValue % 2 != 0 ? abe.mX <= fact.mValue / 2 : abe.mX >= fact.mValue / 2); // packing: HeReaches
    }
    if (fact == BeastEats())
    {
        return world.mMount.mEating;
    }
    if (fact == BeastFreed())
    {
        return world.mMount.mStung && world.mMount.mIdle && !world.mMount.mEating;
    }
    if (fact == BeastStays())
    {
        return world.mMount.mStays;
    }
    if (fact == HeStands())
    {
        return abe.mValid && abe.mMove == Bot::Move::eIdle;
    }
    // (on it, he gets off when it stands: the down key is taken in its idle only, Abe::Motion_103_ElumIdle)
    if (fact.mKey == RidesStill().mKey)
    {
        const Bot::World::MountAt& ridden = world.mMount;
        const bool stands = abe.mValid && ((abe.mRiding && abe.mMove == Bot::Move::eIdle) || (ridden.mRidden && ridden.mIdle));
        return stands && (fact == RidesStill() || fact == RidesStillAt(ridden.mX, ridden.mY));
    }
    const Bot::World::MountAt& beast = world.mMount;
    const Cell cell = CellOfBeast(world, map);
    if (!abe.mValid || abe.mRiding || cell < 0 || beast.mEating || !beast.mIdle)
    {
        return false;
    }
    if (fact == BeastBy())
    {
        return map.CameraOf(beast.mX, beast.mY) == map.CameraOf(abe.mX, abe.mY);
    }
    // (and he stands too: the up key is taken in his idle only)
    return cell == fact.mValue - 1 && abe.mMove == Bot::Move::eIdle && std::abs(beast.mX - abe.mX) <= kOnTheSpot && std::abs(beast.mY - abe.mY) <= kOnTheSpot;
}

} // namespace BotCore

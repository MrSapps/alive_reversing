#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "../Moves/Ride.hpp"
#include "GameView.hpp"
#include "World.hpp"
#include "GameSide.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>

// What the game says of the beast he rides (AO's Elum), read from the world.
namespace BotCore {

static const s32 kOnTheSpot = 2; // the game: he gets on within two pixels of it (Abe::TryMountElum)

// Alive in this path, wherever it is
static bool Lives(const Bot::World& world, const Bot::NavGraph& map)
{
    return world.mMount.mLive && world.mMount.mPath == map.Input().mPath;
}

// The cell it stands in, alive in this path (-1: there is none here)
static Cell CellOfBeast(const Bot::World& world, const Bot::NavGraph& map)
{
    return Lives(world, map) ? Ride::Under(map, world.mMount.mX, world.mMount.mY, false) : -1;
}

// It has come when it is where a way can find it: on it, or with it in a cell of the map (a bell makes it off his screen, and it comes down from there)
static bool HasCome(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map)
{
    return Lives(world, map) && (abe.mRiding || CellOfBeast(world, map) >= 0);
}

// The beast could carry him to that cell, and from there on foot some way out of the path only lacks the beast. (A way out is two in the map, that of who walks and that
// of who rides: only where neither can be had from there does it want the beast)
static bool WouldMissIt(const WorldView& view, Cell rides, Cell to)
{
    const Bot::NavGraph& map = view.Map();
    if (map.Nodes()[static_cast<std::size_t>(to)].mRide || view.WayEdges(rides, to).empty())
    {
        return false;
    }
    std::map<s32, std::vector<Cell>> outs; // by the thing in the path the way out is
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const std::vector<Cell> cells = view.CellsOf({PlaceKind::eExit, static_cast<u32>(i)});
        std::vector<Cell>& out = outs[map.Exits()[i].mFeature];
        out.insert(out.end(), cells.begin(), cells.end());
    }
    return std::any_of(outs.begin(), outs.end(), [&view, to](const std::pair<const s32, std::vector<Cell>>& out) { return view.WayWantsTheBeast(to, out.second); });
}

void Beast::AgainOnFoot(const WorldView& view, Cell from, std::vector<std::pair<s32, Cell>>& ways)
{
    const std::size_t all = from >= 0 && view.Map().Nodes()[static_cast<std::size_t>(from)].mRide ? ways.size() : 0;
    for (std::size_t i = 0; i < all; i++)
    {
        const std::pair<s32, Cell> way = ways[i];
        if (WouldMissIt(view, from, way.second))
        {
            ways.push_back(way);
        }
    }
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
void WorldView::NoteBeast(const Bot::World& world, const Bot::AbeState& abe)
{
    mBeast.mCell = abe.mRiding || world.mMount.mRidden ? -1 : CellOfBeast(world, mMap);
    mBeast.mLives = Lives(world, mMap);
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
        if (e.mKind == Bot::EntityKind::eHoney && !e.mGone && Lives(world, mMap) && !world.mMount.mStung)
        {
            mBeast.mHoneys.push_back({NumberOfGuid(e.mGuid), mMap.NodeAt(e.CentreX(), e.mY2, e.mHalf)});
        }
        if (e.mKind == Bot::EntityKind::eMountBell && !world.mMount.mLive)
        {
            mBeast.mBells.push_back({e.mGuid, e.mSwitch});
        }
    }
}

// The cell of the first floor under a place in the air (-1: none)
static Cell FloorUnder(const Bot::NavGraph& map, s32 x, s32 y, bool half)
{
    const std::vector<Bot::NavNode>& nodes = map.Nodes();
    Cell best = -1;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& n = nodes[i];
        const bool under = !n.mRide && n.mHalf == half && n.mY > y && std::abs(n.mX - x) * 2 <= Bot::NavGraph::GridStep(half);
        best = under && (best < 0 || n.mY < nodes[static_cast<std::size_t>(best)].mY) ? static_cast<Cell>(i) : best;
    }
    return best;
}

// One he can take hangs in its web until the web's switch is on, then comes down by itself on to the first floor under it, however far (Paramite::Brain_3_SurpriseWeb)
void NoteItsWeb(const Bot::NavGraph& map, const Bot::Entity& e, const Bot::ParamiteAt* now, Hunter& hunter)
{
    const s32 x = now ? now->mX : (e.mX1 + e.mX2) / 2;
    const s32 y = now ? now->mY : e.mY2;
    if (e.mInputs[0] != 0 && e.mInputs[1] != 0 && map.NodeAt(x, y, e.mHalf) < 0)
    {
        hunter.mComesDownBy = e.mInputs[1];
        hunter.mCell = FloorUnder(map, x, y, e.mHalf);
    }
}

// The game has that Paramite on a floor
static bool IsDown(const Bot::World& world, const Bot::NavGraph& map, u32 id)
{
    return std::any_of(world.mParamites.begin(), world.mParamites.end(), [&](const Bot::ParamiteAt& p) { return p.mId == id && map.NodeAt(p.mX, p.mY, p.mHalf) >= 0; });
}

// It stands and listens: only then does it hear a word or let him on (not on its way to him, not at the honey)
bool WorldView::LiveBeast(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    if (fact == BeastCame() || fact == BeastLives())
    {
        return fact == BeastLives() ? Lives(world, map) : HasCome(world, abe, map);
    }
    if (fact.mKey == HoldsBeast(0).mKey)
    {
        const u32 held = world.mHeldBeast.mId;
        return static_cast<u32>(fact.mValue) == held && (held == 0 || world.mHeldBeast.mStands);
    }
    if (fact == BeastIsCharged() || fact.mKey == BeastIsDown(0).mKey)
    {
        return fact == BeastIsCharged() ? world.mHeldBeast.mId != 0 && world.mHeldBeast.mCharged : IsDown(world, map, static_cast<u32>(fact.mValue));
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

// The cells of its screen from which the chant takes this one and no other (Abe::FindObjectToPossess: the nearest to him). None of them where an orb of that screen is
// still there (Hunter::mOrbWatches): nothing is taken from that screen, and he does not go there for it
std::vector<Cell> WorldView::WhereItIsTheNearest(u32 beast, const std::vector<Cell>& cells) const
{
    const std::vector<Bot::NavNode>& nodes = mMap.Nodes();
    const auto its = std::find_if(mHunters.begin(), mHunters.end(), [beast](const Hunter& h) { return h.mId == beast; });
    if (its->mOrbWatches)
    {
        return {};
    }
    const auto away = [&nodes](Cell from, Cell to) {
        const s64 x = nodes[static_cast<std::size_t>(from)].mX - nodes[static_cast<std::size_t>(to)].mX;
        const s64 y = nodes[static_cast<std::size_t>(from)].mY - nodes[static_cast<std::size_t>(to)].mY;
        return x * x + y * y;
    };
    std::vector<Cell> nearest;
    std::copy_if(cells.begin(), cells.end(), std::back_inserter(nearest), [&](Cell cell) {
        return std::none_of(mHunters.begin(), mHunters.end(), [&](const Hunter& other) {
            return other.mId != beast && other.mCanBeTaken && other.mCell >= 0 && ScreenOfCell(other.mCell) == ScreenOfCell(its->mCell) && away(cell, other.mCell) < away(cell, its->mCell);
        });
    });
    return nearest.empty() ? cells : nearest;
}

} // namespace BotCore

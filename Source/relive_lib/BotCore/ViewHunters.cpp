#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/World.hpp"
#include <algorithm>

// The Scrabs and the Slogs of the path. Where each is and whether it is after somebody the game says; what it sees and how it runs is nobody's to reckon.
namespace BotCore {

static const Bot::ScrabAt* ScrabNow(const Bot::World& world, u32 id)
{
    const auto it = std::find_if(world.mScrabs.begin(), world.mScrabs.end(), [id](const Bot::ScrabAt& scrab) { return scrab.mId == id; });
    return it == world.mScrabs.end() ? nullptr : &*it;
}

// (one that is dead, or that the game has not made, is after nobody)
static bool HuntsNow(const Bot::World& world, const Bot::Entity& hunter)
{
    if (hunter.mKind == Bot::EntityKind::eScrab)
    {
        const Bot::ScrabAt* scrab = ScrabNow(world, hunter.mId);
        return scrab && scrab->mChasing;
    }
    return hunter.mLive && !hunter.mGone && hunter.mState == 1; // (the world's mark of a Slog that is after him)
}

// The cell it is in, else the nearest of its level on its screen: one that waits beyond the last cell of a floor, at the screen's edge, hunts all the same
static Cell CellOfHunter(const Bot::NavGraph& map, s32 x, s32 y, bool half)
{
    const std::vector<Bot::NavNode>& nodes = map.Nodes();
    Cell best = map.NodeAt(x, y, half);
    for (std::size_t i = 0; map.NodeAt(x, y, half) < 0 && i < nodes.size(); i++)
    {
        const Bot::NavNode& n = nodes[i];
        const bool there = !n.mRide && n.mHalf == half && std::abs(n.mY - y) < Bot::NavGraph::GridStep(half) && map.CameraOf(n.mX, n.mY) == map.CameraOf(x, y);
        if (there && (best < 0 || std::abs(n.mX - x) < std::abs(nodes[static_cast<std::size_t>(best)].mX - x)))
        {
            best = static_cast<Cell>(i);
        }
    }
    return best;
}

bool View::LiveHunter(const Bot::World& world, const Fact& fact)
{
    const Bot::Entity* scrab = EntityOf(world, Bot::EntityKind::eScrab, IdOf(fact));
    const Bot::Entity* hunter = scrab ? scrab : EntityOf(world, Bot::EntityKind::eSlog, IdOf(fact));
    return (hunter && HuntsNow(world, *hunter)) == (fact.mValue != 0);
}

void View::NoteHunters(const Bot::World& world)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        if ((e.mKind != Bot::EntityKind::eScrab && e.mKind != Bot::EntityKind::eSlog) || e.mGone)
        {
            continue;
        }
        const Bot::ScrabAt* scrab = ScrabNow(world, e.mId);
        Hunter hunter;
        hunter.mId = e.mId;
        hunter.mGuid = e.mGuid;
        hunter.mCell = scrab ? mMap.NodeAt(scrab->mX, scrab->mY, scrab->mHalf) : CellOfHunter(mMap, (e.mX1 + e.mX2) / 2, e.mY2, e.mHalf);
        mHunters.push_back(hunter);
        Put(Hunts(e.mId).mKey, HuntsNow(world, e) ? 1 : 0);
    }
}

} // namespace BotCore

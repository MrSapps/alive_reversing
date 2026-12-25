#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/World.hpp"
#include <algorithm>

// The Scrabs, the Slogs and the Paramites of the path. Where each is and whether it is after somebody the game says; what it sees and how it runs is nobody's to reckon.
namespace BotCore {

static const Bot::ScrabAt* ScrabNow(const Bot::World& world, u32 id)
{
    const auto it = std::find_if(world.mScrabs.begin(), world.mScrabs.end(), [id](const Bot::ScrabAt& scrab) { return scrab.mId == id; });
    return it == world.mScrabs.end() ? nullptr : &*it;
}

static const Bot::ParamiteAt* ParamiteNow(const Bot::World& world, u32 id)
{
    const auto it = std::find_if(world.mParamites.begin(), world.mParamites.end(), [id](const Bot::ParamiteAt& paramite) { return paramite.mId == id; });
    return it == world.mParamites.end() ? nullptr : &*it;
}

// (one that is dead, or that the game has not made, is after nobody)
static bool HuntsNow(const Bot::World& world, const Bot::Entity& hunter)
{
    if (hunter.mKind == Bot::EntityKind::eScrab)
    {
        const Bot::ScrabAt* scrab = ScrabNow(world, hunter.mId);
        return scrab && scrab->mChasing;
    }
    if (hunter.mKind == Bot::EntityKind::eParamite)
    {
        const Bot::ParamiteAt* paramite = ParamiteNow(world, hunter.mId);
        return paramite && paramite->mChasing;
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
    if (fact == Eats(IdOf(fact)))
    {
        const Bot::ParamiteAt* paramite = ParamiteNow(world, IdOf(fact));
        return paramite && paramite->mEating;
    }
    const Bot::Entity* hunter = nullptr;
    for (const Bot::EntityKind kind : {Bot::EntityKind::eScrab, Bot::EntityKind::eSlog, Bot::EntityKind::eParamite})
    {
        hunter = hunter ? hunter : EntityOf(world, kind, IdOf(fact));
    }
    return (hunter && HuntsNow(world, *hunter)) == (fact.mValue != 0);
}

s32 View::ScreenOfCreature(const Guid& creature) const
{
    const auto slig = std::find_if(mSligs.begin(), mSligs.end(), [&creature](const Sligger& s) { return s.mAlive && s.mGuid == creature; });
    const auto hunter = std::find_if(mHunters.begin(), mHunters.end(), [&creature](const Hunter& h) { return h.mCell >= 0 && h.mGuid == creature; });
    if (hunter == mHunters.end())
    {
        return slig == mSligs.end() ? -1 : slig->mCamera;
    }
    const Bot::NavNode& at = mMap.Nodes()[static_cast<std::size_t>(hunter->mCell)];
    return mMap.CameraOf(at.mX, at.mY);
}

void View::NoteHunters(const Bot::World& world)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        const bool eatsMeat = e.mKind == Bot::EntityKind::eParamite;
        if (e.mKind != Bot::EntityKind::eScrab && e.mKind != Bot::EntityKind::eSlog && !eatsMeat)
        {
            continue;
        }
        Put(Dead(e.mId).mKey, e.mGone ? 1 : 0); // (a shot's proof)
        if (e.mGone)
        {
            continue;
        }
        const Bot::ScrabAt* scrab = ScrabNow(world, e.mId);
        Hunter hunter;
        hunter.mId = e.mId;
        hunter.mGuid = e.mGuid;
        hunter.mCell = scrab ? mMap.NodeAt(scrab->mX, scrab->mY, scrab->mHalf) : e.mLive && e.mLiveY != 0 ? CellOfHunter(mMap, e.mLiveX, e.mLiveY, e.mHalf) : CellOfHunter(mMap, (e.mX1 + e.mX2) / 2, e.mY2, e.mHalf);
        if (const Bot::ParamiteAt* paramite = eatsMeat ? ParamiteNow(world, e.mId) : nullptr)
        {
            hunter.mCell = CellOfHunter(mMap, paramite->mX, paramite->mY, paramite->mHalf);
        }
        hunter.mEatsMeat = eatsMeat;
        mHunters.push_back(hunter);
        Put(Hunts(e.mId).mKey, eatsMeat && LiveHunter(world, Eats(e.mId)) ? Eats(e.mId).mValue : HuntsNow(world, e) ? 1 : 0);
    }
}

} // namespace BotCore

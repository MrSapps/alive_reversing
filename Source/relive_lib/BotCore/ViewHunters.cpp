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
        hunter.mCell = scrab ? mMap.NodeAt(scrab->mX, scrab->mY, scrab->mHalf) : mMap.NodeAt((e.mX1 + e.mX2) / 2, e.mY2, e.mHalf);
        mHunters.push_back(hunter);
        Put(Hunts(e.mId).mKey, HuntsNow(world, e) ? 1 : 0);
    }
}

} // namespace BotCore

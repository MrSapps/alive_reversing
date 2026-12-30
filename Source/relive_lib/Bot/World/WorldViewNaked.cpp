#include "WorldView.hpp"
#include "World.hpp"
#include "WorldViewPlaces.hpp"

namespace BotCore {

void WorldView::NoteNaked(const Bot::World& world, const Bot::NavGraph& map, const Bot::AbeState& abe)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eNakedButton)
        {
            NoteLever(world, map, e);
            mNaked.mButtons.push_back(mLevers.back());
            mLevers.pop_back();
        }
        if (e.mKind == Bot::EntityKind::eNakedSlig)
        {
            Put(Dead(e.mId).mKey, e.mGone ? 1 : 0);
        }
        if (e.mKind == Bot::EntityKind::eNakedSlig && !e.mGone)
        {
            NakedHere::One one;
            one.mId = e.mId;
            one.mX = e.mLive ? e.mLiveX : e.CentreX();
            one.mY = e.mLive ? e.mLiveY : e.mY2;
            one.mScreen = map.CameraOf(one.mX, one.mY);
            for (const Bot::Entity& orb : world.mEntities)
            {
                IsOrb(orb) && !OrbGone(world, abe, orb) && map.CameraOf(orb.CentreX(), orb.mY2) == one.mScreen ? one.mOrbs.push_back(orb.mId) : void();
            }
            mNaked.mAll.push_back(one);
        }
    }
}

} // namespace BotCore

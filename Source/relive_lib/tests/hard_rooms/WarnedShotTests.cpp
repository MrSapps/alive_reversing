#include "Rooms.hpp"
#include "Bot/AbeState.hpp"
#include "Bot/World.hpp"
#include "BotCore/Actions/Shoot.hpp"

// A Mudokon that has died lies there for a while: the game has its object still, with no health. It is in nobody's line of fire, and nothing waits for it to duck (Stockyards 2, where a
// shot was given up because two dead ones did not)
TEST(BotCoreWarnedShot, TheDeadAreNotAlive)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    NavGraph map;
    map.Build(in);
    for (const bool dead : {false, true})
    {
        World world;
        Entity mud = MakeEntity(EntityKind::eMudokon, 7, 390, 140, 410, 160);
        mud.mLive = true;
        mud.mLiveX = 400;
        mud.mLiveY = 160;
        mud.mAct = dead ? MudDoing::eDead : MudDoing::eOther;
        world.mEntities.push_back(mud);
        const BotCore::View view(world, AbeState(), map);
        ASSERT_EQ(view.Mudokons().size(), 1u);
        EXPECT_EQ(view.Mudokons()[0].mAlive, !dead);
    }
}

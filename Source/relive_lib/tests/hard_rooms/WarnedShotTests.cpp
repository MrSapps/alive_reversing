#include "Rooms.hpp"
#include "Bot/World/AbeState.hpp"
#include "Bot/World/World.hpp"
#include "Bot/Actions/Sligs/Shoot.hpp"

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
        const BotCore::WorldView view(world, AbeState(), map);
        ASSERT_EQ(view.Mudokons().size(), 1u);
        EXPECT_EQ(view.Mudokons()[0].mAlive, !dead);
    }
}

// Two Sligs one behind the other, and a Mudokon before them: the one shot after the "look out" kills the first, and the line waited for the second (the way back through Rupture Farms,
// path 16). The last way holds the key until that one is dead. It lets it go as soon as the Mudokon gets up
TEST(BotCoreWarnedShot, TheKeyIsHeldWhileThoseInTheWayAreDown)
{
    NavInput in;
    in.mLines.push_back(Line(250, 160, 610, 160, 0));
    NavGraph map;
    map.Build(in);
    BotCore::WorldView view(map);
    BotCore::Sligger held;
    held.mId = 2000;
    held.mAlive = held.mHeld = held.mAwake = true;
    held.mCell = held.mFloorCell = map.NodeAt(600, 160, false);
    BotCore::Sligger target;
    target.mId = 1005;
    target.mAlive = target.mAwake = true;
    target.mCell = target.mFloorCell = map.NodeAt(300, 160, false);
    view.Add(held);
    view.Add(target);
    view.Add(MudokonAt(540, map.NodeAt(450, 160, false)));
    view.NoteDrops();
    view.SetTrue(BotCore::At(BotCore::Who::Slig(2000), held.mCell));
    view.Refresh();
    const BotCore::Lines lines = BotCore::Shoot(2000, 1005, 0).InputToPerform(view);
    ASSERT_EQ(lines.size(), 3u);
    const auto holds = [](const BotCore::Line& line) { return std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil; }); };
    EXPECT_EQ(holds(lines[0]), lines[0].end()); // (first the one shot, as before, then the one without a word)
    EXPECT_EQ(holds(lines[1]), lines[1].end());
    const auto hold = holds(lines[2]);
    ASSERT_NE(hold, lines[2].end());
    EXPECT_EQ(hold->mFact, BotCore::Dead(1005));
    EXPECT_EQ(hold->mWhile, (BotCore::Facts{BotCore::Ducks(540)}));
    EXPECT_EQ((hold - 1)->mFact, BotCore::Ducks(540)); // (it is down before the first shot)

    bool dead = false;
    bool down = true;
    const BotCore::LiveFact live = [&dead, &down](const BotCore::Fact& fact) -> std::function<bool()> {
        if (fact == BotCore::Dead(1005))
        {
            return [&dead]() { return dead; };
        }
        return [&down]() { return down; };
    };
    const std::vector<LineStep> steps = BotCore::ToAskLine(BotCore::Who::Slig(2000), {*hold}, map, live);
    ASSERT_EQ(steps.size(), 1u);
    EXPECT_NE(steps[0].mUntilBits, 0u);
    EXPECT_FALSE(steps[0].mUntil()); // (it lives and the Mudokon is down: on)
    down = false;
    EXPECT_TRUE(steps[0].mUntil()); // (it gets up: the key is let go)
    down = true;
    dead = true;
    EXPECT_TRUE(steps[0].mUntil());
}

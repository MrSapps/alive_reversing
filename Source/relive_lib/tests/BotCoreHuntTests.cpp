#include "BotTestsShared.hpp"
#include "Bot/Actions/Scrabs/SetItOn.hpp"
#include "Bot/Ask/Oracle.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"

// (he does not go through the bites of what he can have killed first: Runner::WhoseBitesHeMinds names them to the ask)
TEST(BotCoreHunt, HealthTakenByOneHeCanHaveKilledEndsTheTry)
{
    const Guid fleech = Guid::NewGuid();
    const Guid other = Guid::NewGuid();
    EXPECT_TRUE(Oracle::BittenByOneHeMinds({other, fleech}, true, fleech, 50, 100, false));
    EXPECT_FALSE(Oracle::BittenByOneHeMinds({other}, true, fleech, 50, 100, false)); // (nothing on offer kills that one: a bite or two is nothing)
    EXPECT_FALSE(Oracle::BittenByOneHeMinds({}, true, fleech, 50, 100, false));
    EXPECT_FALSE(Oracle::BittenByOneHeMinds({fleech}, true, fleech, 100, 100, false)); // (it took nothing in this turn)
    EXPECT_FALSE(Oracle::BittenByOneHeMinds({fleech}, false, fleech, 50, 100, false)); // (the game named nobody since the try began)
    EXPECT_FALSE(Oracle::BittenByOneHeMinds({fleech}, true, fleech, 50, 100, true)); // (after the line is done: a bite while he stands there does not undo it)
}

// (an orb on a beast's screen ends every chant of his there: the beast has no place to be taken from, and he does not go there for it; once the orb is gone it has)
TEST(BotCoreHunt, NoBeastIsTakenFromAScreenWhoseOrbIsStillThere)
{
    NavInput in;
    in.mPath = 1;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity paramite = MakeEntity(EntityKind::eParamite, 7, 540, 220, 560, 260);
    paramite.mGuid = Guid::NewGuid();
    Entity orb = MakeEntity(EntityKind::eSecurityOrb, 8, 300, 180, 320, 200);
    orb.mGuid = Guid::NewGuid();
    orb.mCamera = 5; // (no word of its screen: it is there, or will be)
    world.mEntities = {paramite, orb};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = 465;
    abe.mY = 260;
    const BotCore::Place take = {BotCore::PlaceKind::eSligScreen, 7};
    EXPECT_TRUE(BotCore::WorldView(world, abe, map).CellsOf(take).empty());
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(BotCore::WorldView(world, abe, map).CellsOf(take).empty());
}

// (Fleeches on two screens of a Paramite's floor, another Paramite beyond: each screen's as before, and one possession that kills the nearer ones, goes on to the others,
// and brings it to the other Paramite before it is let go)
TEST(BotCoreHunt, OnePossessionKillsThoseOfEveryScreenAndLeavesItBesideTheOtherOfItsKind)
{
    NavInput in;
    in.mPath = 1;
    in.mCamW = 200;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 810, 260, 0));
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity paramite = MakeEntity(EntityKind::eParamite, 7, 540, 220, 560, 260);
    Entity far = MakeEntity(EntityKind::eFleech, 8, 290, 240, 310, 260);
    Entity near = MakeEntity(EntityKind::eFleech, 9, 440, 240, 460, 260);
    Entity mate = MakeEntity(EntityKind::eParamite, 10, 740, 220, 760, 260);
    for (Entity* e : {&paramite, &far, &near, &mate})
    {
        e->mGuid = Guid::NewGuid();
    }
    world.mEntities = {paramite, near, far, mate};
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 1;
    abe.mX = 565;
    abe.mY = 260;
    const BotCore::WorldView view(world, abe, map);
    BotCore::PossibleActions offers;
    BotCore::SetItOn::Find(view, offers);
    std::vector<const BotCore::Action*> ofTheFirst;
    for (const auto& offer : offers.All())
    {
        offer->Text().rfind("Have hunter#7 ", 0) == 0 ? ofTheFirst.push_back(offer.get()) : void();
    }
    ASSERT_EQ(ofTheFirst.size(), 3u);
    const BotCore::Action& all = *ofTheFirst[2];
    EXPECT_EQ(all.Text(), "Have hunter#7 kill #8 #9");
    EXPECT_LT(all.Cost(map), ofTheFirst[0]->Cost(map));
    const BotCore::Facts dead = all.ExpectedResult();
    EXPECT_NE(std::find(dead.begin(), dead.end(), BotCore::Dead(8)), dead.end());
    EXPECT_NE(std::find(dead.begin(), dead.end(), BotCore::Dead(9)), dead.end());
    EXPECT_NE(std::find(dead.begin(), dead.end(), BotCore::Changed(BotCore::NumberOfGuid(paramite.mGuid))), dead.end()); // (it is beside the other one then: where it stood it is in nobody's way)
    const BotCore::Lines lines = all.InputToPerform(view);
    ASSERT_EQ(lines.size(), 4u); // (by a run and by a walk to the nearer one; first with the way to the other Paramite, then let go where the last died)
    const BotCore::Line& line = lines[0];
    ASSERT_EQ(line.size(), 11u);
    EXPECT_EQ(line[2].mFact, BotCore::Dead(9));
    EXPECT_EQ(line[3].mBits, Btn::eLeft | Btn::eRun); // (on to those of the next screen)
    EXPECT_EQ(line[4].mFact, BotCore::Dead(8));
    EXPECT_EQ(line[4].mBits, static_cast<u32>(Btn::eAction));
    EXPECT_EQ(line[5].mFact, BotCore::HoldsBeast(7));
    const s32 beside = map.Nodes()[static_cast<std::size_t>(view.Hunters()[view.Hunters().size() - 1].mCell)].mX;
    EXPECT_EQ(line[7].mBits, Btn::eRight | Btn::eRun);
    EXPECT_EQ(line[7].mFact, BotCore::BeastReaches(beside, false));
    // (the other Paramite hunts along and stays where the last died: with Fleeches on its side too those are killed last, however near the others are)
    world.mEntities[1] = MakeEntity(EntityKind::eFleech, 9, 640, 240, 660, 260);
    world.mEntities[1].mGuid = near.mGuid;
    const BotCore::WorldView both(world, abe, map);
    BotCore::PossibleActions sides;
    BotCore::SetItOn::Find(both, sides);
    const auto last = std::find_if(sides.All().begin(), sides.All().end(), [](const std::unique_ptr<BotCore::Action>& offer) { return offer->Text() == "Have hunter#7 kill #8 #9"; });
    ASSERT_NE(last, sides.All().end());
    const BotCore::Line first = (*last)->InputToPerform(both)[0];
    ASSERT_GE(first.size(), 5u);
    EXPECT_EQ(first[2].mFact, BotCore::Dead(8));
    EXPECT_EQ(first[3].mBits, Btn::eRight | Btn::eRun);
    EXPECT_EQ(first[4].mFact, BotCore::Dead(9));
}

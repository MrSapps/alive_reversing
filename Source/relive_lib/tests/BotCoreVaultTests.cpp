#include "BotTestsShared.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Use/PullLever.hpp"
#include "Bot/Actions/Use/AllOn.hpp"
#include "Bot/Actions/Use/KeepAway.hpp"
#include "Bot/Actions/Use/Exit.hpp"
#include "Bot/Actions/Use/Go.hpp"
#include "Bot/Actions/Use/LeapOver.hpp"
#include "Bot/Planner/Plan.hpp"
#include "Bot/Actions/Use/GoUnseen.hpp"
#include "Bot/Actions/Use/OverThePlate.hpp"
#include "Bot/Actions/Use/RunOut.hpp"
#include "Bot/Actions/Use/Vanish.hpp"
#include "Bot/Moves/Hang.hpp"
#include "Bot/Moves/IntoWell.hpp"
#include "Bot/Run/Runner.hpp"
#include "Bot/Ask/LinePlayer.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include "GameType.hpp"
#include <numeric>
#include <set>
#include <algorithm>

// Exoddus' vaults: locks with a spirit in them, doors that want several switches, and what makes him unseen.

static NavInput OneFloor()
{
    NavInput in;
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 260, 610, 260, 0));
    return in;
}

static AbeState HeStandsAt(s32 x)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 5;
    abe.mX = x;
    abe.mY = 260;
    return abe;
}

static Entity LockAt(s32 x, u32 id, s32 switchId, bool hidesHim)
{
    Entity lock;
    lock.mKind = EntityKind::eSpiritLock;
    lock.mId = id;
    lock.mGuid = Guid::NewGuid();
    lock.mX1 = x - 12;
    lock.mX2 = x + 12;
    lock.mY1 = 240;
    lock.mY2 = 260;
    lock.mSwitch = switchId;
    lock.mInputs[1] = hidesHim ? 1 : 0;
    return lock;
}

static bool Has(const BotCore::Facts& facts, const BotCore::Fact& fact)
{
    return std::find(facts.begin(), facts.end(), fact) != facts.end();
}

static const BotCore::Action* Named(const BotCore::PossibleActions& offers, const std::string& text)
{
    const auto it = std::find_if(offers.All().begin(), offers.All().end(), [&text](const auto& action) { return action->Text() == text; });
    return it == offers.All().end() ? nullptr : it->get();
}

TEST(BotCoreVault, ALockIsSlappedFromTheCellBesideItOnEitherSide)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    world.mEntities.push_back(LockAt(map.Nodes()[5].mX, 21, 40, false));
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[4].mX), map);
    ASSERT_EQ(view.Levers().size(), 1u);
    const BotCore::Lever& lock = view.Levers()[0];
    ASSERT_EQ(lock.mStands.size(), 2u);
    EXPECT_EQ(lock.mStands[0].mCell, 4);
    EXPECT_FALSE(lock.mStands[0].mFaceLeft);
    EXPECT_EQ(lock.mStands[1].mCell, 6);
    EXPECT_TRUE(lock.mStands[1].mFaceLeft);
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(view, offers);
    const BotCore::Action* slap = Named(offers, "Slap lock#21");
    ASSERT_TRUE(slap);
    // (the proof is that it is broken: the spirit is on its way then, whether he stays or not)
    EXPECT_TRUE(Has(slap->ExpectedResult(), BotCore::SwitchIs(40, 1)));
    EXPECT_TRUE(Has(slap->ExpectedResult(), BotCore::Dead(21)));
    EXPECT_FALSE(Has(slap->ExpectedResult(), BotCore::CanVanish()));
    const BotCore::Lines lines = slap->InputToPerform(view);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0].back().mKind, BotCore::Step::Kind::eHoldUntil);
    EXPECT_EQ(lines[0].back().mFact, BotCore::Dead(21));
    // (once it is broken it is no lever, and the switch of a spirit under way is as good as on)
    world.mEntities[0].mGone = true;
    world.mSpiritsUnderWay = {40};
    const BotCore::WorldView after(world, HeStandsAt(map.Nodes()[4].mX), map);
    BotCore::PossibleActions none;
    BotCore::PullLever::Find(after, none);
    EXPECT_TRUE(none.All().empty());
    EXPECT_TRUE(after.IsTrue(BotCore::SwitchIs(40, 1)));
}

TEST(BotCoreVault, ADoorOfTwoLocksWantsBothAndNoWheelsAreWorkedForIt)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    world.mEntities.push_back(LockAt(map.Nodes()[5].mX, 21, 40, false));
    world.mEntities.push_back(LockAt(map.Nodes()[9].mX, 22, 41, false));
    Entity door;
    door.mKind = EntityKind::eSwitchLogic;
    door.mId = 23;
    door.mGuid = Guid::NewGuid();
    door.mSwitch = World::DoorSwitch(23);
    door.mInputs[0] = 40;
    door.mInputs[1] = 41;
    world.mEntities.push_back(door);
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[4].mX), map);
    BotCore::PossibleActions offers;
    BotCore::AllOn::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    EXPECT_EQ(offers.All()[0]->Preconditions(), (BotCore::Facts{BotCore::SwitchIs(40, 1), BotCore::SwitchIs(41, 1)}));
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::SwitchIs(World::DoorSwitch(23), 1)));
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(door.mGuid))));
}

// The game loads the next level's path where the last one was: the same address, and all the things of the world are of the path that is gone (Necrum's path 3, come to from the Mudomo trial:
// no way on, with the trial's Fleeches and lever in it)
TEST(BotCoreVault, APathThatLiesWhereTheLastOneWasIsAnotherPath)
{
    const s32 here = 0;
    World world;
    EXPECT_FALSE(world.IsOf(&here, 13, 13));
    world.mPath = &here;
    world.mLevelOfPath = 13;
    world.mNumberOfPath = 13;
    EXPECT_TRUE(world.IsOf(&here, 13, 13));
    EXPECT_FALSE(world.IsOf(&here, 2, 13));
    EXPECT_FALSE(world.IsOf(&here, 13, 3));
    EXPECT_FALSE(world.IsOf(&world, 13, 13));
}

// All a door waits for is done, it opens in a while and a Fleech is awake on his screen: up to the ledge, down and up again, as often as it takes, and to the door. Not with nobody about
// (he waits before the door), nor once it is open
TEST(BotCoreVault, UntilTheDoorOpensHeGoesToAndFroBetweenTheFloors)
{
    enum class Case : u8 { eHunted, eNobody, eOpen };
    for (const Case now : {Case::eHunted, Case::eNobody, Case::eOpen})
    {
        NavInput in = OneFloor();
        in.mLines.push_back(Line(250, 160, 400, 160, 0));
        NavFeature door = Feature(FeatureKind::eDoor, 500, 236, 524, 260);
        door.mDestLevel = 2;
        door.mDestPath = 5;
        door.mSwitch = 43;
        NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
        hoist.mDir = 2;
        in.mFeatures = {hoist, door};
        NavGraph map;
        map.Build(in);
        ASSERT_EQ(map.Exits().size(), 1u);
        BotCore::WorldView view(World(), HeStandsAt(387), map);
        view.Add(BotCore::Works{43, {}, {40, 41}, {}, false});
        BotCore::Hunter fleech;
        fleech.mId = 1010;
        fleech.mGuid = Guid::NewGuid();
        fleech.mCell = map.NodeAt(300, 260, false);
        fleech.mAsleep = now == Case::eNobody;
        view.Add(fleech);
        now == Case::eOpen ? view.SetTrue(BotCore::SwitchIs(43, 1)) : void();
        view.Refresh();
        BotCore::PossibleActions offers;
        BotCore::KeepAway::Find(view, offers);
        ASSERT_EQ(offers.All().size(), now == Case::eHunted ? 1u : 0u);
        if (now == Case::eHunted)
        {
            const BotCore::Action& runs = *offers.All()[0];
            EXPECT_EQ(runs.Preconditions(), (BotCore::Facts{BotCore::SwitchIs(40, 1), BotCore::SwitchIs(41, 1)}));
            EXPECT_TRUE(Has(runs.ExpectedResult(), BotCore::SwitchIs(43, 1)));
            EXPECT_TRUE(Has(runs.ExpectedResult(), BotCore::In(BotCore::Who::Abe(), {BotCore::PlaceKind::eExit, 0})));
            const BotCore::Lines lines = runs.InputToPerform(view);
            ASSERT_GT(lines.size(), 2u);
            EXPECT_LT(lines.front().size(), lines.back().size()); // (the fewest times first)
            EXPECT_EQ(lines.back().back().mFact, BotCore::SwitchIs(43, 1));
        }
    }
}

TEST(BotCoreVault, WheelsThatStopWhenLetGoAreNotTurnedOneAfterTheOther)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    for (s32 i = 0; i < 2; i++)
    {
        Entity wheel = LockAt(map.Nodes()[static_cast<std::size_t>(5 + 4 * i)].mX, static_cast<u32>(21 + i), 40 + i, false);
        wheel.mKind = EntityKind::eWorkWheel;
        wheel.mInputs[1] = 0;
        wheel.mHoldOnly = true;
        world.mEntities.push_back(wheel);
    }
    Entity syncer;
    syncer.mKind = EntityKind::eSwitchLogic;
    syncer.mId = 23;
    syncer.mSwitch = 43;
    syncer.mInputs[0] = 40;
    syncer.mInputs[1] = 41;
    world.mEntities.push_back(syncer);
    BotCore::PossibleActions held;
    BotCore::AllOn::Find(BotCore::WorldView(world, HeStandsAt(map.Nodes()[4].mX), map), held);
    EXPECT_TRUE(held.All().empty());
    world.mEntities[0].mHoldOnly = false;
    world.mEntities[1].mHoldOnly = false;
    BotCore::PossibleActions latched;
    BotCore::AllOn::Find(BotCore::WorldView(world, HeStandsAt(map.Nodes()[4].mX), map), latched);
    EXPECT_EQ(latched.All().size(), 1u);
}

TEST(BotCoreVault, TheLockThatHidesHimGivesThePowerAgainAndTheChantChangesWhatStoppedHim)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    world.mEntities.push_back(LockAt(map.Nodes()[5].mX, 21, 0, true));
    Entity fleech = LockAt(map.Nodes()[9].mX, 22, 0, false);
    fleech.mKind = EntityKind::eFleech;
    world.mEntities.push_back(fleech);
    world.mEntities[0].mGone = true; // (slapped already)
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[4].mX), map);
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(view, offers);
    BotCore::Vanish::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 2u);
    EXPECT_EQ(offers.All()[0]->ExpectedResult(), BotCore::Facts{BotCore::CanVanish()});
    EXPECT_GT(view.CellsOf({BotCore::PlaceKind::eLeverStand, 21}).size(), 2u); // (anywhere on its screen)
    EXPECT_EQ(offers.All()[1]->Preconditions(), BotCore::Facts{BotCore::CanVanish()});
    EXPECT_TRUE(Has(offers.All()[1]->ExpectedResult(), BotCore::Changed(BotCore::NumberOfGuid(fleech.mGuid))));
    // (he has it: nothing more to fetch; and while he is unseen there is nothing to chant for)
    world.mInvisCharge = true;
    BotCore::PossibleActions has;
    BotCore::PullLever::Find(BotCore::WorldView(world, HeStandsAt(map.Nodes()[4].mX), map), has);
    EXPECT_TRUE(has.All().empty());
    world.mInvisible = true;
    BotCore::Vanish::Find(BotCore::WorldView(world, HeStandsAt(map.Nodes()[4].mX), map), has);
    EXPECT_TRUE(has.All().empty());
}

// Two floors with nothing between them on the map: the game showed that a drop off the one comes down on the other
TEST(BotCoreVault, TheMapLearnsWhereADropReallyComesDown)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(250, 60, 400, 60, 0));
    NavGraph map;
    map.Build(in);
    const s32 upper = map.NodeAt(300, 60, false);
    const s32 lower = map.NodeAt(500, 260, false);
    ASSERT_GE(upper, 0);
    ASSERT_GE(lower, 0);
    std::vector<s32> way;
    const auto onlyWalks = [](const NavEdge& edge) { return edge.mKind == EdgeKind::eWalk || edge.mKind == EdgeKind::eFall ? edge.mCost : -1; };
    NavEdge drop;
    drop.mFrom = upper;
    drop.mTo = lower;
    drop.mKind = EdgeKind::eFall;
    drop.mCost = 30;
    const std::size_t before = map.Edges().size();
    ASSERT_TRUE(map.Learn(drop));
    EXPECT_TRUE(map.HasShown(static_cast<s32>(before)));
    EXPECT_FALSE(map.HasShown(0));
    NavEdge first = map.Edges()[0];
    EXPECT_TRUE(map.Learn(first)); // (one the map had: what the game showed is news once)
    EXPECT_TRUE(map.HasShown(0));
    EXPECT_FALSE(map.Learn(first));
    EXPECT_FALSE(map.Learn(drop)); // (once)
    ASSERT_EQ(map.Edges().size(), before + 1);
    ASSERT_TRUE(map.FindPath(upper, lower, onlyWalks, way));
    EXPECT_EQ(way, std::vector<s32>{static_cast<s32>(before)});
}

// Out of a tunnel he can only roll through he comes off its end rolling, though its last cell has room to stand (Mudanchee 2): where that puts him the map learns
TEST(BotCoreVault, ADropBehindATunnelIsOnlyRolledTo)
{
    NavGraph map;
    map.Build(OneFloor());
    const s32 at = map.NodeAt(500, 260, false);
    NavEdge off;
    off.mFrom = at;
    off.mKind = EdgeKind::eFall;
    off.mLeft = false;
    EXPECT_FALSE(BotCore::Drops::OnlyRolledTo(map, off)); // (he walks there)
    NavInput in = OneFloor();
    in.mLines.push_back(Line(300, 230, 480, 230, 3)); // (a low ceiling)
    NavGraph tunnel;
    tunnel.Build(in);
    const s32 mouth = tunnel.NodeAt(500, 260, false);
    ASSERT_GE(mouth, 0);
    ASSERT_FALSE(tunnel.Nodes()[static_cast<std::size_t>(mouth)].mLow);
    off.mFrom = mouth;
    EXPECT_TRUE(BotCore::Drops::OnlyRolledTo(tunnel, off));
    off.mLeft = true;
    EXPECT_FALSE(BotCore::Drops::OnlyRolledTo(tunnel, off)); // (from the other side he walks there)
}

// The mouth of a tunnel right at the top of a hoist: down climbs down there, so he walks at the low ceiling, which ducks him (Mudanchee 8, at 187,880)
TEST(BotCoreVault, IntoATunnelFromTheTopOfAHoistHeWalks)
{
    const auto rolls = [](bool hoist) {
        NavInput in = OneFloor();
        in.mLines.push_back(Line(340, 230, 480, 230, 3)); // (a low ceiling)
        NavFeature top = Feature(FeatureKind::eHoist, 312, 260, 336, 360);
        top.mDir = 2;
        if (hoist)
        {
            in.mFeatures = {top};
        }
        NavGraph map;
        map.Build(in);
        std::vector<s32> way;
        EXPECT_TRUE(map.FindPath(map.NodeAt(324, 260, false), map.NodeAt(520, 260, false), nullptr, way));
        const BotCore::Line line = BotCore::WayLine(map, way, Gait::eWalk);
        const auto roll = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eMoveTo && step.mGait == Gait::eRoll; });
        EXPECT_NE(roll, line.end());
        EXPECT_EQ(BotCore::Hang::DownClimbsDown(map, map.NodeAt(324, 260, false)), hoist);
        const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
        const std::vector<LineStep> steps = BotCore::ToAskLine(BotCore::Who::Abe(), line, map, live);
        return std::any_of(steps.begin(), steps.end(), [](const LineStep& step) { return step.mPrim.mWalkIn; });
    };
    EXPECT_TRUE(rolls(true));
    EXPECT_FALSE(rolls(false));
}

// A teleporter with a plate in it is a part of the way (he comes on to the plate), one with none is an action's (its lever)
TEST(BotCoreVault, ATeleporterWithAPlateInItIsAPartOfTheWay)
{
    for (const bool plate : {true, false})
    {
        NavInput in = OneFloor();
        in.mLines.push_back(Line(250, 60, 400, 60, 0));
        NavFeature from;
        from.mKind = FeatureKind::eTeleporter;
        from.mX1 = 480;
        from.mX2 = 550;
        from.mY1 = 200;
        from.mY2 = 264;
        from.mA = 3;
        from.mB = 4;
        from.mSwitch = 185;
        NavFeature to = from;
        to.mX1 = 310;
        to.mX2 = 340;
        to.mY1 = 20;
        to.mY2 = 64;
        to.mA = 4;
        to.mB = 0;
        to.mSwitch = 0;
        from.mDestCamera = to.mCamera;
        in.mFeatures = {from, to};
        if (plate)
        {
            NavFeature p = from;
            p.mKind = FeatureKind::ePlate;
            p.mX1 = 500;
            p.mX2 = 524;
            in.mFeatures.push_back(p);
        }
        in.mLines.push_back(Line(345, 20, 380, 20, 3)); // (a low ceiling right behind where it puts him)
        NavGraph map;
        map.Build(in);
        const BotCore::WorldView view(World(), HeStandsAt(300), map);
        ASSERT_FALSE(map.Edges().empty());
        const auto teleport = std::find_if(map.Edges().begin(), map.Edges().end(), [](const NavEdge& e) { return e.mKind == EdgeKind::eTeleport; });
        ASSERT_NE(teleport, map.Edges().end());
        EXPECT_EQ(teleport->mByAPlate, plate);
        EXPECT_EQ(view.WalkFrames(map.NodeAt(300, 260, false), map.NodeAt(325, 60, false)) >= 0, plate);
        // (he runs in, and goes down into the roll from where he comes out)
        std::vector<s32> on;
        ASSERT_TRUE(map.FindPath(teleport->mTo, map.NodeAt(390, 60, false), nullptr, on));
        while (!on.empty() && map.Edges()[static_cast<std::size_t>(on[0])].mKind != EdgeKind::eRoll)
        {
            on.erase(on.begin());
        }
        ASSERT_FALSE(on.empty());
        const s32 rollsFrom = map.Edges()[static_cast<std::size_t>(on[0])].mFrom;
        on.insert(on.begin(), static_cast<s32>(teleport - map.Edges().begin()));
        const BotCore::Line line = BotCore::WayLine(map, on, Gait::eRun);
        ASSERT_GE(line.size(), 2u);
        EXPECT_TRUE(line[0].mWalksOn);
        EXPECT_EQ(line[1].mRunUp, rollsFrom);
    }
}

// The plates that set off a teleporter, all of Exoddus' (left, right, in the background): the game asks for him strictly inside the plate, so the way goes in from the cells that are
TEST(BotCoreVault, APlateSetsItsTeleporterOffFromTheCellsInsideIt)
{
    struct Plate final
    {
        s32 mX1;
        s32 mX2;
        bool mHalf;
    };
    static const Plate plates[] = {{850, 874, false}, {951, 975, false}, {450, 474, false}, {1200, 1224, false}, {248, 262, true}, {625, 649, false}, {800, 825, false}, {1400, 1425, false}, {1204, 1220, true}, {1575, 1602, false}};
    for (const Plate& at : plates)
    {
        NavInput in = OneFloor();
        in.mCamW = 375;
        in.mCamH = 260;
        in.mGrid = {12, 362, 6, 370, 12, 6, 0, 375, 0, 260, 375, 260}; // (Exoddus' screens lie side by side)
        in.mLines = {Line(at.mX1 - 150, 200, at.mX1 + 150, 200, at.mHalf ? 4 : 0), Line(at.mX1 - 150, 60, at.mX1 + 150, 60, 0)};
        NavFeature from;
        from.mKind = FeatureKind::eTeleporter;
        from.mX1 = at.mX1 - 25;
        from.mX2 = at.mX2 + 25;
        from.mY1 = 150;
        from.mY2 = 204;
        from.mHalf = at.mHalf;
        from.mA = 3;
        from.mB = 4;
        from.mSwitch = 185;
        NavFeature to = from;
        to.mY1 = 20;
        to.mY2 = 64;
        to.mHalf = false;
        to.mA = 4;
        to.mB = 0;
        to.mSwitch = 0;
        from.mDestCamera = to.mCamera;
        NavFeature plate = from;
        plate.mKind = FeatureKind::ePlate;
        plate.mX1 = at.mX1;
        plate.mX2 = at.mX2;
        in.mFeatures = {from, to, plate};
        NavGraph map;
        map.Build(in);
        s32 ways = 0;
        for (const NavEdge& edge : map.Edges())
        {
            const s32 x = map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX;
            ways += edge.mKind == EdgeKind::eTeleport ? 1 : 0;
            EXPECT_TRUE(edge.mKind != EdgeKind::eTeleport || (x > at.mX1 && x < at.mX2)) << x << " for the plate " << at.mX1 << ".." << at.mX2;
        }
        EXPECT_GE(ways, 1) << at.mX1;
    }
}

// Out by a way that is walked through, on a floor a Scrab hunts on: one line, and in it no stop before the way out. With nobody on that floor, and by a door, it is no offer
TEST(BotCoreVault, HeRunsOutWithoutAStopWhereSomebodyHunts)
{
    for (const FeatureKind kind : {FeatureKind::ePathExit, FeatureKind::eDoor})
    {
        for (const bool hunted : {true, false})
        {
            NavInput in = OneFloor();
            NavFeature out;
            out.mKind = kind;
            out.mX1 = 560;
            out.mX2 = 620;
            out.mY1 = 200;
            out.mY2 = 264;
            out.mDestPath = 9;
            in.mFeatures = {out};
            NavGraph map;
            map.Build(in);
            ASSERT_FALSE(map.Exits().empty());
            BotCore::WorldView view(World(), HeStandsAt(300), map);
            BotCore::Hunter scrab;
            scrab.mId = 1010;
            scrab.mCell = map.NodeAt(400, 260, false);
            if (hunted)
            {
                view.Add(scrab);
            }
            BotCore::PossibleActions offers;
            BotCore::RunOut::Find(view, offers);
            ASSERT_EQ(offers.All().empty(), !hunted || kind != FeatureKind::ePathExit);
            for (const auto& offer : offers.All())
            {
                EXPECT_TRUE(offer->Preconditions().empty());
                const BotCore::Lines lines = offer->InputToPerform(view);
                ASSERT_EQ(lines.size(), 1u);
                EXPECT_TRUE(std::none_of(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eMoveTo; }));
                EXPECT_EQ(lines[0].back().mKind, BotCore::Step::Kind::eHoldUntil);
                EXPECT_EQ(lines[0].back().mBits, static_cast<u32>(Btn::eRun | Btn::eRight));
                EXPECT_EQ(BotCore::Facts{lines[0].back().mFact}, offer->ExpectedResult());
            }
        }
    }
}

// A running jump at a hoist over the same floor: with a slam door under the flight he runs into it while it is shut
TEST(BotCoreVault, AJumpThroughASlamDoorWaitsForItToOpen)
{
    for (const bool withDoor : {true, false})
    {
        NavInput in;
        in.mPath = 5;
        in.mCamW = 375;
        in.mCamH = 260;
        in.mGrid = {12, 362, 6, 370, 12, 6, 0, 375, 0, 260, 375, 260}; // (Exoddus' screens lie side by side)
        in.mLines = {Line(3400, 1500, 4100, 1500, 0), Line(3975, 1420, 4099, 1420, 0)};
        NavFeature hoist = Feature(FeatureKind::eHoist, 3975, 1420, 4000, 1501);
        hoist.mDir = 1;
        NavFeature door = Feature(FeatureKind::eBarrier, 3925, 1480, 3949, 1504);
        door.mSwitch = 229;
        door.mStartClosed = true;
        door.mSolid = true;
        in.mFeatures = {hoist};
        if (withDoor)
        {
            in.mFeatures.push_back(door);
        }
        NavGraph map;
        map.Build(in);
        s32 jumps = 0;
        for (const NavEdge& edge : map.Edges())
        {
            const bool up = edge.mKind == EdgeKind::eRunJump && map.Nodes()[static_cast<std::size_t>(edge.mTo)].mY == 1420 && map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX < 3925;
            if (!up)
            {
                continue;
            }
            jumps++;
            s32 which = 0;
            s32 open = 0;
            EXPECT_EQ(map.Condition(edge, &which, &open), withDoor);
            EXPECT_EQ(which, withDoor ? 229 : 0);
            EXPECT_EQ(open, withDoor ? 1 : 0);
        }
        EXPECT_GT(jumps, 0);
        // (and where no start of the jump gets there it is the door that is named, not nobody. Not in a plan from afar: he set out for its lever before all else)
        BotCore::WorldView view(map);
        view.SetTrue(BotCore::SwitchIs(229, 0));
        const std::vector<BotCore::Cell> there = {map.NodeAt(3987, 1420, false)};
        ASSERT_GE(there[0], 0);
        EXPECT_EQ(view.ThingsBefore(map.NodeAt(3862, 1500, false), there, true), withDoor ? std::vector<s32>{1} : std::vector<s32>());
        EXPECT_TRUE(view.ThingsBefore(map.NodeAt(3862, 1500, false), there).empty());
        view.SetTrue(BotCore::SwitchIs(229, 1));
        EXPECT_TRUE(view.ThingsBefore(map.NodeAt(3862, 1500, false), there, true).empty());
    }
}

// The power lasts a while only: he goes to a turn of the way, chants there and goes on unseen
TEST(BotCoreVault, HeGoesAPartOfTheWayAndTheRestUnseen)
{
    NavInput in = OneFloor();
    in.mLines = {Line(250, 260, 420, 260, 0), Line(400, 340, 760, 340, 0)}; // (off the end of the one onto the other)
    NavGraph map;
    map.Build(in);
    World world;
    world.mInvisCharge = true;
    world.mEntities.push_back(LockAt(map.Nodes()[map.Nodes().size() - 3].mX, 21, 40, false));
    world.mEntities[0].mY1 = 320;
    world.mEntities[0].mY2 = 340;
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[1].mX), map);
    BotCore::PossibleActions offers;
    BotCore::GoUnseen::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    for (const BotCore::Line& line : lines)
    {
        const auto chant = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mBits == Btn::eChant; });
        EXPECT_NE(chant, line.end());
        EXPECT_NE(chant, line.begin());
        EXPECT_GT(line.end() - chant, 2);
    }
    // (every start of that way was the end of him, seen: unseen it is another matter)
    std::vector<s32> all(map.Edges().size());
    std::iota(all.begin(), all.end(), 0);
    view.SetDearEdges(all);
    BotCore::PossibleActions after;
    BotCore::GoUnseen::Find(view, after);
    EXPECT_EQ(after.All().size(), 1u);
    EXPECT_EQ(view.DearEdges(), all);
    // (with no power there is nothing to be unseen by)
    world.mInvisCharge = false;
    BotCore::PossibleActions none;
    BotCore::GoUnseen::Find(BotCore::WorldView(world, HeStandsAt(map.Nodes()[1].mX), map), none);
    EXPECT_TRUE(none.All().empty());
}

static s32 LastXOf(const NavGraph& map, s32 y)
{
    s32 last = 0;
    std::for_each(map.Nodes().begin(), map.Nodes().end(), [&last, y](const NavNode& node) { last = node.mY == y ? std::max(last, node.mX) : last; });
    return last;
}

// Somebody hunts on the floor between him and the lock: he waits there for it, jumps over it and runs on, each line for another distance. Nobody there: no such way
TEST(BotCoreVault, HeLeapsOverWhoRunsAtHimOnHisFloor)
{
    NavInput in = OneFloor();
    in.mLines = {Line(250, 260, 320, 260, 0), Line(300, 340, 610, 340, 0)}; // (off the end of the one onto the other)
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(LockAt(LastXOf(map, 340) - NavGraph::GridStep(false), 21, 40, false));
    world.mEntities[0].mY1 = 320;
    world.mEntities[0].mY2 = 340;
    BotCore::WorldView view(world, HeStandsAt(map.Nodes()[1].mX), map);
    BotCore::PossibleActions none;
    BotCore::LeapOver::Find(view, none);
    EXPECT_TRUE(none.All().empty());
    const std::vector<BotCore::Cell> stands = view.CellsOf({BotCore::PlaceKind::eLeverStand, 21});
    ASSERT_FALSE(stands.empty());
    view.Add(BotCore::Hunter{9, {}, stands[0], false});
    BotCore::PossibleActions offers;
    BotCore::LeapOver::Find(view, offers);
    ASSERT_EQ(offers.All().size(), 1u);
    const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    std::set<s32> distances;
    for (const BotCore::Line& line : lines)
    {
        const auto wait = std::find_if(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mFact.mKey == BotCore::RunsAtHim(false, 0).mKey; });
        ASSERT_NE(wait, line.end());
        EXPECT_NE(wait, line.begin()); // (he comes down to that floor first)
        distances.insert(wait->mFact.mValue);
        const auto leap = std::find_if(wait, line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eRunJump || step.mBits == Btn::eHop; });
        ASSERT_NE(leap, line.end());
        ASSERT_NE(leap + 1, line.end());
        EXPECT_EQ((leap + 1)->mGait, Gait::eRun);
        EXPECT_EQ(line.back().mCell, offers.All()[0]->EndCell(view, 0));
    }
    EXPECT_GT(distances.size(), 3u);
}

// A door wants two locks and the one listed first is the farther one: he slaps the one he comes by first, and the plan is as whole that way round
TEST(BotCoreVault, OfTwoLocksOnOneWayTheOneHeComesByIsFirst)
{
    NavInput in = OneFloor();
    in.mLines = {Line(250, 260, 760, 260, 0)};
    NavGraph map;
    map.Build(in);
    for (const bool farFirst : {true, false})
    {
        World world;
        const std::size_t last = map.Nodes().size() - 3;
        world.mEntities.push_back(LockAt(map.Nodes()[farFirst ? last : last / 2].mX, 21, 40, false));
        world.mEntities.push_back(LockAt(map.Nodes()[farFirst ? last / 2 : last].mX, 22, 41, false));
        const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[1].mX), map);
        BotCore::PossibleActions offers;
        BotCore::Go::Find(view, offers);
        BotCore::PullLever::Find(view, offers);
        const BotCore::Facts goal = {BotCore::SwitchIs(40, 1), BotCore::SwitchIs(41, 1)};
        const Goap::Plan plan = BotCore::Plan().Make(view, goal, offers, {});
        ASSERT_TRUE(plan.mFound);
        ASSERT_EQ(plan.mSteps.size(), 4u);
        EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[0])]->Text(), farFirst ? "Go to place 2#22" : "Go to place 2#21");
        EXPECT_EQ(offers.All()[static_cast<std::size_t>(plan.mSteps[1])]->Text(), farFirst ? "Slap lock#22" : "Slap lock#21");
    }
}

// The last door of Mudomo's trial says one path of Necrum and the game takes him to another once both trials are done: where no way out of the path leads he has left by the one he took
TEST(BotCoreVault, WhereTheStorySendsHimHeHasLeftByTheDoorHeTook)
{
    NavInput in = OneFloor();
    in.mLevel = 11;
    NavFeature one = Feature(FeatureKind::eDoor, 300, 236, 324, 260);
    one.mDestLevel = 2;
    one.mDestPath = 5;
    NavFeature two = Feature(FeatureKind::eDoor, 500, 236, 524, 260);
    two.mDestLevel = 10;
    two.mDestPath = 8;
    in.mFeatures = {one, two};
    NavGraph map;
    map.Build(in);
    ASSERT_EQ(map.Exits().size(), 2u);
    const u32 first = map.Exits()[0].mFeature == 0 ? 0 : 1;
    EXPECT_TRUE(BotCore::Exit::LeftBy(map, first, 2, 5));
    EXPECT_TRUE(BotCore::Exit::LeftBy(map, first, 2, 3)); // (nobody's)
    EXPECT_FALSE(BotCore::Exit::LeftBy(map, first, 10, 8)); // (the other's)
    EXPECT_FALSE(BotCore::Exit::LeftBy(map, first, 11, in.mPath)); // (here)
}

// A gate that goes as it opens (the trial of Mudomo: the trap door that opened them shuts by itself and turns their switches back): its switch says shut and it is no more
TEST(BotCoreVault, AGateThatIsGoneIsOpenWhateverItsSwitchSays)
{
    NavInput in = OneFloor();
    NavFeature gate = Feature(FeatureKind::eBarrier, 450, 230, 474, 260);
    gate.mSolid = true;
    gate.mSwitch = 60;
    gate.mStartClosed = true;
    gate.mGuid = Guid::NewGuid();
    in.mFeatures = {gate};
    NavGraph map;
    map.Build(in);
    World world;
    const BotCore::Cell from = map.NodeAt(300, 260, false);
    const BotCore::Cell to = map.NodeAt(565, 260, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(to, 0);
    EXPECT_TRUE(BotCore::WorldView(world, HeStandsAt(300), map).WayEdges(from, to).empty());
    world.mGatesGone = {gate.mGuid};
    EXPECT_FALSE(BotCore::WorldView(world, HeStandsAt(300), map).WayEdges(from, to).empty());
}

// The gate on his way is shut, a plate of his screen opens it and somebody hunts here: over the plate and on to the lock in one run, with no stop on the plate. Where he stands on it
// already he runs a cell off, to the side away from the gate, and back over it. With nobody about, or the gate open, there is no such action
TEST(BotCoreVault, HeRunsOverThePlateThatOpensHisWay)
{
    NavInput in = OneFloor();
    NavFeature gate = Feature(FeatureKind::eBarrier, 450, 230, 474, 260);
    gate.mSolid = true;
    gate.mSwitch = 60;
    gate.mStartClosed = true;
    in.mFeatures = {gate};
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(LockAt(map.NodeAt(565, 260, false) >= 0 ? 565 : 540, 21, 40, false));
    const BotCore::Cell on = map.NodeAt(365, 260, false);
    ASSERT_GE(on, 0);
    BotCore::Lever plate;
    plate.mId = 9;
    plate.mKind = BotCore::Lever::Kind::eStep;
    plate.mSwitch = 60;
    plate.mValueAfterPull = 1;
    plate.mStands.push_back({on, false});
    for (const bool onIt : {false, true})
    {
        BotCore::WorldView view(world, HeStandsAt(onIt ? map.Nodes()[static_cast<std::size_t>(on)].mX : map.Nodes()[1].mX), map);
        view.AddStep(plate);
        BotCore::PossibleActions nobody;
        BotCore::OverThePlate::Find(view, nobody);
        EXPECT_TRUE(nobody.All().empty());
        view.Add(BotCore::Hunter{9, {}, map.Nodes().empty() ? -1 : 0, false});
        BotCore::PossibleActions offers;
        BotCore::OverThePlate::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), BotCore::SwitchIs(60, 1)));
        const BotCore::Lines lines = offers.All()[0]->InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        ASSERT_EQ(lines[0].size(), onIt ? 2u : 1u);
        EXPECT_EQ(lines[0].back().mCell, offers.All()[0]->EndCell(view, 0));
        EXPECT_EQ(lines[0].back().mGait, Gait::eRun);
        if (onIt)
        {
            EXPECT_LT(map.Nodes()[static_cast<std::size_t>(lines[0][0].mCell)].mX, map.Nodes()[static_cast<std::size_t>(on)].mX);
        }
        view.SetTrue(BotCore::SwitchIs(60, 1));
        BotCore::PossibleActions open;
        BotCore::OverThePlate::Find(view, open);
        EXPECT_TRUE(open.All().empty());
    }
}

// A lock gives him the power, and the lever is too far off for it to last from there: the plan made before he has it knows of the chant on the way
TEST(BotCoreVault, ThePlanForAPowerHeHasNotYetChantsOnTheWay)
{
    NavInput in = OneFloor();
    in.mLines = {Line(250, 260, 420, 260, 0), Line(400, 340, 760, 340, 0)};
    NavGraph map;
    map.Build(in);
    World world;
    world.mEntities.push_back(LockAt(map.Nodes()[3].mX, 21, 40, true));
    world.mEntities.push_back(LockAt(map.Nodes()[map.Nodes().size() - 3].mX, 22, 41, false));
    world.mEntities[1].mY1 = 320;
    world.mEntities[1].mY2 = 340;
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[1].mX), map);
    BotCore::PossibleActions offers;
    BotCore::GoUnseen::Find(view, offers);
    BotCore::Vanish::Find(view, offers);
    BotCore::PullLever::Find(view, offers);
    const BotCore::Action* onTheWay = Named(offers, "Be unseen on the way to place 2#22");
    ASSERT_NE(onTheWay, nullptr);
    EXPECT_EQ(onTheWay->Preconditions(), BotCore::Facts{BotCore::CanVanish()});
    const BotCore::Action* slap = Named(offers, "Slap lock#21");
    ASSERT_NE(slap, nullptr);
    EXPECT_TRUE(Has(slap->ExpectedResult(), BotCore::CanVanish()));
}

// Fleeches behind a shut gate: the lever that opens it lets them out, and so they are where he wants to be no more
TEST(BotCoreVault, ALeverThatOpensAGateLetsOutTheFleechesBehindIt)
{
    NavInput in = OneFloor();
    NavFeature gate = Feature(FeatureKind::eBarrier, 450, 230, 474, 260);
    gate.mSwitch = 121;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures = {gate};
    NavGraph map;
    map.Build(in);
    World world;
    Entity lever = LockAt(map.Nodes()[2].mX, 21, 121, false);
    lever.mKind = EntityKind::eLever;
    Entity fleech = LockAt(500, 22, 0, false);
    fleech.mKind = EntityKind::eFleech;
    world.mEntities = {lever, fleech};
    const BotCore::WorldView shut(world, HeStandsAt(map.Nodes()[1].mX), map);
    ASSERT_EQ(shut.Levers().size(), 1u);
    const auto letsOut = [&fleech](const BotCore::WorldView& view) { const auto& hangs = view.Levers()[0].mLetsOut; return std::find(hangs.begin(), hangs.end(), BotCore::NumberOfGuid(fleech.mGuid)) != hangs.end(); };
    EXPECT_TRUE(letsOut(shut));
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(shut, offers);
    ASSERT_FALSE(offers.All().empty());
    const BotCore::Fact out = BotCore::Changed(BotCore::NumberOfGuid(fleech.mGuid));
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), out));
    EXPECT_TRUE(Has(offers.All()[0]->ComesLater(), out)); // (not as the lever is down)
    world.mSwitches[121] = 1;
    EXPECT_FALSE(letsOut(BotCore::WorldView(world, HeStandsAt(map.Nodes()[1].mX), map))); // (it stands open)
}

// A gate that stands open on a Scrab's floor (Mudanchee's vault, path 4): the lever on its switch shuts it, and the Scrab is on one side of it from then on. That is a change of it as
// the gate shuts, and no lever that lets it out; the gate shut, it is the other way round. One on another floor or of the other size is no matter of the lever, nor any where no beast
// is taken over
TEST(BotCoreVault, ALeverThatShutsAGateOnAScrabsFloorChangesTheScrab)
{
    NavInput in = OneFloor();
    NavFeature gate = Feature(FeatureKind::eBarrier, 450, 230, 474, 260);
    gate.mSwitch = 162;
    gate.mSolid = true;
    in.mFeatures = {gate};
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity lever = LockAt(map.Nodes()[2].mX, 21, 162, false);
    lever.mKind = EntityKind::eLever;
    Entity scrab = LockAt(500, 22, 0, false);
    scrab.mKind = EntityKind::eScrab;
    world.mEntities = {lever, scrab};
    const AbeState he = HeStandsAt(map.Nodes()[1].mX);
    const auto lists = [&](const World& now) {
        const BotCore::WorldView view(now, he, map);
        return std::make_pair(view.Levers()[0].mShutsIn.size(), view.Levers()[0].mLetsOut.size());
    };
    EXPECT_EQ(lists(world), std::make_pair(std::size_t(1), std::size_t(0)));
    const BotCore::WorldView open(world, he, map);
    using Gates = std::vector<std::pair<s32, bool>>;
    EXPECT_EQ(open.GatesOfHunter(BotCore::NumberOfGuid(scrab.mGuid)), (Gates{{162, false}}));
    BotCore::PossibleActions offers;
    BotCore::PullLever::Find(open, offers);
    ASSERT_FALSE(offers.All().empty());
    const BotCore::Fact changed = BotCore::Changed(BotCore::NumberOfGuid(scrab.mGuid));
    EXPECT_TRUE(Has(offers.All()[0]->ExpectedResult(), changed));
    EXPECT_FALSE(Has(offers.All()[0]->ComesLater(), changed));
    // (owed it is not that it goes to another screen but that the gate's switch is turned)
    World shut = world;
    shut.mSwitches[162] = 1;
    EXPECT_EQ(lists(shut), std::make_pair(std::size_t(0), std::size_t(1)));
    EXPECT_EQ(BotCore::WorldView(shut, he, map).GatesOfHunter(BotCore::NumberOfGuid(scrab.mGuid)), (Gates{{162, true}})); // (the same gate, open or shut)
    World above = world;
    above.mEntities[1].mY2 -= 100;
    EXPECT_EQ(lists(above), std::make_pair(std::size_t(0), std::size_t(0)));
    World half = world;
    half.mEntities[1].mHalf = true;
    EXPECT_EQ(lists(half), std::make_pair(std::size_t(0), std::size_t(0)));
    World noneTaken = world;
    noneTaken.mBeastsAreTaken = false;
    EXPECT_EQ(lists(noneTaken), std::make_pair(std::size_t(0), std::size_t(0)));
}

// A run with a well at its end: he lets go before it and slides into it with up held; walked there, or from too near, he stops at it first
TEST(BotCoreVault, ARunSlidesIntoTheWellAtItsEnd)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(250, 60, 400, 60, 0));
    NavGraph map;
    map.Build(in);
    NavEdge well;
    well.mKind = EdgeKind::eWell;
    well.mFrom = map.NodeAt(540, 260, false);
    well.mTo = map.NodeAt(340, 60, false);
    well.mCost = 60;
    ASSERT_TRUE(map.Learn(well));
    const s32 down = static_cast<s32>(map.Edges().size()) - 1;
    std::vector<s32> way;
    ASSERT_TRUE(map.FindPath(map.NodeAt(290, 260, false), well.mFrom, nullptr, way));
    ASSERT_GE(way.size(), 9u);
    way.push_back(down);
    const GameType was = GetGameType();
    SetGameType(GameType::eAo);
    EXPECT_EQ(BotCore::WayLine(map, way, Gait::eRun).size(), 2u); // (not in Oddysee)
    SetGameType(GameType::eAe);
    const BotCore::Line run = BotCore::WayLine(map, way, Gait::eRun);
    ASSERT_EQ(run.size(), 1u);
    EXPECT_TRUE(run[0].mRunsOn);
    EXPECT_FALSE(run[0].mLeft);
    const auto live = [](const BotCore::Fact&) { return std::function<bool()>([]() { return true; }); };
    const std::vector<LineStep> steps = BotCore::ToAskLine(BotCore::Who::Abe(), run, map, live);
    ASSERT_GE(steps.size(), 3u);
    EXPECT_EQ(steps[0].mUntilBits, static_cast<u32>(Btn::eRun | Btn::eRight));
    EXPECT_EQ(steps[1].mUntilBits, static_cast<u32>(Btn::eUp));
    EXPECT_EQ(BotCore::WayLine(map, way, Gait::eWalk).size(), 2u);
    way.erase(way.begin(), way.end() - 3);
    EXPECT_FALSE(BotCore::WayLine(map, way, Gait::eRun).back().mRunsOn);
    SetGameType(was);
}

// He as the game walks him (Abe::Motion_1_WalkLoop): nine turns a stride, and with four of them left (as Mines 2 showed: let go 11 pixels before the cell he went on) the key of the turn before says whether another one follows. The well
// has him when he stands on its cell with up held
struct StridesToTheWell final
{
    static const s32 kStride = 9;
    static const s32 kDecides = 4;
    s32 mCell; // from the well, the one he stands on or is on his way to
    s32 mGrid;
    s32 mWay = 0;
    s32 mLeft = 0; // turns of the stride
    u32 mHeld = 0;
    bool mInWell = false;

    s32 Off() const { return mCell * mGrid - mWay * mGrid * mLeft / kStride; } // pixels from the well
    bool Stands() const { return mLeft == 0; }
    void Turn(u32 bits)
    {
        const s32 way = (mHeld & Btn::eLeft) ? -1 : (mHeld & Btn::eRight) ? 1 : 0;
        mInWell = mInWell || (Stands() && mCell == 0 && (mHeld & Btn::eUp) != 0);
        if (Stands() && way != 0)
        {
            mWay = way;
            mCell += way;
            mLeft = kStride;
        }
        else if (!Stands())
        {
            mGoesOn = mLeft == kDecides ? way == mWay : mGoesOn;
            mLeft--;
            if (mLeft == 0 && mGoesOn)
            {
                mCell += mWay;
                mLeft = kStride;
            }
        }
        mHeld = bits;
    }

private:
    bool mGoesOn = false;
};

// Where the slide ends a cell before the well, or beyond it, he walks to it and stops on it (Mines 2: he let go too late, walked past and hopped there for ever)
TEST(BotCoreVault, ASlideThatEndsBesideTheWellIsWalkedToItsEnd)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(250, 60, 400, 60, 0));
    NavGraph map;
    map.Build(in);
    NavEdge well;
    well.mKind = EdgeKind::eWell;
    well.mFrom = map.NodeAt(440, 260, false);
    well.mTo = map.NodeAt(340, 60, false);
    const s32 at = map.Nodes()[static_cast<std::size_t>(well.mFrom)].mX;
    const s32 grid = NavGraph::GridStep(false);
    for (const bool left : {false, true})
    {
        for (const s32 cells : {-2, -1, 0, 1, 2})
        {
            StridesToTheWell him;
            him.mCell = cells;
            him.mGrid = grid;
            const auto live = [&him, at](const BotCore::Fact& fact) {
                const s32 x = fact.mValue / 2; // packing: HeReaches
                const bool goesLeft = fact.mValue % 2 != 0;
                if (fact.mKey == BotCore::HeReaches(0, false).mKey)
                {
                    return std::function<bool()>([&him, at, x, goesLeft]() { return goesLeft ? at + him.Off() <= x : at + him.Off() >= x; });
                }
                return fact == BotCore::HeStands() ? std::function<bool()>([&him]() { return him.Stands(); }) : std::function<bool()>([&him]() { return him.mInWell; });
            };
            std::vector<LineStep> steps = BotCore::IntoWell::Steps(map, well, left, live);
            const auto slid = std::find_if(steps.begin(), steps.end(), [](const LineStep& step) { return step.mUntilName == "slid into the well"; });
            ASSERT_NE(slid, steps.end());
            steps.erase(steps.begin(), slid + 1);
            LinePlayer player;
            player.Begin(steps);
            for (s32 turn = 0; turn < 200 && !him.mInWell; turn++)
            {
                u32 bits = 0;
                AbeState abe = HeStandsAt(at + him.Off());
                abe.mY = 260;
                player.Turn(abe, bits);
                him.Turn(bits);
            }
            EXPECT_TRUE(him.mInWell) << (left ? "left " : "right ") << cells << " cells off, he is at " << him.Off();
        }
    }
}

// Off the end of a floor he may catch a ledge that is not the one the map has him come to: up held then brings him on to that one, and on he jumps, up held, until he is
// dead. The wait ends as soon as his hands are on it, alive, and the map learns the ledge from that. By a ledge of the right floor he is waited for
TEST(BotCoreVault, TheWaitToLandEndsAtOnceWhenHeHangsFromAnotherLedge)
{
    for (const EdgeKind kind : {EdgeKind::eHop, EdgeKind::eFall, EdgeKind::eRunJump, EdgeKind::eHoistUp})
    {
        NavEdge edge;
        edge.mKind = kind;
        edge.mTo = 5;
        for (const bool there : {false, true})
        {
            const std::vector<LineStep> steps = BotCore::EdgeSteps(edge, NavNode(), [there](const BotCore::Fact& fact) {
                const bool hangs = fact == BotCore::HangsBy(-1) || (fact == BotCore::HangsBy(5) && there);
                return std::function<bool()>([hangs]() { return hangs; });
            });
            const auto up = std::find_if(steps.begin(), steps.end(), [](const LineStep& step) { return step.mUntilBits == static_cast<u32>(Btn::eUp); });
            ASSERT_NE(up, steps.end());
            LinePlayer player;
            player.Begin({*up});
            s32 turns = 0;
            for (u32 bits = 0; turns < 40 && !player.TimedOut(); turns++)
            {
                player.Turn(HeStandsAt(100), bits);
            }
            const bool inVain = !there && kind != EdgeKind::eHoistUp;
            EXPECT_EQ(player.TimedOut(), inVain) << static_cast<s32>(kind) << there;
            EXPECT_TRUE(!inVain || turns <= 2) << turns;
            EXPECT_TRUE(!inVain || player.TimedOutFact() == BotCore::FactText(BotCore::ComesUpOn(5)));
        }
    }
}

// A Fleech is owed: it ended him beyond a passage he was put back before (Mudanchee 8). The chant leaves it where it is, and he is unseen: that is all it is for. A lure of the
// same Fleech owes that it is gone from its screen, as before
TEST(BotCoreVault, ToBeUnseenOwesNoCreatureAMove)
{
    NavGraph map;
    map.Build(OneFloor());
    World world;
    Entity fleech = LockAt(560, 7, 0, false);
    fleech.mKind = EntityKind::eFleech;
    world.mEntities = {LockAt(300, 9, 90, true), fleech};
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[6].mX), map);
    BotCore::PossibleActions offers;
    BotCore::Vanish::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    const auto unseen = std::find_if(offers.All().begin(), offers.All().end(), [](const auto& offer) { return offer->Text() == "Be unseen"; });
    ASSERT_NE(unseen, offers.All().end());
    const BotCore::Facts changes = (*unseen)->ExpectedResult();
    const BotCore::Facts later = (*unseen)->ComesLater();
    EXPECT_TRUE(Has(changes, BotCore::Changed(BotCore::NumberOfGuid(fleech.mGuid)))); // (the planner may count on it still)
    EXPECT_TRUE(Has(later, BotCore::Changed(BotCore::NumberOfGuid(fleech.mGuid))));
    EXPECT_FALSE(Has(later, BotCore::Unseen()));
    EXPECT_EQ(later.size() + 1, changes.size());
}

// He has the power and a Fleech sleeps by the lock at the far end of the floor: the chant lasts a while only, so it stands in the plan after the way there, directly before the slap
// that owes the Fleech. Where the way itself owes it, the chant comes first as the search had it
TEST(BotCoreVault, TheChantStandsDirectlyBeforeTheFirstStepThatOwesIt)
{
    NavInput in = OneFloor();
    in.mLines = {Line(250, 260, 760, 260, 0)};
    NavGraph map;
    map.Build(in);
    World world;
    Entity fleech = LockAt(map.Nodes()[map.Nodes().size() - 2].mX, 7, 0, false);
    fleech.mKind = EntityKind::eFleech;
    world.mEntities = {LockAt(map.Nodes()[map.Nodes().size() - 3].mX, 22, 41, false), fleech};
    world.mInvisCharge = true;
    const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[1].mX), map);
    // (in whichever order the search comes by them: the chant first, or the way)
    BotCore::PossibleActions chantFirst;
    BotCore::Vanish::Find(view, chantFirst);
    BotCore::PullLever::Find(view, chantFirst);
    BotCore::Go::Find(view, chantFirst);
    BotCore::PossibleActions wayFirst;
    BotCore::Go::Find(view, wayFirst);
    BotCore::PullLever::Find(view, wayFirst);
    BotCore::Vanish::Find(view, wayFirst);
    const auto planWithANeverOf = [&](const BotCore::PossibleActions& offers, const std::string& action) {
        BotCore::Never never;
        never.mAction = action;
        BotCore::Never::Stopper stopper;
        stopper.mType = ReliveTypes::eFleech;
        stopper.mTlv = fleech.mGuid;
        never.mStoppers = {stopper};
        never.mStopperId = BotCore::NumberOfGuids({fleech.mGuid});
        const Goap::Plan plan = BotCore::Plan().Make(view, {BotCore::SwitchIs(41, 1)}, offers, {never});
        std::vector<std::string> texts;
        for (const s32 step : plan.mSteps)
        {
            texts.push_back(offers.All()[static_cast<std::size_t>(step)]->Text());
        }
        return texts;
    };
    for (const BotCore::PossibleActions* offers : {&chantFirst, &wayFirst})
    {
        EXPECT_EQ(planWithANeverOf(*offers, "Slap lock#22"), (std::vector<std::string>{"Go to place 2#22", "Be unseen", "Slap lock#22"}));
        EXPECT_EQ(planWithANeverOf(*offers, "Go to place 2#22"), (std::vector<std::string>{"Be unseen", "Go to place 2#22", "Slap lock#22"}));
    }
}

// The last lock is slapped with a Scrab on his floor: he waits for the door on another floor, or here where nobody is about
TEST(BotCoreVault, WithAHunterAboutHeWaitsForTheDoorOnAnotherFloor)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    in.mFeatures = {hoist};
    NavGraph map;
    map.Build(in);
    World world;
    Entity scrab = LockAt(560, 7, 0, false);
    scrab.mKind = EntityKind::eScrab;
    BotCore::Works works;
    works.mSwitch = 605003;
    works.mInputs = {213, 214};
    const BotCore::AllOn allOn(works, -1);
    const AbeState he = HeStandsAt(map.Nodes()[6].mX);
    EXPECT_EQ(allOn.InputToPerform(BotCore::WorldView(world, he, map)).size(), 1u);
    world.mEntities = {scrab};
    const BotCore::WorldView view(world, he, map);
    const BotCore::Lines lines = allOn.InputToPerform(view);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[1].back().mFact, BotCore::SwitchIs(605003, 1));
    EXPECT_GT(lines[1].size(), 1u);
    EXPECT_EQ(map.Nodes()[static_cast<std::size_t>(allOn.EndCell(view, 1))].mY, 160);
    EXPECT_EQ(allOn.EndCell(view, 0), view.CellOf(BotCore::Who::Abe()));
}

// A Scrab is about on the lock's floor: slapped, he is off to a floor it does not come to, in the same breath
TEST(BotCoreVault, WithAScrabOnItsFloorTheLockMayBeSlappedAndLeft)
{
    NavInput in = OneFloor();
    in.mLines.push_back(Line(250, 160, 400, 160, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 376, 160, 400, 260);
    hoist.mDir = 2;
    in.mFeatures = {hoist};
    NavGraph map;
    map.Build(in);
    World world;
    world.mBeastsAreTaken = true;
    Entity scrab = LockAt(600, 7, 0, false);
    scrab.mKind = EntityKind::eScrab;
    world.mEntities = {LockAt(map.Nodes()[7].mX, 21, 40, false), scrab};
    for (const bool about : {true, false})
    {
        if (!about)
        {
            world.mEntities.pop_back();
        }
        const BotCore::WorldView view(world, HeStandsAt(map.Nodes()[6].mX), map);
        BotCore::PossibleActions offers;
        BotCore::PullLever::Find(view, offers);
        // (each has one line: with two the runner could not play it on with the way there)
        ASSERT_EQ(offers.All().size(), about ? 2u : 1u);
        const auto ends = [&](std::size_t at) { return map.Nodes()[static_cast<std::size_t>(offers.All()[at]->EndCell(view, 0))].mY; };
        ASSERT_EQ(offers.All()[0]->InputToPerform(view).size(), 1u);
        EXPECT_EQ(ends(0), 260);
        if (about)
        {
            ASSERT_EQ(offers.All()[1]->InputToPerform(view).size(), 1u);
            EXPECT_GT(offers.All()[1]->InputToPerform(view)[0].size(), offers.All()[0]->InputToPerform(view)[0].size());
            EXPECT_GT(offers.All()[1]->Cost(map), offers.All()[0]->Cost(map));
            EXPECT_NE(offers.All()[1]->Text(), offers.All()[0]->Text());
            EXPECT_EQ(ends(1), 160);
        }
    }
}

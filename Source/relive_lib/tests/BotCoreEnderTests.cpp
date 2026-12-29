#include "BotTestsShared.hpp"
#include "Bot/Actions/Action.hpp"
#include "Bot/Actions/Sligs/EmptyKennel.hpp"
#include "Bot/Actions/Sligs/TakeOver.hpp"
#include "Bot/Actions/Use/StepOn.hpp"
#include "Bot/Actions/Use/TeleportOn.hpp"
#include "Bot/Moves/Line.hpp"
#include "Bot/Run/Runner.hpp"
#include "Bot/Moves/SligPilot.hpp"
#include "Bot/World/WorldView.hpp"
#include "Bot/World/World.hpp"
#include "GameType.hpp"
#include "../AliveLibAE/Slig.hpp"
#include <algorithm>

// A room that a clock runs in: plates that teleport a Slig too, a kennel shot at in single shots, a run that begins as he lands, a teleporter several switches work.

class InExoddus final
{
public:
    InExoddus() : mBefore(GetGameType())
    {
        SetGameType(GameType::eAe);
    }
    ~InExoddus()
    {
        SetGameType(mBefore);
    }

private:
    GameType mBefore;
};

static NavFeature Teleporter(s32 x, s32 y, s32 id, s32 other, s32 switchId)
{
    NavFeature f = Feature(FeatureKind::eTeleporter, x - 35, y - 60, x + 35, y + 4);
    f.mA = id;
    f.mB = other;
    f.mSwitch = switchId;
    f.mGuid = Guid::NewGuid();
    return f;
}

// A floor and one over it, with a teleporter from the lower one's x 500 to the upper one's x 325 and a plate in it (its switch, and who sets it off)
static NavInput TwoFloorsAndAPlate(s32 plateSwitch, bool anyone)
{
    NavInput in;
    in.mPath = 5;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines = {Line(250, 260, 610, 260, 0), Line(250, 60, 400, 60, 0)};
    NavFeature from = Teleporter(500, 260, 3, 4, 185);
    NavFeature to = Teleporter(325, 60, 4, 0, 0);
    from.mDestCamera = to.mCamera;
    NavFeature plate = Feature(FeatureKind::ePlate, 488, 240, 512, 264);
    plate.mSwitch = plateSwitch;
    plate.mB = anyone ? 1 : 0;
    in.mFeatures = {from, to, plate};
    return in;
}

static AbeState StandsAt(s32 x, s32 y)
{
    AbeState abe;
    abe.mValid = true;
    abe.mOnGround = true;
    abe.mMove = Move::eIdle;
    abe.mPath = 5;
    abe.mX = x;
    abe.mY = y;
    return abe;
}

static AbeState SligBodyAt(s32 x, s32 y, eSligMotions motion)
{
    AbeState slig = StandsAt(x, y);
    slig.mMotion = static_cast<s16>(motion);
    slig.mHealthFp = FP_FromInteger(1).fpValue;
    return slig;
}

TEST(BotCoreEnder, ASligGoesByThePlateThatAnyoneSetsOff)
{
    for (const bool anyone : {true, false})
    {
        NavGraph map;
        map.Build(TwoFloorsAndAPlate(185, anyone));
        const BotCore::WorldView view(World(), StandsAt(300, 260), map);
        const s32 from = map.NodeAt(600, 260, false);
        const s32 to = map.NodeAt(375, 60, false);
        ASSERT_GE(from, 0);
        ASSERT_GE(to, 0);
        EXPECT_GE(view.WalkFrames(from, to), 0); // (Abe does either way)
        EXPECT_EQ(view.SligsWay(from, to).empty(), !anyone);
    }
}

// The walk to the plate and the teleport are one step: it is gone as it comes on to the plate, and is not walked back to it from where it comes out
TEST(BotCoreEnder, TheWalkOnToThePlateEndsWhereItIsPut)
{
    const InExoddus game;
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(185, true));
    const BotCore::WorldView view(World(), StandsAt(300, 260), map);
    const std::vector<s32> way = view.SligsWay(map.NodeAt(600, 260, false), map.NodeAt(325, 60, false));
    ASSERT_FALSE(way.empty());
    const BotCore::LiveFact live = [](const BotCore::Fact&) { return []() { return false; }; };
    const std::vector<LineStep> steps = BotCore::ToAskLine(BotCore::Who::Slig(1), BotCore::WayLine(map, way, Gait::eRun), map, live);
    ASSERT_EQ(steps.size(), 1u);
    ASSERT_TRUE(steps[0].mDrive);
    u32 bits = 0;
    steps[0].mDrive->Start(SligBodyAt(600, 260, eSligMotions::Motion_0_StandIdle));
    EXPECT_EQ(steps[0].mDrive->Step(SligBodyAt(600, 260, eSligMotions::Motion_0_StandIdle), bits), PilotStatus::eRunning);
    EXPECT_NE(bits & Btn::eLeft, 0u);
    // (it slides to a stand there, then it stands)
    EXPECT_EQ(steps[0].mDrive->Step(SligBodyAt(325, 60, eSligMotions::Motion_8_SlidingToStand), bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(steps[0].mDrive->Step(SligBodyAt(325, 60, eSligMotions::Motion_0_StandIdle), bits), PilotStatus::eDone);
}

TEST(BotCoreEnder, ASligThatStandsOnAPlateThatDoesNothingFailsTheStep)
{
    const InExoddus game;
    const auto drive = BotCore::SligPilot::ByAPlate(500, 325, 60);
    u32 bits = 0;
    drive->Start(SligBodyAt(500, 260, eSligMotions::Motion_0_StandIdle));
    PilotStatus status = PilotStatus::eRunning;
    for (s32 i = 0; i < 200 && status == PilotStatus::eRunning; i++)
    {
        status = drive->Step(SligBodyAt(500, 260, eSligMotions::Motion_0_StandIdle), bits);
        EXPECT_EQ(bits, 0u);
    }
    EXPECT_EQ(status, PilotStatus::eFailed);
}

// The trigger is let go of before the gun kicks the Slig back (here no game has a timer for it: in each round), and pulled again once it stands; done only standing
TEST(BotCoreEnder, ItFiresShotByShotUntilTheKennelIsEmpty)
{
    const InExoddus game;
    bool empty = false;
    const auto drive = BotCore::SligPilot::ShotsUntil([&empty]() { return empty; }, 100);
    u32 bits = 0;
    drive->Start(SligBodyAt(500, 260, eSligMotions::Motion_0_StandIdle));
    for (s32 shot = 0; shot < 3; shot++)
    {
        EXPECT_EQ(drive->Step(SligBodyAt(500, 260, eSligMotions::Motion_0_StandIdle), bits), PilotStatus::eRunning);
        EXPECT_EQ(bits, static_cast<u32>(Btn::eThrow));
        EXPECT_EQ(drive->Step(SligBodyAt(500, 260, eSligMotions::Motion_6_Shoot), bits), PilotStatus::eRunning);
        EXPECT_EQ(bits, 0u);
    }
    empty = true;
    EXPECT_EQ(drive->Step(SligBodyAt(500, 260, eSligMotions::Motion_6_Shoot), bits), PilotStatus::eRunning);
    EXPECT_EQ(bits, 0u);
    EXPECT_EQ(drive->Step(SligBodyAt(500, 260, eSligMotions::Motion_0_StandIdle), bits), PilotStatus::eDone);
    EXPECT_EQ(bits, 0u);
}

TEST(BotCoreEnder, AKeenRunIsPressedWhileHeLandsAndTurns)
{
    for (const bool keen : {true, false})
    {
        AbeState abe = StandsAt(300, 260);
        abe.mFacingLeft = true;
        abe.mMove = Move::eBusy;
        Prim run = Prim::MoveTo(500, Gait::eRun);
        run.mKeen = keen;
        Pilot pilot;
        u32 bits = 0;
        pilot.Start(run, abe);
        pilot.Step(abe, bits);
        EXPECT_EQ(bits, keen ? static_cast<u32>(Btn::eRight | Btn::eRun) : 0u);
        abe.mMove = Move::eTurn;
        pilot.Step(abe, bits);
        EXPECT_EQ((bits & Btn::eRun) != 0, keen);
    }
}

static BotCore::Lever ZoneAt(const NavGraph& map, s32 x, s32 y)
{
    BotCore::Lever zone;
    zone.mId = 12;
    zone.mKind = BotCore::Lever::Kind::eStep;
    zone.mSwitch = 112;
    zone.mStands = {{map.NodeAt(x, y, false), false}};
    zone.mFollow = {BotCore::SwitchIs(114, 1), BotCore::SwitchIs(113, 1), BotCore::SwitchIs(117, 1)};
    return zone;
}

TEST(BotCoreEnder, WithAHunterOnHisScreenAStepIsAlsoRunFromTheFirstTurn)
{
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(185, true));
    BotCore::WorldView view(World(), StandsAt(300, 260), map);
    const BotCore::Lever zone = ZoneAt(map, 450, 260);
    view.AddStep(zone);
    const BotCore::StepOn step(zone);
    const auto keen = [](const BotCore::Lines& lines) { return std::count_if(lines.begin(), lines.end(), [](const BotCore::Line& line) { return !line.empty() && line[0].mKeen; }); };
    const std::size_t gaits = step.InputToPerform(view).size();
    EXPECT_EQ(keen(step.InputToPerform(view)), 0);
    BotCore::Hunter slog;
    slog.mId = 4;
    slog.mCell = map.NodeAt(325, 260, false);
    view.Add(slog);
    const BotCore::Lines lines = step.InputToPerform(view);
    ASSERT_EQ(lines.size(), gaits + 1);
    EXPECT_EQ(keen(lines), 1);
    EXPECT_TRUE(lines.back()[0].mKeen); // (after the gaits: what works without it stays the way)
    EXPECT_EQ(step.EndCell(view, gaits), map.NodeAt(450, 260, false));
}

// What timers turn after the step is not stood for where that is the end of him: every one of those waits is the last wait
TEST(BotCoreEnder, TheWaitsForWhatComesByItselfAreAllTheLastWait)
{
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(185, true));
    BotCore::WorldView view(World(), StandsAt(300, 260), map);
    const BotCore::Lever zone = ZoneAt(map, 450, 260);
    view.AddStep(zone);
    const BotCore::StepOn step(zone);
    const BotCore::LiveFact live = [](const BotCore::Fact&) { return []() { return false; }; };
    ASSERT_FALSE(step.InputToPerform(view).empty());
    const std::vector<LineStep> line = BotCore::ToAskLine(BotCore::Who::Abe(), step.InputToPerform(view)[0], map, live);
    ASSERT_GT(line.size(), 4u);
    const s32 its = static_cast<s32>(line.size()) - 4; // the wait for its own switch
    for (s32 at = 0; at < static_cast<s32>(line.size()); at++)
    {
        Answer answer;
        Answer::Stop stop;
        stop.mKind = StopKind::eAbeDead;
        stop.mPrim = at;
        answer.mStops = {stop};
        EXPECT_EQ(BotCore::Runner::DiedInTheLastWait(step, answer, line), at > its) << at;
    }
}

TEST(BotCoreEnder, AHeldSligShootsAKennelOfExoddusFromWhereItStands)
{
    const InExoddus game;
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(185, true));
    BotCore::WorldView view(World(), StandsAt(300, 260), map);
    BotCore::Kennel kennel;
    kennel.mId = 77;
    kennel.mGuid = Guid::NewGuid();
    kennel.mCell = map.NodeAt(600, 260, false);
    kennel.mMore = 15;
    kennel.mSwitch = 112;
    view.Add(kennel);
    view.PretendAt(BotCore::Who::Slig(5), map.NodeAt(300, 260, false));
    const BotCore::Lines lines = BotCore::EmptyKennel(5, kennel, false).InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    for (const BotCore::Line& line : lines)
    {
        EXPECT_TRUE(std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eByItsPilot; }));
        EXPECT_TRUE(std::none_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eHoldUntil; }));
    }
}

// Abe stands on that floor: first the cells between him and the kennel, whichever is nearer to the Slig
TEST(BotCoreEnder, WithAbeOnTheKennelsFloorTheSligStandsBetweenThem)
{
    const InExoddus game;
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(185, true));
    for (const s32 at : {600, 275}) // (the kennel on either side)
    {
        BotCore::WorldView view(World(), StandsAt(425, 260), map);
        BotCore::Kennel kennel;
        kennel.mId = 77;
        kennel.mCell = map.NodeAt(at, 260, false);
        view.Add(kennel);
        view.PretendAt(BotCore::Who::Slig(5), view.CellOf(BotCore::Who::Abe()));
        const BotCore::Lines lines = BotCore::EmptyKennel(5, kennel, false).InputToPerform(view);
        ASSERT_FALSE(lines.empty());
        const s32 x = map.Nodes()[static_cast<std::size_t>(lines[0][0].mCell)].mX;
        EXPECT_EQ(x > 425, at > 425) << x;
    }
}

// A gate is shut before the kennel yet: the first line of each cell waits for it in its place, and the next one does not. Open, there is one line and no wait for it
TEST(BotCoreEnder, TheSligWaitsForTheGateBeforeItFires)
{
    const InExoddus game;
    NavInput in = TwoFloorsAndAPlate(185, true);
    NavFeature gate = Feature(FeatureKind::eBarrier, 525, 200, 550, 264);
    gate.mGuid = Guid::NewGuid();
    gate.mSwitch = 114;
    gate.mStartClosed = true;
    gate.mSolid = true;
    in.mFeatures.push_back(gate);
    NavGraph map;
    map.Build(in);
    for (const bool open : {false, true})
    {
        World world;
        world.mSwitches[114] = open ? 1 : 0;
        BotCore::WorldView view(world, StandsAt(300, 260), map);
        BotCore::Kennel kennel;
        kennel.mId = 77;
        kennel.mCell = map.NodeAt(600, 260, false);
        view.Add(kennel);
        view.PretendAt(BotCore::Who::Slig(5), map.NodeAt(325, 260, false));
        const BotCore::Lines lines = BotCore::EmptyKennel(5, kennel, false).InputToPerform(view);
        ASSERT_GE(lines.size(), 2u);
        const auto waits = [](const BotCore::Line& line) { return std::any_of(line.begin(), line.end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil && step.mFact == BotCore::SwitchIs(114, 1); }); };
        EXPECT_EQ(waits(lines[0]), !open);
        EXPECT_FALSE(waits(lines[1]));
        EXPECT_EQ(lines[0][0].mCell == lines[1][0].mCell, !open);
    }
}

// A Slig of a spawner that makes another is not gone for good when it is let go: the line ends when he stands there himself again
TEST(BotCoreEnder, LettingGoOfASligThatComesAgainEndsWithHimOnHisFeet)
{
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(159, false));
    for (const bool again : {true, false})
    {
        World world;
        Entity slig = MakeEntity(EntityKind::eSlig, 40, 488, 240, 512, 260);
        slig.mSpawner = again;
        world.mEntities = {slig};
        ::Bot::SligAt held;
        held.mId = 40;
        held.mX = 500;
        held.mY = 260;
        held.mPossessed = true;
        world.mSligs.push_back(held);
        const BotCore::WorldView view(world, StandsAt(300, 260), map);
        BotCore::PossibleActions offers;
        BotCore::Leave::Find(view, offers);
        ASSERT_EQ(offers.All().size(), 1u);
        EXPECT_EQ(offers.All()[0]->InputToPerform(view)[0].back().mFact, again ? BotCore::HeStands() : BotCore::Dead(40));
        EXPECT_EQ(offers.All()[0]->ComesLater().empty(), !again);
    }
}

// The plate's switch is one of several that work the teleporter it lies in: it brings him up once the others are on
TEST(BotCoreEnder, ATeleporterThatSeveralSwitchesWorkIsTakenByItsPlateLast)
{
    NavGraph map;
    map.Build(TwoFloorsAndAPlate(159, false));
    World world;
    Entity plate = MakeEntity(EntityKind::eFootSwitch, 60, 488, 240, 512, 264);
    plate.mSwitch = 159;
    Entity lock = MakeEntity(EntityKind::eSpiritLock, 61, 363, 40, 387, 60);
    lock.mGuid = Guid::NewGuid();
    lock.mSwitch = 155;
    Entity all = MakeEntity(EntityKind::eSwitchLogic, 62, 600, 300, 624, 320);
    all.mSwitch = 185;
    all.mInputs[0] = 198;
    all.mInputs[1] = 159;
    world.mEntities = {plate, lock, all};
    const BotCore::WorldView view(world, StandsAt(300, 260), map);
    ASSERT_EQ(view.AllWorks().size(), 1u);
    BotCore::PossibleActions offers;
    BotCore::TeleportOn::Find(view, offers);
    ASSERT_FALSE(offers.All().empty());
    const BotCore::Action& up = *offers.All()[0];
    EXPECT_EQ(up.Preconditions(), BotCore::Facts{BotCore::SwitchIs(198, 1)});
    const BotCore::Lines lines = up.InputToPerform(view);
    ASSERT_FALSE(lines.empty());
    EXPECT_TRUE(std::any_of(lines[0].begin(), lines[0].end(), [](const BotCore::Step& step) { return step.mKind == BotCore::Step::Kind::eUntil; }));
}

// The level's rectangle of a plate ends a pixel over the floor (Bonewerkz' plate before the Slogs' door): who stands on it the plate asks with its own box, which the
// map has, so the cell under it is where he steps on it
TEST(BotCoreEnder, APlateWhoseRectangleEndsOverTheFloorIsSteppedOnByItsOwnBox)
{
    NavInput in = TwoFloorsAndAPlate(159, false);
    const Guid guid = Guid::NewGuid();
    in.mFeatures[2].mGuid = guid;
    NavGraph map;
    map.Build(in);
    World world;
    Entity plate = MakeEntity(EntityKind::eFootSwitch, 60, 488, 239, 512, 259);
    plate.mGuid = guid;
    plate.mSwitch = 159;
    world.mEntities = {plate};
    const BotCore::WorldView view(world, StandsAt(300, 260), map);
    ASSERT_EQ(view.Steps().size(), 1u);
    ASSERT_FALSE(view.Steps()[0].mStands.empty());
    for (const BotCore::Lever::Stand& stand : view.Steps()[0].mStands)
    {
        const NavNode& node = map.Nodes()[static_cast<std::size_t>(stand.mCell)];
        EXPECT_EQ(node.mY, 260);
        EXPECT_TRUE(node.mX > 488 && node.mX < 512);
    }
    BotCore::PossibleActions offers;
    BotCore::StepOn::Find(view, offers);
    EXPECT_EQ(offers.All().size(), 1u);
}

#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"

// AE, the Barracks' path 1: Slig#13005 walking 87..187 on the floor of 1240 was given no beat: the last pair found was not around it
TEST(BotSligBeat, ThePairNearestTheSligIsTakenWhenTheLastFoundGivesNone)
{
    using B = SligBeat::Bound;
    // 87..187 on the floor of 1240, and a left bound of the same id on a screen above at 600 (found last): the last left is right of the last right
    const std::vector<B> bounds = {{false, 9, 87, 1200, 100, 1240}, {true, 9, 175, 1200, 187, 1240}, {false, 9, 600, 400, 612, 440}};
    s32 lo = 0;
    s32 hi = 0;
    s32 turn = 0;
    // AE's own way finds 600 and 187, no pair: the nearest pair around a Slig at 130 is taken
    SligBeat::Choose(bounds, 9, 130, 1240, false, lo, hi, &turn);
    EXPECT_EQ(lo, 87);
    EXPECT_EQ(hi, 187);
    EXPECT_EQ(turn, 175);
    // and the nearest alone, as AO has it, is the same
    lo = hi = 0;
    SligBeat::Choose(bounds, 9, 130, 1240, true, lo, hi, nullptr);
    EXPECT_EQ(lo, 87);
    EXPECT_EQ(hi, 187);
    // none when there is no pair of its id
    lo = hi = 0;
    SligBeat::Choose(bounds, 4, 130, 1240, false, lo, hi, nullptr);
    EXPECT_EQ(lo, 0);
    EXPECT_EQ(hi, 0);
}

TEST(BotZone, AZoneThatSetsASwitchWhenHeIsInItIsAThingToDoWhereACellIsInIt)
{
    // A floor from 0 to 400 at 100, and over 200 to 250 of it a zone that sets switch 77 (the Barracks' path 14:
    // the trap door at 1700,1420 is opened by the zone he drops into)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 200, 80, 250, 104);
    zone.mSwitch = 77;
    zone.mA = 0;
    in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(in);
    const World world;
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 100, false), nullptr);
    s32 found = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& step = d.mSteps[a.mTag];
        if (step.mKind != StepKind::eZone)
        {
            continue;
        }
        found++;
        EXPECT_EQ(step.mOther, 77u);
        // (a cell of the floor that is in it)
        EXPECT_GE(g.Nodes()[step.mEdge].mX, 200);
        EXPECT_LE(g.Nodes()[step.mEdge].mX, 250);
        EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(77), 0}), a.mPre.end());
        EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(77), 1}), a.mEffects.end());
    }
    EXPECT_EQ(found, 1);
    // Not one that is over no cell (up off the floor), one that sets its switch off, or one whose switch is on
    const auto count = [&world](const NavInput& input, const World& w)
    {
        NavGraph graph;
        graph.Build(input);
        const Domain domain = Domain::Build(graph, w, graph.NodeAt(12, 100, false), nullptr);
        s32 n = 0;
        for (const Goap::Action& a : domain.mActions)
        {
            n += domain.mSteps[a.mTag].mKind == StepKind::eZone ? 1 : 0;
        }
        return n;
    };
    NavInput high = in;
    high.mFeatures[0].mY1 = 20;
    high.mFeatures[0].mY2 = 60;
    EXPECT_EQ(count(high, world), 0);
    NavInput off = in;
    off.mFeatures[0].mA = 1;
    EXPECT_EQ(count(off, world), 0);
    World on;
    on.mSwitches[77] = 1;
    EXPECT_EQ(count(in, on), 0);
    EXPECT_EQ(count(in, world), 1);
}

TEST(BotSligLock, DISABLED_ASligsWayGoesAlongFloorsAndOffTheirEndsAndSaysWhichGatesItNeeds)
{
    NavGraph g;
    g.Build(SligLockRoom());
    const World world = SligLockWorld();
    const s32 start = Domain::SligNode(g, world.mEntities[1]);
    ASSERT_EQ(start, g.NodeAt(212, 200, false));
    const auto at = [&](std::size_t lock)
    {
        return [&g, &world, lock](s32 n)
        {
            return Domain::AtSligLock(g, world.mEntities[lock], n);
        };
    };
    // (a Slig the map puts in the air over a floor is not on that floor; one a spawner makes comes down to it)
    Entity boxed = MakeEntity(EntityKind::eSlig, 9, 212, 120, 236, 144);
    EXPECT_LT(Domain::SligNode(g, boxed), 0);
    boxed.mSwitch = 7;
    EXPECT_EQ(Domain::SligNode(g, boxed), start);
    // To the first lock: along its floor, nothing shut on the way
    std::vector<Goap::Fact> gates;
    const std::vector<s32> near = Domain::SligWay(g, start, at(2), &gates, nullptr);
    ASSERT_FALSE(near.empty());
    EXPECT_TRUE(gates.empty());
    EXPECT_TRUE(Domain::AtSligLock(g, world.mEntities[2], g.Edges()[near.back()].mTo));
    // To the second: through the gate and off the end of the floor
    const std::vector<s32> far = Domain::SligWay(g, start, at(3), &gates, nullptr);
    ASSERT_FALSE(far.empty());
    ASSERT_EQ(gates.size(), 1u);
    EXPECT_TRUE(HasFact(gates, Key::Switch(20), 1));
    bool drops = false;
    for (s32 idx : far)
    {
        drops = drops || g.Edges()[idx].mKind == EdgeKind::eFall;
    }
    EXPECT_TRUE(drops);
    // And none back up: it can't climb
    const s32 below = g.NodeAt(812, 300, false);
    ASSERT_GE(below, 0);
    EXPECT_TRUE(Domain::SligWay(g, below, at(2), &gates, nullptr).empty());
    // (where it is already there, there is no way to go)
    EXPECT_TRUE(Domain::SligWay(g, g.NodeAt(312, 200, false), at(2), nullptr, nullptr).empty());
}

TEST(BotSligLock, DISABLED_AsThingsStandOnlyAnOpenGateIsGoneThrough)
{
    NavGraph g;
    g.Build(SligLockRoom());
    World world = SligLockWorld();
    const s32 start = Domain::SligNode(g, world.mEntities[1]);
    const auto second = [&](s32 n)
    {
        return Domain::AtSligLock(g, world.mEntities[3], n);
    };
    EXPECT_TRUE(Domain::SligWay(g, start, second, nullptr, &world).empty());
    world.mSwitches[20] = 1;
    EXPECT_FALSE(Domain::SligWay(g, start, second, nullptr, &world).empty());
}

TEST(BotSligLock, DISABLED_ALockIsOpenedWithTheSligItsLeverCalls)
{
    NavGraph g;
    g.Build(SligLockRoom());
    World world = SligLockWorld();
    const s32 abe = g.NodeAt(12, 100, false);
    const Domain d = Domain::Build(g, world, abe, nullptr);
    const Goap::Action* first = SligLockAction(d, 3);
    const Goap::Action* second = SligLockAction(d, 4);
    ASSERT_NE(first, nullptr) << d.Text();
    ASSERT_NE(second, nullptr) << d.Text();
    EXPECT_EQ(d.mSteps[first->mTag].mKind, StepKind::eSligLock);
    EXPECT_EQ(d.mSteps[first->mTag].mEntity, 3u);
    EXPECT_EQ(d.mSteps[first->mTag].mOther, 2u);
    EXPECT_EQ(d.mSteps[first->mTag].mEdge, 1);
    // The first gives its switch and wants nothing but Abe by the lever
    EXPECT_TRUE(HasFact(first->mEffects, Key::Switch(20), 1));
    EXPECT_EQ(first->mPre.size(), 1u);
    EXPECT_FALSE(HasFact(first->mEffects, Key::Mud(5), 2));
    // The second wants the gate on the Slig's way open, and the Slig it walks into is shot
    EXPECT_TRUE(HasFact(second->mPre, Key::Switch(20), 1));
    EXPECT_TRUE(HasFact(second->mEffects, Key::Switch(21), 1));
    EXPECT_TRUE(HasFact(second->mEffects, Key::Mud(5), 2));

    // One that is open already is not opened again
    world.mSwitches[20] = 1;
    EXPECT_EQ(SligLockAction(Domain::Build(g, world, abe, nullptr), 3), nullptr);
    world.mSwitches[20] = 0;
    // With an orb on the lever's screen there is no chant, so no Slig to take over
    World watched = world;
    watched.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 6, 300, 20, 324, 44));
    EXPECT_EQ(SligLockAction(Domain::Build(g, watched, abe, nullptr), 3), nullptr);
    // (an orb on another screen is nothing to it)
    watched.mEntities.back() = MakeEntity(EntityKind::eSecurityOrb, 6, 800, 20, 824, 44);
    EXPECT_NE(SligLockAction(Domain::Build(g, watched, abe, nullptr), 3), nullptr);
    // And a lock whose code is not known is left alone
    World unknown = world;
    unknown.mLockCodes.erase(3);
    EXPECT_EQ(SligLockAction(Domain::Build(g, unknown, abe, nullptr), 3), nullptr);
}

// AO, saving them, RuptureFarms' return, Zulag 3: "possess the second Slig and head off to the right ... go to the voice
// print machine", two screens off. A Slig the map puts there is walked to a lock as far as its way goes, not only from
// the screen next to it (AE keeps its reach of one screen).
TEST(BotSligLock, DISABLED_AnAoSligIsWalkedToALockSeveralScreensOff)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 3000, 300, 0));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 300, 280, 324, 304));
    Entity lock = MakeEntity(EntityKind::eSligLock, 2, 2500, 250, 2575, 304);
    lock.mSwitch = 20;
    world.mEntities.push_back(lock);
    world.mLockCodes[2] = {5, 6, 8};
    NavGraph ao;
    ao.Build(in);
    const s32 abe = ao.NodeAt(600, 300, false);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(ao, world, abe, nullptr);
    const Goap::Action* open = SligLockAction(d, 2);
    ASSERT_NE(open, nullptr) << d.Text();
    EXPECT_NE(open->mName.find("with Slig#1 taken over from"), std::string::npos) << open->mName;
    EXPECT_TRUE(HasFact(open->mEffects, Key::Switch(20), 1));
    // (with the Slig alive: not after a plan has had it shot)
    EXPECT_TRUE(HasFact(open->mPre, Key::Mud(1), 0));
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(SligLockAction(Domain::Build(ae, world, ae.NodeAt(600, 300, false), nullptr), 2), nullptr);
}

// AO, saving them, Zulag 3's path 9: "you can do anything BUT kill this Slig. A team of Commando Sligs is hiding in the
// ceiling". A Slig that doesn't shoot a Slig taken over, on the screen of a claw whose alarm lets Sligs out, is walked
// past, not met and shot: a shot there sets the alarm off.
TEST(BotSligLock, DISABLED_AnAoSligUnderAnAlarmClawIsWalkedPastNotShot)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 3000, 300, 0));
    NavGraph ao;
    ao.Build(in);
    relive::Path_SecurityClaw claw;
    claw.mAlarmSwitchId = 90;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 1, 1150, 270, 1174, 294));
    world.mTlvs.push_back(&claw);
    Entity commando = MakeEntity(EntityKind::eSlig, 2, 1160, 262, 1184, 286);
    commando.mSwitch = 90;
    world.mEntities.push_back(commando);
    world.mTlvs.push_back(nullptr);
    // (on a cell of the floor, under the claw's screen)
    s32 gx = -1000;
    for (const NavNode& n : ao.Nodes())
    {
        gx = std::abs(n.mX - 1200) < std::abs(gx - 1200) ? n.mX : gx;
    }
    ASSERT_EQ(ao.CameraOf(gx, 295), ao.CameraOf(1150, 270));
    Entity guard = MakeEntity(EntityKind::eSlig, 3, gx - 12, 280, gx + 12, 300);
    world.mEntities.push_back(guard);
    world.mTlvs.push_back(nullptr);
    const s32 from = ao.NodeAt(300, 300, false);
    ASSERT_GE(from, 0);
    const Entity& g = world.mEntities[2];
    EXPECT_TRUE(Domain::WalkedPast(ao, world, g, g.CentreX(), g.mY2));
    EXPECT_TRUE(Domain::SligsMet(ao, world, from, {}, 0).empty());

    // One that shoots a Slig taken over is met (and shot)
    world.mEntities[2].mInputs[Domain::kSligShootsPossessed] = 1;
    EXPECT_EQ(Domain::SligsMet(ao, world, from, {}, 0), std::vector<u32>{3});
    world.mEntities[2].mInputs[Domain::kSligShootsPossessed] = 0;
    // and so is one off the claw's screen
    EXPECT_FALSE(Domain::WalkedPast(ao, world, g, 2500, g.mY2));
    // or under a claw whose alarm lets nobody out
    World quiet = world;
    quiet.mEntities[1].mGone = true;
    EXPECT_EQ(Domain::SligsMet(ao, quiet, from, {}, 0), std::vector<u32>{3});
    // (AE as it was)
    NavGraph ae;
    ae.Build(in);
    EXPECT_FALSE(Domain::WalkedPast(ae, world, g, g.CentreX(), g.mY2));
}

// AO, saving them, Zulag 3's path 9: "go to the voice print machine and once again say "hi" and repeat the VPIC to turn off
// the energy field. Call the Slog and lead him back to the left where you can NOW have the Slog attack the Slig. Lead the
// Slog back to the right and kill him. Do NOT fire in the Commando room!" A Slig it mustn't shoot (under a claw whose alarm
// lets Sligs out) has a Slog set on it by the Slig taken over, a Slog shut away behind a Slig lock's electric wall: the
// lock's code said with that Slig first. No wall between the two Sligs, and none needed.
TEST(BotSligLock, AnAoSlogIsLetOutByASligLockAndSetOnASligUnderAnAlarmClaw)
{
    NavInput in;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 315, 3000, 315, 0));
    in.mLines.push_back(Line(100, 200, 600, 200, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 2466, 245, 2490, 312);
    wall.mSwitch = 20;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    // (AO's cells are only in 240..615 of each 1024 of a camera: the lock of 2338 and the wall of 2478 as the map has them)
    NavGraph g;
    g.Build(in);
    relive::Path_SecurityClaw claw;
    claw.mAlarmSwitchId = 90;
    // (each entity's TLV: Domain looks at some of them)
    relive::Path_TLV none;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 1, 388, 291, 412, 315));
    world.mTlvs.push_back(&none);
    world.mEntities.push_back(MakeEntity(EntityKind::eSecurityOrb, 6, 1150, 170, 1174, 194));
    world.mTlvs.push_back(&claw);
    Entity commando = MakeEntity(EntityKind::eSlig, 2, 1160, 162, 1184, 186);
    commando.mSwitch = 90;
    world.mEntities.push_back(commando);
    world.mTlvs.push_back(&none);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 3, 1388, 291, 1412, 315));
    world.mTlvs.push_back(&none);
    Entity lock = MakeEntity(EntityKind::eSligLock, 4, 2300, 260, 2375, 315);
    lock.mSwitch = 20;
    world.mEntities.push_back(lock);
    world.mTlvs.push_back(&none);
    world.mLockCodes[4] = {5, 6, 8};
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 5, 2588, 295, 2612, 315));
    ASSERT_TRUE(Domain::OnAlarmCam(g, world, 1400, 315));
    ASSERT_FALSE(Domain::OnAlarmCam(g, world, 2340, 315));
    const auto setAction = [](const Domain& d) -> const Goap::Action*
    {
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Take over Slig#1 ", 0) == 0 && a.mName.find(" and set Slog#5 on Slig#3") != std::string::npos)
            {
                return &a;
            }
        }
        return nullptr;
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(300, 200, false), nullptr, false, true);
    const Goap::Action* set = setAction(d);
    ASSERT_NE(set, nullptr) << d.Text();
    EXPECT_NE(set->mName.find(", open SligLock#4 with it"), std::string::npos) << set->mName;
    EXPECT_EQ(d.mSteps[set->mTag].mLockFirst, 5u);
    EXPECT_EQ(d.mSteps[set->mTag].mSetSlog, 6u);
    EXPECT_TRUE(HasFact(set->mEffects, Key::Switch(20), 1));
    EXPECT_TRUE(HasFact(set->mEffects, Key::Mud(3), 2));
    // (the claw gone: no alarm, and the Slig there is shot, not set on)
    World quiet = world;
    quiet.mEntities[1].mGone = true;
    EXPECT_FALSE(Domain::OnAlarmCam(g, quiet, 1400, 315));
    EXPECT_EQ(setAction(Domain::Build(g, quiet, g.NodeAt(300, 200, false), nullptr, false, true)), nullptr);
    // (the lock open already: the Slog set on it with no lock first)
    World open = world;
    open.mSwitches[20] = 1;
    const Domain od = Domain::Build(g, open, g.NodeAt(300, 200, false), nullptr, false, true);
    const Goap::Action* plain = setAction(od);
    ASSERT_NE(plain, nullptr) << od.Text();
    EXPECT_EQ(od.mSteps[plain->mTag].mLockFirst, 0u);
    // (two on the screen taken over on: the first shot by the second, and the second sets the Slog on it)
    World pair = world;
    pair.mEntities.push_back(MakeEntity(EntityKind::eSlig, 7, 488, 291, 512, 315));
    pair.mTlvs.push_back(&none);
    const Domain pd = Domain::Build(g, pair, g.NodeAt(300, 200, false), nullptr, false, true);
    const Goap::Action* second = setAction(pd);
    ASSERT_NE(second, nullptr) << pd.Text();
    EXPECT_NE(second->mName.find(" for Slig#7 to shoot, then that one, from "), std::string::npos) << second->mName;
    EXPECT_EQ(pd.mSteps[second->mTag].mPair, 8u);
    EXPECT_EQ(pd.mSteps[second->mTag].mLockFirst, 5u);
    EXPECT_TRUE(HasFact(second->mEffects, Key::Mud(7), 2));
}

// Zulag 3's path 9: the lock of 2375..2476 shuts the electric wall of 2478 itself. The Slig said Hi at 2438, facing the
// wall, and its speaking stance reached the beam: not a cell to say the code from.
TEST(BotSligLock, TheCodeIsNotSaidByAnElectricWall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 1000, 300, 0));
    NavFeature wall = Feature(FeatureKind::eBarrier, 578, 260, 602, 304);
    wall.mSwitch = 20;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    const Entity lock = MakeEntity(EntityKind::eSligLock, 1, 475, 250, 576, 304);
    const s32 far = g.NodeAt(525, 300, false);
    const s32 near = g.NodeAt(550, 300, false);
    ASSERT_GE(far, 0);
    ASSERT_GE(near, 0);
    EXPECT_TRUE(Domain::AtSligLock(g, lock, far));
    EXPECT_FALSE(Domain::AtSligLock(g, lock, near));
    // And walked there it is stopped in single steps, not let go to come on into the beam (going away from it, it is)
    EXPECT_TRUE(SligLockTask::BeamAhead(g, 525, 300, false, false));
    EXPECT_FALSE(SligLockTask::BeamAhead(g, 525, 300, false, true));
    EXPECT_FALSE(SligLockTask::BeamAhead(g, 300, 300, false, false));
    // (a barrier that is no beam is nothing to it)
    in.mFeatures[0].mBeam = false;
    NavGraph plain;
    plain.Build(in);
    EXPECT_TRUE(Domain::AtSligLock(plain, lock, plain.NodeAt(550, 300, false)));
}

TEST(BotSligLock, TheSligSaysHiOnceAndThenTheCodeAPartAtATime)
{
    const std::vector<s32> code{5, 6, 8};
    bool hi = false;
    s32 said = 0;
    // Idle, and while the lock says its own Hi: nothing
    EXPECT_EQ(SligLockTask::Say(0, code, true, hi, said), 0u);
    // It waits for Hi: once, when the Slig can speak
    EXPECT_EQ(SligLockTask::Say(1, code, false, hi, said), 0u);
    EXPECT_EQ(SligLockTask::Say(1, code, true, hi, said), static_cast<u32>(Btn::eSpeak1));
    EXPECT_EQ(SligLockTask::Say(1, code, true, hi, said), 0u);
    // It says its code: nothing
    EXPECT_EQ(SligLockTask::Say(2, code, true, hi, said), 0u);
    // It listens: the code, a part each time the Slig stands again
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak5));
    EXPECT_EQ(SligLockTask::Say(3, code, false, hi, said), 0u);
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak6));
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak8));
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), 0u);
    // It said no: the next time round starts with Hi again and the whole code
    EXPECT_EQ(SligLockTask::Say(5, code, true, hi, said), 0u);
    EXPECT_EQ(SligLockTask::Say(1, code, true, hi, said), static_cast<u32>(Btn::eSpeak1));
    EXPECT_EQ(SligLockTask::Say(3, code, true, hi, said), static_cast<u32>(Btn::eSpeak5));
}

TEST(BotSligLock, ItDropsOntoAFloorOnlyBehindSligsThatWalkAway)
{
    NavGraph g;
    g.Build(SligLockRoom());
    World world;
    // Down to 712,300 going right, with nobody there
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
    SligAt slig;
    slig.mX = 900;
    slig.mY = 300;
    slig.mMotion = SligLockTask::kSligWalking;
    world.mSligs.push_back(slig);
    // One ahead that walks away: yes
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One that faces the place: no
    world.mSligs[0].mFacingLeft = true;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One that faces away but stands (the end of its beat: it turns next): no
    world.mSligs[0].mFacingLeft = false;
    world.mSligs[0].mMotion = 0;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One behind where it lands, or right next to it: no
    world.mSligs[0].mMotion = SligLockTask::kSligWalking;
    world.mSligs[0].mX = 770;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    world.mSligs[0].mX = 840;
    EXPECT_FALSE(SligLockTask::DropClear(g, world, 800, 300, false, false));
    // One on the next screen sees nothing of it, whichever way it faces
    world.mSligs[0].mX = 900;
    world.mSligs[0].mFacingLeft = true;
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
    // Nor does one on another floor, or one that is asleep
    world.mSligs[0].mX = 730;
    world.mSligs[0].mY = 200;
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
    world.mSligs[0].mY = 300;
    world.mSligs[0].mAsleep = true;
    EXPECT_TRUE(SligLockTask::DropClear(g, world, 712, 300, false, false));
}

TEST(BotSligWatch, DISABLED_AFloorASligWatchesWithNoShadowOnItIsAPlaceToBeOnlyUnseen)
{
    NavGraph g;
    g.Build(WatchedFloor(false));
    World world = WatchedWorld(true);
    std::vector<u32> watchers;
    EXPECT_TRUE(Domain::SligWatched(g, world, 112, 200, false, &watchers));
    ASSERT_EQ(watchers.size(), 1u);
    EXPECT_EQ(watchers[0], 1u);
    // Not the ledge over it: another floor
    EXPECT_FALSE(Domain::SligWatched(g, world, 62, 100, false));
    // Not in a path where the power to go unseen is not to be had: there it is crossed behind the Slig's back
    EXPECT_FALSE(Domain::SligWatched(g, WatchedWorld(false), 112, 200, false));
    // (in hand counts as to be had)
    World charged = WatchedWorld(false);
    charged.mInvisCharge = true;
    EXPECT_TRUE(Domain::SligWatched(g, charged, 112, 200, false));
    // Not with the Slig dead, asleep, or one a spawner has not made
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    world.mEntities[0].mGone = false;
    world.mEntities[0].mState = 1;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    world.mEntities[0].mState = 0;
    world.mEntities[0].mSwitch = 9;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    // (nor with its switch on: one a spawner makes counts when it is seen on the floor, and then as one
    // that is not the map's)
    world.mSwitches[9] = 1;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    SligAt made;
    made.mX = 262;
    made.mY = 200;
    world.mSligs.push_back(made);
    bool anon = false;
    watchers.clear();
    EXPECT_TRUE(Domain::SligWatched(g, world, 112, 200, false, &watchers, &anon));
    EXPECT_TRUE(anon);
    EXPECT_TRUE(watchers.empty());
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(Domain::SligWatched(g, world, 112, 200, false));
    // Not with a shadow on that floor on that screen: the way there is from shadow to shadow
    NavGraph shaded;
    shaded.Build(WatchedFloor(true));
    EXPECT_FALSE(Domain::SligWatched(shaded, WatchedWorld(true), 112, 200, false));
    // And a Slig on the next screen does not see him
    World next = WatchedWorld(true);
    next.mEntities[0] = MakeEntity(EntityKind::eSlig, 1, 400, 180, 424, 204);
    NavInput wide = WatchedFloor(false);
    wide.mLines[1] = Line(0, 200, 700, 200, 0);
    NavGraph two;
    two.Build(wide);
    EXPECT_FALSE(Domain::SligWatched(two, next, 112, 200, false));
    EXPECT_TRUE(Domain::SligWatched(two, next, 387, 200, false));
}

TEST(BotSligWatch, DISABLED_TheWayOntoSuchAFloorIsPlannedUnseenOrWithItsSligsDead)
{
    NavGraph g;
    g.Build(WatchedFloor(false));
    const s32 abe = g.NodeAt(12, 100, false);
    const auto crossings = [&](const World& world, s32& unseen, s32& dead, s32& plain)
    {
        unseen = 0;
        dead = 0;
        plain = 0;
        const Domain d = Domain::Build(g, world, abe, nullptr);
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind != StepKind::eCross || g.Nodes()[g.Edges()[d.mSteps[a.mTag].mEdge].mTo].mY != 200)
            {
                continue;
            }
            if (NeedsUnseen(a))
            {
                unseen++;
            }
            else if (HasFact(a.mPre, Key::Mud(1), 2))
            {
                dead++;
            }
            else
            {
                plain++;
            }
        }
    };
    s32 unseen = 0;
    s32 dead = 0;
    s32 plain = 0;
    crossings(WatchedWorld(true), unseen, dead, plain);
    EXPECT_GE(unseen, 1);
    EXPECT_EQ(dead, unseen);
    EXPECT_EQ(plain, 0);
    // With no power to be had it is a crossing like any other
    crossings(WatchedWorld(false), unseen, dead, plain);
    EXPECT_EQ(unseen, 0);
    EXPECT_EQ(dead, 0);
    EXPECT_GE(plain, 1);
}

TEST(BotSligCycle, ASligOnABeatIsKnownOnceItHasComeRoundAndThenToldAhead)
{
    SligCycle cycle;
    // Two out of step, the same period: 30 + 12 + 80 + 20 + 12 + 80 = 234
    const auto at = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0), BeatAt(frame, 520, 600, 20, 30, 70)};
    };
    s32 knownAt = -1;
    for (s32 f = 1; f <= 500; f++)
    {
        cycle.Observe(static_cast<u32>(f), 7, at(f));
        if (cycle.Known() && knownAt < 0)
        {
            knownAt = f;
        }
    }
    // Once each has been seen to go round twice
    EXPECT_EQ(knownAt, 2 * 234);
    EXPECT_EQ(cycle.Period(0), 234);
    EXPECT_EQ(cycle.Period(1), 234);
    for (s32 ahead = 0; ahead < 600; ahead += 7)
    {
        EXPECT_TRUE(cycle.Ahead(0, ahead) == at(500 + ahead)[0]) << ahead;
        EXPECT_TRUE(cycle.Ahead(1, ahead) == at(500 + ahead)[1]) << ahead;
    }
    // One that stands still the whole time tells nothing
    SligCycle still;
    for (s32 f = 1; f <= 500; f++)
    {
        still.Observe(static_cast<u32>(f), 7, {SligCycle::Seen{}});
    }
    EXPECT_FALSE(still.Known());
    // Put off its beat, it has to be watched round again; a frame missed or another screen and all of it is
    SligCycle::Seen off = at(501)[0];
    off.mX += 3;
    cycle.Observe(501, 7, {off, at(501)[1]});
    EXPECT_FALSE(cycle.Known());
    EXPECT_EQ(cycle.Period(1), 234);
    // (and not by the first stretch that looks the same: the whole period has to)
    for (s32 f = 502; f < 501 + 2 * 234; f++)
    {
        cycle.Observe(static_cast<u32>(f), 7, at(f));
        EXPECT_FALSE(cycle.Known()) << f;
    }
    cycle.Observe(501 + 2 * 234, 7, at(501 + 2 * 234));
    EXPECT_TRUE(cycle.Known());
    cycle.Observe(503 + 2 * 234, 7, at(503));
    EXPECT_EQ(cycle.Watched(), 1);
    cycle.Observe(504 + 2 * 234, 8, at(504));
    EXPECT_EQ(cycle.Watched(), 1);
}

TEST(BotSligCycle, TheOpenIsCrossedWhenNoneLooks)
{
    // One Slig on a beat over the open, 500 to 580. He has to pass under it, so it sees him unless that is while
    // it turns at its left end: right of it while it still faces left, left of it once it faces right
    const auto one = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 500; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    ASSERT_TRUE(cycle.Known());
    const SligCycle::Move move = cycle.Cross(OpenBetweenCovers(), [](s32 x, bool)
                                             { return x >= 625 || x <= 475; });
    EXPECT_EQ(move.mSpotters, 0);
    EXPECT_GT(move.mDelay, 0);
    // (and it works out, from whenever he starts to look)
    for (s32 from = 500; from < 740; from += 37)
    {
        EXPECT_EQ(PlayCrossing(one, from), 0) << from;
    }
    // In cover all the way there is nothing to wait for
    const SligCycle::Move hidden = cycle.Cross(OpenBetweenCovers(), [](s32, bool)
                                               { return true; });
    EXPECT_EQ(hidden.mSpotters, 0);
    EXPECT_EQ(hidden.mDelay, 0);
    EXPECT_EQ(hidden.mTo, 6);
}

TEST(BotSligCycle, ASligThatWalksHisWayIsNotRolledPast)
{
    // One that walks left from 600 to 470 (past the far cover) a pixel a frame and stands there a long time. He
    // rolls six a frame: setting out behind it he would pass it and be seen. He waits until it is far enough on.
    const auto slow = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 470, 600, 100, 100, 100 + 12 + 130 + 100 + 12)};
    };
    // (1028: it is on its way left, in the middle of the open)
    ASSERT_TRUE(slow(1028)[0].mFacingLeft);
    ASSERT_GT(slow(1028)[0].mX, 500);
    std::vector<s32> stops;
    EXPECT_EQ(PlayCrossing(slow, 1028, &stops), 0);
    ASSERT_FALSE(stops.empty());
    EXPECT_EQ(stops.back(), 475);
    // With a second one that always looks his way there is no way unseen: the best is with only that one
    const auto two = [&](s32 frame)
    {
        SligCycle::Seen stare;
        stare.mX = 300;
        // (it has to be seen to do something to be known: it shifts a pixel to and fro)
        stare.mX += (frame / 50) % 2;
        return std::vector<SligCycle::Seen>{slow(frame)[0], stare};
    };
    EXPECT_EQ(PlayCrossing(two, 1028), 1);
}

TEST(BotSligCycle, ASpotIsWatchedWhileItsPeriodIsUnknownOrItLooksThereSoon)
{
    // One Slig on a beat from 500 to 580: x 450 is looked at whenever it faces left
    const auto one = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 100; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    // (not watched long enough for its period: anywhere it can see is taken as watched)
    ASSERT_FALSE(cycle.Known());
    EXPECT_TRUE(cycle.WatchedFor(450, 10));
    for (s32 f = 101; f <= 700; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    ASSERT_TRUE(cycle.Known());
    // Over a whole lap it faces left some time: watched
    EXPECT_TRUE(cycle.WatchedFor(450, 234));
    // A stretch of frames on which it faces right all the way (and is not turning): not watched then
    s32 from = -1;
    for (s32 f = 0; f < 234 && from < 0; f++)
    {
        bool away = true;
        for (s32 k = -1; k <= 21; k++)
        {
            const SligCycle::Seen s = one(700 + f + k)[0];
            away = away && !s.mFacingLeft && !s.mBlind;
        }
        from = away ? f : -1;
    }
    ASSERT_GE(from, 0);
    SligCycle later;
    for (s32 f = 1; f <= 700 + from; f++)
    {
        later.Observe(static_cast<u32>(f), 1, one(f));
    }
    EXPECT_FALSE(later.WatchedFor(450, 20));
}

TEST(BotSligCycle, AWaitIsFoundAsAFrameByFrameLookFindsIt)
{
    // Two Sligs on beats of different lengths, a long way in the open through the beat of the second (it always sees some of
    // it, so no wait is unseen and every wait is looked at): Through (which works out each wait of a lap of both
    // once) gives what a look at every wait does, with and without waits ruled out, landing or not
    const auto two = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0), BeatAt(frame, 380, 409, 25, 10, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 1500; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, two(f));
    }
    ASSERT_TRUE(cycle.Known());
    // (234 and 117 frames: a lap of both is 234, well within the waits looked at)
    ASSERT_EQ(cycle.Period(0), 234);
    ASSERT_EQ(cycle.Period(1), 117);
    std::vector<SligCycle::Cell> track(3, SligCycle::Cell{475, true});
    for (s32 x = 470; x > 360; x -= 1)
    {
        track.push_back(SligCycle::Cell{x, x % 41 == 0});
    }
    track.insert(track.end(), 3, SligCycle::Cell{340, true});
    const std::vector<SligCycle::Shooter> shooters{{10, 1}, {6, 2}};
    const std::function<bool(s32)> some = [](s32 delay)
    {
        return delay % 5 != 2 && (delay < 40 || delay > 900);
    };
    for (const bool landing : {false, true})
    {
        for (const std::function<bool(s32)>* ok : {static_cast<const std::function<bool(s32)>*>(nullptr), &some})
        {
            s32 best = 99;
            s32 bestDelay = 0;
            for (s32 delay = 0; delay <= 3000 && best > 0; delay++)
            {
                if (ok && !(*ok)(delay))
                {
                    continue;
                }
                const s32 bursts = cycle.Bursts(track, shooters, delay, landing);
                if (bursts < best)
                {
                    best = bursts;
                    bestDelay = delay;
                }
            }
            const SligCycle::Move move = cycle.Through(track, shooters, 3000, ok, landing);
            // (none is unseen: every wait is looked at, past a lap of both)
            EXPECT_GT(best, 0);
            EXPECT_EQ(move.mSpotters, best);
            EXPECT_EQ(move.mDelay, bestDelay);
        }
    }
}

TEST(BotSligCycle, ALeapIsMadeWhenTheFewestSeeHimOnIt)
{
    // One Slig on a beat from 500 to 580, and a way that has him at 450 in the open for a while: it sees him
    // there whenever it faces left
    const auto one = [](s32 frame)
    {
        return std::vector<SligCycle::Seen>{BeatAt(frame, 500, 580, 30, 20, 0)};
    };
    SligCycle cycle;
    for (s32 f = 1; f <= 700; f++)
    {
        cycle.Observe(static_cast<u32>(f), 1, one(f));
    }
    ASSERT_TRUE(cycle.Known());
    const auto way = [](s32 open)
    {
        std::vector<SligCycle::Cell> track(5, SligCycle::Cell{475, true});
        track.insert(track.end(), static_cast<std::size_t>(open), SligCycle::Cell{450, false});
        track.insert(track.end(), 5, SligCycle::Cell{425, true});
        return track;
    };
    const std::vector<SligCycle::Shooter> shooters{{10, 1}};
    // Short enough to be made while it faces right: then, and it is not seen
    const std::vector<SligCycle::Cell> quick = way(30);
    const SligCycle::Move move = cycle.Through(quick, shooters, 600);
    EXPECT_EQ(move.mSpotters, 0);
    s32 seen = 0;
    s32 seenAtOnce = 0;
    for (s32 t = 0; t < static_cast<s32>(quick.size()); t++)
    {
        const SligCycle::Seen then = one(700 + move.mDelay + t + 1)[0];
        const SligCycle::Seen now = one(700 + t + 1)[0];
        seen += !quick[t].mCover && !then.mBlind && then.mFacingLeft ? 1 : 0;
        seenAtOnce += !quick[t].mCover && !now.mBlind && now.mFacingLeft ? 1 : 0;
    }
    EXPECT_EQ(seen, 0);
    // (frame 700 is the end of its walk left: made at once it would have been)
    EXPECT_GT(seenAtOnce, 0);
    EXPECT_GT(move.mDelay, 0);
    // Longer than it ever faces right for: it shoots, and again while he is still out there
    const SligCycle::Move slow = cycle.Through(way(300), shooters, 600);
    EXPECT_GE(slow.mSpotters, 2);
    // One that only just can't be made unseen: one burst
    EXPECT_EQ(cycle.Through(way(150), shooters, 600).mSpotters, 1);
    // In cover all the way there is nothing to wait for
    const SligCycle::Move hidden = cycle.Through(way(0), shooters, 600);
    EXPECT_EQ(hidden.mSpotters, 0);
    EXPECT_EQ(hidden.mDelay, 0);
    // With something else that has to let him go too (flying mines over the same stretch): the first wait both
    // allow, which is a later one
    const std::function<bool(s32)> later = [&move](s32 delay)
    {
        return delay > move.mDelay + 20 && delay % 2 == 0;
    };
    const SligCycle::Move both = cycle.Through(quick, shooters, 600, &later);
    EXPECT_EQ(both.mSpotters, 0);
    EXPECT_GT(both.mDelay, move.mDelay + 20);
    EXPECT_EQ(both.mDelay % 2, 0);
    // (in cover all the way as well: not before it is let)
    const std::function<bool(s32)> from50 = [](s32 delay)
    {
        return delay >= 50;
    };
    EXPECT_EQ(cycle.Through(way(0), shooters, 600, &from50).mDelay, 50);
    // And with no wait let at all there is none: 99
    const std::function<bool(s32)> never = [](s32)
    {
        return false;
    };
    EXPECT_EQ(cycle.Through(quick, shooters, 600, &never).mSpotters, 99);
}

TEST(BotSligWatch, DISABLED_AWayOntoAFloorASligWalksIsDearerThanOneThatKeepsOffIt)
{
    // A ledge (0..100 at 100) over a floor a Slig walks (at 200)
    NavGraph g;
    g.Build(WatchedFloor(false));
    World world = WatchedWorld(false);
    const s32 ledge = g.NodeAt(87, 100, false);
    const s32 floor = g.NodeAt(112, 200, false);
    ASSERT_GE(ledge, 0);
    ASSERT_GE(floor, 0);
    EXPECT_LT(Domain::SligBeat(g, world, ledge), 0);
    EXPECT_EQ(Domain::SligBeat(g, world, floor), g.Nodes()[floor].mLine);
    const auto downCost = [&](const World& w)
    {
        const Domain d = Domain::Build(g, w, ledge, nullptr);
        s32 cost = -1;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eCross && g.Nodes()[g.Edges()[d.mSteps[a.mTag].mEdge].mTo].mY == 200)
            {
                cost = cost < 0 ? a.mCost : std::min(cost, a.mCost);
            }
        }
        return cost;
    };
    const s32 watched = downCost(world);
    // Not with the Slig gone, nor with one asleep
    world.mEntities[0].mGone = true;
    const s32 gone = downCost(world);
    world.mEntities[0].mGone = false;
    world.mEntities[0].mState = 1;
    const s32 asleep = downCost(world);
    ASSERT_GT(gone, 0);
    EXPECT_EQ(watched, gone + Domain::kSligBeatCost);
    EXPECT_EQ(asleep, gone);
}

TEST(BotSligWatch, DISABLED_ASligOffTheScreenAndWalkingAwayIsNothingToASortie)
{
    NavGraph g;
    g.Build(WatchedFloor(true));
    SligAt slig;
    slig.mX = 300;
    slig.mY = 200;
    // On his screen
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 1);
    // Off it: walking away, and standing or coming
    slig.mX = 400;
    slig.mMotion = 2;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 3);
    slig.mMotion = 0;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 2);
    slig.mMotion = 2;
    slig.mFacingLeft = true;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 2);
    // Another floor, asleep or taken over: nothing to him
    slig.mY = 100;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 0);
    slig.mY = 200;
    slig.mAsleep = true;
    EXPECT_EQ(ClearSligTask::SligAbout(g, slig, 112, 200, false), 0);
    // The place to make a sortie from: the nearest cell by the thing that its floor's Slig doesn't see. Here the
    // shadow (150..250: the cells 187 and 212 are wholly in it) for a thing at 262, and none for one too far
    // from it
    const auto plain = [](const NavEdge& e) -> s32
    {
        return e.mCost + 1;
    };
    const s32 haven = ClearSligTask::Haven(g, plain, g.NodeAt(262, 200, false));
    ASSERT_GE(haven, 0);
    EXPECT_TRUE(g.Nodes()[haven].mHidden);
    EXPECT_EQ(g.Nodes()[haven].mX, 212);
    EXPECT_LT(ClearSligTask::Haven(g, plain, g.NodeAt(337, 200, false)), 0);
    // With no shadow there is nowhere on that floor
    NavGraph bare;
    bare.Build(WatchedFloor(false));
    EXPECT_LT(ClearSligTask::Haven(bare, plain, bare.NodeAt(262, 200, false)), 0);
}

TEST(BotSligGuard, TheGuardIsTheNearestSligThatStandsAwakeOnThatFloor)
{
    World world;
    EXPECT_EQ(GoToTask::Sentry(world, 100, 200, false), nullptr);
    // One that walks its beat is none, nor one a step lower, asleep, taken over or far off
    world.mSligs.push_back(GuardAt(150, 200, false, 2));
    world.mSligs.push_back(GuardAt(150, 200, false, 4));
    world.mSligs.push_back(GuardAt(150, 221, false, 0));
    world.mSligs.push_back(GuardAt(150, 200, false, 0));
    world.mSligs.back().mAsleep = true;
    world.mSligs.push_back(GuardAt(150, 200, false, 0));
    world.mSligs.back().mPossessed = true;
    world.mSligs.push_back(GuardAt(360, 200, false, 0));
    EXPECT_EQ(GoToTask::Sentry(world, 100, 200, false), nullptr);
    // At half size the cells are half as long
    world.mSligs.push_back(GuardAt(200, 200, false, 0));
    world.mSligs.back().mHalf = true;
    EXPECT_EQ(GoToTask::Sentry(world, 100, 200, false), nullptr);
    ASSERT_NE(GoToTask::Sentry(world, 100, 200, true), nullptr);
    EXPECT_EQ(GoToTask::Sentry(world, 60, 200, true), nullptr);
    // One that stands, or turns where it stands: the nearer of two
    world.mSligs.push_back(GuardAt(340, 200, true, 0));
    world.mSligs.push_back(GuardAt(150, 206, true, 5));
    const SligAt* guard = GoToTask::Sentry(world, 100, 200, false);
    ASSERT_NE(guard, nullptr);
    EXPECT_EQ(guard->mX, 150);
    guard = GoToTask::Sentry(world, 300, 200, false);
    ASSERT_NE(guard, nullptr);
    EXPECT_EQ(guard->mX, 340);
}

TEST(BotSligGuard, ItHasBegunToTurnItsBackOnlyWhileItTurnsFromFacingHim)
{
    // He is at 100, it at 150: turned his way it faces left
    EXPECT_TRUE(GoToTask::TurnsFrom(GuardAt(150, 200, true, 5), 100));
    EXPECT_FALSE(GoToTask::TurnsFrom(GuardAt(150, 200, true, 0), 100));
    // (turning from its back to him it comes round to face him)
    EXPECT_FALSE(GoToTask::TurnsFrom(GuardAt(150, 200, false, 5), 100));
    EXPECT_TRUE(GoToTask::TurnsFrom(GuardAt(150, 200, false, 5), 200));
    EXPECT_FALSE(GoToTask::TurnsFrom(GuardAt(150, 200, true, 5), 200));
}

TEST(BotSligGuard, DISABLED_HungUnderAGuardHeComesUpAsItTurnsAwayWithNoOtherSligAboutToSee)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    const SligAt* why = nullptr;
    // No guard there: up at once
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    EXPECT_EQ(why, nullptr);
    // One that faces him, or has its back to him for who knows how much longer: not yet
    world.mSligs.push_back(GuardAt(312, 200, true, 0));
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 312);
    world.mSligs[0].mFacingLeft = false;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    // As it begins to turn away
    world.mSligs[0] = GuardAt(312, 200, true, 5);
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    // Another, on a floor a step lower, whose beat ends short of him: not while it is nearly where it sees him
    SligAt walker = GuardAt(20, 221, false, 2);
    walker.mBeatMin = 0;
    walker.mBeatMax = 40;
    world.mSligs.push_back(walker);
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    ASSERT_NE(why, nullptr);
    EXPECT_EQ(why->mX, 20);
    // (it has to walk to the far end of its beat and back first: 170 pixels is 70 frames, 130 is 54)
    world.mSligs[1].mFacingLeft = true;
    world.mSligs[1].mBeatMax = 170;
    world.mSligs[1].mX = 170;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    world.mSligs[1].mX = 130;
    EXPECT_FALSE(GoToTask::UpBehind(g, world, ledge, &why));
    // One asleep, or on another floor altogether, is no matter
    world.mSligs[1].mAsleep = true;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    world.mSligs[1].mAsleep = false;
    world.mSligs[1].mY = 300;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
}

TEST(BotSligGuard, PullUpSeen_ASligWalkingAtTheLedgeIsWaitedFor)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(360, 200, true, 2));
    const SligAt* why = nullptr;
    EXPECT_TRUE(GoToTask::UpBehind(g, world, ledge, &why));
    EXPECT_TRUE(GoToTask::PullUpSeen(g, world, ledge, &why));
    EXPECT_EQ(why, &world.mSligs[0]);
}

TEST(BotSligGuard, PullUpSeen_OneWalkingAwayWithItsBeatAheadIsNot)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(275, 200, false, 2));
    world.mSligs[0].mPauseRight = 0;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
}

TEST(BotSligGuard, PullUpSeen_OneAtItsBeatsEndWithItsPauseNearlyOverIs)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(370, 200, false, 0));
    world.mSligs[0].mPauseLeftNow = 10;
    EXPECT_TRUE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
    world.mSligs[0].mPauseLeftNow = 40;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
}

TEST(BotSligGuard, PullUpSeen_NotTheSligOfTheFloorBelowNorOneAsleepNorOneThatTurnsAway)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const s32 ledge = g.NodeAt(262, 200, false);
    ASSERT_GE(ledge, 0);
    World world;
    world.mSligs.push_back(BeatSligAt(360, 221, true, 2));
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
    world.mSligs[0] = BeatSligAt(360, 200, true, 2);
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
    world.mSligs[0] = BeatSligAt(360, 200, true, 5);
    EXPECT_FALSE(GoToTask::PullUpSeen(g, world, ledge, nullptr));
}

TEST(BotSligGuard, DISABLED_PastAGuardTheHoistThreeCellsOnIsCaughtAtARunningJumpFromAStand)
{
    NavGraph g;
    g.Build(GuardedLedge(1));
    const NavEdge* up = FindEdge(g, g.NodeAt(187, 200, false), g.NodeAt(187, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    const s32 from = g.NodeAt(112, 200, false);
    World world;
    // With no guard there it is walked to and jumped up at
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    // One between him and the hoist, or past it: off two cells on
    world.mSligs.push_back(GuardAt(162, 200, false, 0));
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 162);
    world.mSligs[0].mX = 212;
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 162);
    // Further on than that only in a hurry, from a Slig that has woken: one that walks a beat beyond the hoist
    // and has stopped at its end is not run past for nothing
    world.mSligs[0].mX = 262;
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up, true), 162);
    world.mSligs[0].mX = 212;
    // Behind him it is not on the way, and one that walks is not a guard
    world.mSligs[0].mX = 62;
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    world.mSligs[0] = GuardAt(162, 200, false, 2);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *up), 0);
    world.mSligs[0] = GuardAt(162, 200, false, 0);
    // Only from three cells off: the run has to be two cells, and the hoist in the next
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, g.NodeAt(137, 200, false), *up), 0);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, g.NodeAt(87, 200, false), *up), 0);
    // Not to a hoist that is caught the other way round, nor by any other kind of step
    NavGraph other;
    other.Build(GuardedLedge(0));
    const NavEdge* wrong = FindEdge(other, other.NodeAt(187, 200, false), other.NodeAt(187, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(wrong, nullptr);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(other, world, other.NodeAt(112, 200, false), *wrong), 0);
    const NavEdge* walk = FindEdge(g, g.NodeAt(162, 200, false), g.NodeAt(187, 200, false), EdgeKind::eWalk);
    ASSERT_NE(walk, nullptr);
    EXPECT_EQ(GoToTask::JumpUpPastGuard(g, world, from, *walk), 0);
}

TEST(BotZ, ASligAsleepInTheBackgroundIsNotWatched)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mX = 200;
    slig.mY = 180;
    slig.mZShoot = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(GoToTask::ZShooterAbout(g, world, 100, 200));
    // (on its screen only)
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 500, 200));
    world.mSligs[0].mAsleep = true;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
    world.mSligs[0].mAsleep = false;
    world.mSligs[0].mPossessed = true;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
    world.mSligs[0].mPossessed = false;
    world.mSligs[0].mZShoot = false;
    EXPECT_FALSE(GoToTask::ZShooterAbout(g, world, 100, 200));
}

TEST(BotClearSlig, AShotStopsAtTheEdgeOfTheScreenShown)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 749, 200, 0));
    NavGraph g;
    g.Build(in);
    SligAt me;
    me.mX = 100;
    me.mY = 200;
    EXPECT_TRUE(ClearSligTask::ShotReaches(g, me, 350));
    EXPECT_FALSE(ClearSligTask::ShotReaches(g, me, 400));
    me.mX = 380;
    EXPECT_TRUE(ClearSligTask::ShotReaches(g, me, 400));
}

TEST(BotZoneCycled, DISABLED_NoZoneOverHimNoCycle)
{
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 225, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 225, 100, 250, 120);
    trap.mSwitch = 22;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 0, 20, 400, 212);
    zone.mSwitch = 22;
    zone.mA = 2;
    in.mFeatures.push_back(zone);
    NavFeature zone2 = Feature(FeatureKind::eSwitchZone, 100, 90, 150, 110);
    zone2.mSwitch = 9;
    zone2.mA = 2;
    in.mFeatures.push_back(zone2);
    NavFeature zone3 = Feature(FeatureKind::eSwitchZone, 100, 90, 150, 110);
    zone3.mSwitch = 30;
    zone3.mA = 1;
    in.mFeatures.push_back(zone3);
    NavGraph g;
    g.Build(in);
    bool any = false;
    for (s32 x = -20; x <= 430; x += 10)
    {
        for (s32 y = 0; y <= 260; y += 10)
        {
            const std::array<bool, 256> over = ::Bot::Bot::ZonesOver(in, x, y);
            for (s32 sw = 2; sw < 256; sw++)
            {
                if (Domain::ZoneCycled(g, sw, x, y))
                {
                    any = true;
                    EXPECT_TRUE(over[static_cast<std::size_t>(sw)]);
                }
            }
        }
    }
    EXPECT_TRUE(any);
}

TEST(BotAoSneak, ALegThatEndsOnTheLedgeOverASleepingSligInItsWakeDistanceIsSneaked)
{
    for (const s32 wake : {0, 150})
    {
        ::Bot::Bot bot;
        NavInput in;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 215, 1639, 215, 0));
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        BotTestAccess::Set(bot, in, true, 1290, 215);
        SligAt slig;
        slig.mX = 1535;
        slig.mY = 318;
        slig.mAsleep = true;
        slig.mSeen = false;
        slig.mWake = wake;
        BotTestAccess::TheWorld(bot).mSligs.push_back(slig);
        const NavGraph& nav = bot.Nav();
        const s32 from = NodeNear(nav, 1290, 215);
        const s32 to = NodeNear(nav, 1434, 215);
        ASSERT_GE(from, 0) << nav.Text();
        ASSERT_GE(to, 0);
        ASSERT_NE(from, to);
        BotTestAccess::Put(bot, nav.Nodes()[from].mX, nav.Nodes()[from].mY);
        GoToTask task("to the ledge", [to](s32 n)
                      { return n == to; });
        s32 moves = 0;
        for (s32 i = 0; i < 6; i++)
        {
            const TaskStep step = task.Next(bot, "");
            if (step.mKind != TaskStep::Kind::ePrim)
            {
                break;
            }
            if (step.mPrim.mKind == Prim::Kind::eMoveTo)
            {
                moves++;
                EXPECT_EQ(step.mPrim.mGait, Gait::eSneak) << "wake " << wake << " to " << step.mPrim.mX;
            }
        }
        EXPECT_GT(moves, 0) << "wake " << wake;
    }
}

// AO, the Rupture Farms return's path 4: "Quickly roll into the tube and arm the bomb and roll back out. The Slig will wake up
// but only in time to die and not shoot you." A roll is a noise (Abe::Motion_25_RollLoop): rolled through the tube by the Slig
// asleep at 3612 on the way past it, it woke and shot him, 142 times. A roll that ends in a sleeper's waking reach wakes it
// (SleeperWokenLanding), so the tube is a region of its own, and the timed mine is armed from the cell it is rolled in from.
TEST(BotSligs, DISABLED_AoARollInASleepingSligsReachWakesItAndTheTimedMineIsArmedFromOutside)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 315, 1000, 315, 0));
    // (a tube: a ceiling 40 over the floor, walls down to it at both ends)
    in.mLines.push_back(Line(410, 275, 505, 275, 3));
    in.mLines.push_back(Line(410, 0, 410, 275, 2));
    in.mLines.push_back(Line(505, 0, 505, 275, 1));
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 1, 563, 291, 587, 315);
    slig.mState = 1;
    slig.mInputs[2] = 6;
    world.mEntities.push_back(slig);
    world.mTlvs.push_back(&none);
    Entity mine = MakeEntity(EntityKind::eTimedMine, 2, 528, 305, 548, 315);
    mine.mInputs[0] = 30;
    world.mEntities.push_back(mine);
    world.mTlvs.push_back(&none);
    s32 rollIn = -1;
    s32 walkFar = -1;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        const NavEdge& e = g.Edges()[k];
        const NavNode& to = g.Nodes()[e.mTo];
        rollIn = rollIn < 0 && e.mKind == EdgeKind::eRoll && !e.mLeft && to.mX >= 440 && to.mX <= 500 ? static_cast<s32>(k) : rollIn;
        walkFar = walkFar < 0 && e.mKind == EdgeKind::eWalk && to.mX < 380 ? static_cast<s32>(k) : walkFar;
    }
    ASSERT_GE(rollIn, 0);
    ASSERT_GE(walkFar, 0);
    EXPECT_EQ(Domain::SleeperWokenLanding(g, world, g.Edges()[rollIn]), 1);
    EXPECT_EQ(Domain::SleeperWokenLanding(g, world, g.Edges()[walkFar]), 0);
    s32 arm = -1;
    s32 retreat = -1;
    ASSERT_EQ(Domain::TimedMineFor(g, world, world.mEntities[0], &arm, &retreat), &world.mEntities[1]);
    const Domain d = Domain::Build(g, world, g.NodeAt(290, 315, false), nullptr, false, true);
    EXPECT_NE(d.mRegions[arm], d.mRegions[retreat]);
    const Goap::Action* armIt = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        armIt = a.mName.rfind("Arm TimedMine#2 ", 0) == 0 ? &a : armIt;
    }
    ASSERT_NE(armIt, nullptr) << d.Text();
    EXPECT_TRUE(HasFact(armIt->mPre, Key::kRegion, d.mRegions[retreat] + 1));
    EXPECT_TRUE(HasFact(armIt->mEffects, Key::Mud(1), 2));
    // (AE: none of it)
    NavGraph ae;
    ae.Build(in);
    EXPECT_EQ(Domain::SleeperWokenLanding(ae, world, g.Edges()[rollIn]), 0);
}

// AO, Rupture Farms' path 15, Secret Area A: down off his ledge to 1464,1278 by the Slig asleep at 1589,1173 on the ledge beside
// it, the landing woke it (SleeperWokenLanding), it walked off its own ledge after him and shot him. Woken where it can walk
// to where he lands, it has to be dead first; woken where it can't come (asleep on a floor below), the way is there dearly.
TEST(BotSligs, DISABLED_AoADropWhereTheSligItWakesCanWalkAfterHimNeedsItDeadFirst)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1100, 1278, 1700, 1278, 0));
    in.mLines.push_back(Line(1378, 1173, 1475, 1173, 0));
    in.mLines.push_back(Line(1530, 1173, 1640, 1173, 0));
    NavGraph g;
    g.Build(in);
    relive::Path_TLV none;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 1, 1577, 1149, 1601, 1173);
    slig.mState = 1;
    slig.mInputs[2] = 12; // (every way down off the west ledge in its reach: the domain keeps one crossing per pair of regions)
    world.mEntities.push_back(slig);
    world.mTlvs.push_back(&none);
    std::vector<s32> woken;
    for (std::size_t k = 0; k < g.Edges().size(); k++)
    {
        const NavEdge& e = g.Edges()[k];
        const NavNode& from = g.Nodes()[e.mFrom];
        const NavNode& to = g.Nodes()[e.mTo];
        if (from.mY < 1200 && from.mX < 1480 && to.mY > 1250 && Domain::SleeperWokenLanding(g, world, e) == 1)
        {
            woken.push_back(static_cast<s32>(k));
        }
    }
    std::string edges;
    for (const NavEdge& e : g.Edges())
    {
        edges += g.Nodes()[e.mFrom].mY < 1200 && g.Nodes()[e.mTo].mY > 1250 ? " " + g.EdgeName(e) + " " + std::to_string(g.Nodes()[e.mFrom].mX) + "->" + std::to_string(g.Nodes()[e.mTo].mX) + "=" + std::to_string(Domain::SleeperWokenLanding(g, world, e)) : "";
    }
    ASSERT_FALSE(woken.empty()) << edges;
    EXPECT_TRUE(Domain::WokenSligComesTo(g, world, 1, g.Edges()[woken[0]].mTo));
    const Domain d = Domain::Build(g, world, g.NodeAt(1389, 1173, false), nullptr, false, true);
    s32 crossings = 0;
    for (const s32 k : woken)
    {
        const NavEdge& e = g.Edges()[k];
        const std::string name = "Cross " + g.EdgeName(e) + " " + std::to_string(g.Nodes()[e.mFrom].mX) + "," + std::to_string(g.Nodes()[e.mFrom].mY) + "->" +
                                 std::to_string(g.Nodes()[e.mTo].mX) + "," + std::to_string(g.Nodes()[e.mTo].mY);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName == name)
            {
                crossings++;
                EXPECT_TRUE(HasFact(a.mPre, Key::Mud(1), 2)) << name;
            }
        }
    }
    EXPECT_GT(crossings, 0) << edges << "\n" << d.Text();

    // (asleep on the floor below instead: woken, it can't climb up to the ledge he lands on, and the way is there with it alive)
    World below;
    Entity low = MakeEntity(EntityKind::eSlig, 1, 1577, 1254, 1601, 1278);
    low.mState = 1;
    low.mInputs[2] = 5;
    below.mEntities.push_back(low);
    below.mTlvs.push_back(&none);
    const s32 ledge = g.NodeAt(1564, 1173, false);
    ASSERT_GE(ledge, 0);
    EXPECT_FALSE(Domain::WokenSligComesTo(g, below, 1, ledge));
    // (nor on its own floor: beside him there, the way's other rules see to it)
    EXPECT_FALSE(Domain::WokenSligComesTo(g, below, 1, g.NodeAt(1200, 1278, false)));
    // (AE: none of it)
    NavGraph ae;
    ae.Build(in);
    EXPECT_FALSE(Domain::WokenSligComesTo(ae, world, 1, g.Edges()[woken[0]].mTo));
}

#include "../BotTestsShared.hpp"

// RuptureFarms' path 15, Secret A as its data has it: the floor of 798, the meat saws of 1461 (no rest as sw14 is as it was) and
// 1537 (30 frames' rest as it is, none the other way), Lever#15009 of sw12 in 1453..1525 that turns sw13 and sw14 through a timer,
// the electric walls of sw13 at 1572 and sw14 at 1437, #15005 at 1614
static SweepAt Rf15Saw(s32 x1, s32 rest, s32 flipRest)
{
    SweepAt saw;
    saw.mX1 = x1;
    saw.mX2 = x1 + 24;
    saw.mY1 = 706;
    saw.mY2 = 729;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = (rest > 0 ? 3 : 6) * 256;
    saw.mRest = rest;
    saw.mNextRest = rest;
    saw.mByMiddle = true;
    saw.mFlipSwitch = 14;
    saw.mFlipValue = 1;
    saw.mFlipRest = flipRest;
    return saw;
}

static NavInput Rf15Floor()
{
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(1300, 798, 1650, 798, 0));
    NavFeature wall13 = Feature(FeatureKind::eBarrier, 1568, 727, 1576, 797);
    wall13.mSwitch = 13;
    wall13.mStartClosed = true;
    wall13.mBeam = true;
    in.mFeatures.push_back(wall13);
    return in;
}

// AO, the Rupture Farms return's path 15, camera column 5: the floor of 792 with Slig#17008 on it and the hole at its right end,
// the ledge of 690 over it with the boom machine, and under them the floor of 1175 with the zone of switch 60 at the hole's foot,
// which lets out the four Sligs of the spawners over that floor (two that keep to 5549..5623, two to 5648..5722).
static NavInput SpawnTrapInput()
{
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(5249, 690, 5523, 690, 0));
    in.mLines.push_back(Line(5598, 690, 5872, 690, 0));
    in.mLines.push_back(Line(5219, 792, 5623, 792, 0));
    in.mLines.push_back(Line(5224, 1175, 5970, 1175, 0));
    in.mLines.push_back(Line(5224, 1274, 5952, 1274, 0));
    in.mLines.push_back(Line(5399, 574, 5399, 889, 1));
    in.mLines.push_back(Line(5398, 1053, 5398, 1317, 1));
    in.mLines.push_back(Line(5724, 526, 5724, 1354, 2));
    // (the hoists as the map has them: up to the ledges from the floor of 792, and the one at its end over the hole)
    NavFeature up = Feature(FeatureKind::eHoist, 5599, 698, 5623, 800);
    up.mDir = 1;
    in.mFeatures.push_back(up);
    NavFeature upLeft = Feature(FeatureKind::eHoist, 5497, 696, 5521, 798);
    upLeft.mDir = 0;
    in.mFeatures.push_back(upLeft);
    NavFeature hole = Feature(FeatureKind::eHoist, 5599, 793, 5623, 895);
    hole.mDir = 0;
    in.mFeatures.push_back(hole);
    // (the hole's foot is a soft landing)
    in.mFeatures.push_back(Feature(FeatureKind::eSoftLanding, 5573, 1150, 5745, 1182));
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 5573, 1129, 5745, 1181);
    zone.mSwitch = 60;
    zone.mA = 0;
    zone.mAnyScale = true;
    in.mFeatures.push_back(zone);
    return in;
}

static World SpawnTrapWorld(bool chasers = false)
{
    static relive::Path_TLV none;
    static relive::Path_SligSpawner spawnerTlv;
    spawnerTlv.mTlvType = ReliveTypes::eSligSpawner;
    World world;
    // (the boom machine on the ledge)
    world.mEntities.push_back(MakeEntity(EntityKind::eRockSack, 17013, 5473, 663, 5498, 696));
    world.mEntities.back().mInputs[1] = 2;
    world.mTlvs.push_back(&none);
    Entity guard = MakeEntity(EntityKind::eSlig, 17008, 5474, 775, 5498, 799);
    guard.mBeatMin = 5425;
    guard.mBeatMax = 5573;
    world.mEntities.push_back(guard);
    world.mTlvs.push_back(&none);
    // (the one that stands on the floor of 1175, left of the zone)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 18002, 5449, 1156, 5473, 1180));
    world.mTlvs.push_back(&none);
    const s32 xs[4] = {5599, 5574, 5699, 5674};
    for (s32 k = 0; k < 4; k++)
    {
        Entity spawner = MakeEntity(EntityKind::eSlig, 18009 + static_cast<u32>(k), xs[k], 1058, xs[k] + 24, 1082);
        spawner.mSwitch = 60;
        spawner.mInputs[0] = chasers ? 1 : 0;
        spawner.mBeatMin = k < 2 ? 5549 : 5648;
        spawner.mBeatMax = k < 2 ? 5623 : 5722;
        world.mEntities.push_back(spawner);
        world.mTlvs.push_back(&spawnerTlv);
    }
    world.mRocks = 1;
    return world;
}

TEST(BotDomain, DISABLED_ARunRollsPastASligNotMadeYetWhatEverItSaves)
{
    NavGraph g;
    g.Build(RollPastRoom());
    World world;
    // (facing right, on the screen of 750..1125, 780..1040)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 13000, 775, 860, 799, 884));
    const s32 top = g.NodeAt(612, 720, false);
    const s32 floor = g.NodeAt(712, 880, false);
    ASSERT_GE(top, 0);
    ASSERT_GE(floor, 0);
    const auto stepsOf = [](const Domain& d, const Goap::Plan& plan, StepKind kind)
    {
        s32 n = 0;
        for (s32 s : plan.mSteps)
        {
            n += d.mSteps[d.mActions[s].mTag].mKind == kind ? 1 : 0;
        }
        return n;
    };

    // (a region as the planner has it: its number + 1)
    const auto region = [](const Domain& d, s32 node)
    {
        return Goap::Fact{1, d.mRegions[node] + 1};
    };

    // In: off the ledge in front of it and rolled past it, onto the next screen
    const Domain in = Domain::Build(g, world, top, nullptr, false, true);
    s32 drops = 0;
    for (const Goap::Action& a : in.mActions)
    {
        const DomainStep& st = in.mSteps[a.mTag];
        if (st.mKind == StepKind::eDropPast)
        {
            drops++;
            EXPECT_EQ(st.mEntity, 13000u);
            EXPECT_EQ(g.Nodes()[g.Edges()[st.mEdge].mFrom].mX, 812);
            EXPECT_EQ(g.Nodes()[st.mOther].mX, 712);
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), region(in, top)), a.mPre.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), region(in, floor)), a.mEffects.end());
        }
    }
    EXPECT_EQ(drops, 1);

    // Out: rolled in behind it, past it and up the hoist; the hoist on its own wants it dead
    const Domain out = Domain::Build(g, world, floor, nullptr, false, true);
    const Goap::Plan up = Goap::Planner::Find(out.mStart, {region(out, top)}, out.mActions);
    ASSERT_TRUE(up.mFound) << up.mMiss;
    EXPECT_EQ(stepsOf(out, up, StepKind::eRollPast), 1);
    for (std::size_t a = 0; a < out.mActions.size(); a++)
    {
        const DomainStep& st = out.mSteps[out.mActions[a].mTag];
        if (st.mKind == StepKind::eCross && g.Edges()[st.mEdge].mKind == EdgeKind::eHoistUp && g.Edges()[st.mEdge].mFrom == g.NodeAt(812, 880, false))
        {
            EXPECT_NE(std::find(out.mActions[a].mPre.begin(), out.mActions[a].mPre.end(), Goap::Fact{Key::Mud(13000), 2}), out.mActions[a].mPre.end());
        }
    }

    // A run that saves nobody has the same ways: a Slig in the way is in the way whoever is rescued
    const Domain any = Domain::Build(g, world, top, nullptr);
    s32 anyDrops = 0;
    for (const DomainStep& st : any.mSteps)
    {
        anyDrops += st.mKind == StepKind::eDropPast ? 1 : 0;
    }
    EXPECT_EQ(anyDrops, 1);
}

// The Mines' path 2 by Secret 4: a door on the foreground floor to a background floor on the same screen, along which two
// Sligs walk on the next screen. A run that saves Mudokons draws them to the door and takes them over from it, and goes
// onto their floor only with them dead.
TEST(BotDomain, DISABLED_ARunThatSavesDrawsSligsToADoor)
{
    NavInput in;
    in.mLines.push_back(Line(200, 1020, 500, 1020, 0));
    in.mLines.push_back(Line(150, 920, 620, 920, 4));
    NavFeature fg = Feature(FeatureKind::eDoor, 300, 996, 324, 1020);
    fg.mA = 1;
    fg.mB = 2;
    fg.mCamera = 1;
    fg.mDestCamera = 1;
    NavFeature bg = Feature(FeatureKind::eDoor, 254, 896, 278, 920);
    bg.mA = 2;
    bg.mB = 1;
    bg.mCamera = 1;
    bg.mDestCamera = 1;
    bg.mHalf = true;
    in.mFeatures = {fg, bg};
    in.mSaves = true;
    NavGraph g;
    g.Build(in);
    const s32 out = g.NodeAt(312, 1020, false);
    const s32 floor = g.NodeAt(266, 920, true);
    ASSERT_GE(out, 0);
    ASSERT_GE(floor, 0);
    ASSERT_TRUE(HasEdge(g, out, floor, EdgeKind::eDoor));
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 27005, 425, 902, 449, 926));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 27006, 499, 902, 524, 926));
    world.mEntities[0].mHalf = true;
    world.mEntities[1].mHalf = true;
    const auto region = [](const Domain& d, s32 node)
    {
        return Goap::Fact{Key::kRegion, d.mRegions[node] + 1};
    };

    const Domain d = Domain::Build(g, world, out, nullptr, false, true);
    EXPECT_NE(d.mRegions[out], d.mRegions[floor]);
    s32 draws = 0;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[a.mTag];
        if (st.mKind == StepKind::eDoorDraw)
        {
            draws++;
            EXPECT_EQ(st.mEdge >= 0 ? g.Edges()[st.mEdge].mFrom : -1, out);
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), region(d, out)), a.mPre.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(27005), 2}), a.mEffects.end());
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(27006), 2}), a.mEffects.end());
        }
        // (the way onto their floor wants them dead)
        if (st.mKind == StepKind::eCross && st.mEdge >= 0 && g.Edges()[st.mEdge].mTo == floor)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(27005), 2}), a.mPre.end());
        }
    }
    EXPECT_EQ(draws, 1);
    const Goap::Plan onto = Goap::Planner::Find(d.mStart, {region(d, floor)}, d.mActions);
    ASSERT_TRUE(onto.mFound) << onto.mMiss;
    EXPECT_EQ(d.mSteps[d.mActions[onto.mSteps[0]].mTag].mKind, StepKind::eDoorDraw);

    // One of them asleep by the map: not drawn
    World asleep = world;
    asleep.mEntities[1].mState = 1;
    const Domain none = Domain::Build(g, asleep, out, nullptr, false, true);
    for (const DomainStep& st : none.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDoorDraw);
    }
    // A run that saves nobody leaves it all as it was
    const Domain any = Domain::Build(g, world, out, nullptr);
    EXPECT_EQ(any.mRegions[out], any.mRegions[floor]);
    for (const DomainStep& st : any.mSteps)
    {
        EXPECT_NE(st.mKind, StepKind::eDoorDraw);
    }
}

// The Mines' path 2 by Secret 4: a mine in front of a door on a floor below the floor of a Slig, whose end it drops off
// onto the mine. A run that saves Mudokons takes the Slig over from the ledge above and walks it onto the mine.
TEST(BotDomain, DISABLED_ARunThatSavesWalksATakenOverSligOntoAMine)
{
    NavInput in;
    in.mLines.push_back(Line(425, 621, 550, 621, 4));
    in.mLines.push_back(Line(525, 680, 675, 680, 4));
    in.mLines.push_back(Line(475, 740, 600, 740, 4));
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(487, 621, true);
    ASSERT_GE(top, 0);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 21004, 625, 660, 649, 684));
    world.mEntities[0].mHalf = true;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 21006, 506, 729, 518, 742));
    world.mEntities[1].mHalf = true;
    world.mEntities[1].mSwitch = 22006;
    const auto ontoMine = [](const Domain& d)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eBurstSlig && d.mSteps[a.mTag].mOnto == 21006 + 1)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(22006), 1}), a.mEffects.end());
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(21004), 2}), a.mEffects.end());
            }
        }
        return n;
    };
    EXPECT_GE(ontoMine(Domain::Build(g, world, top, nullptr, false, true)), 1);
    EXPECT_EQ(ontoMine(Domain::Build(g, world, top, nullptr)), 0);
}

// The Mines' path 4: the three blind Mudokons of the ledge at 580, facing right, Abe on the floor at 720 under it. A
// hello from 3512 is answered by the one of 3462, the nearest; from 3437, facing left, by the one of 3437 over him.
TEST(BotDomain, AHelloIsAnsweredByTheNearestMudokonAbeFaces)
{
    const Domain::Hearer left{3412, 580, false};
    const Domain::Hearer mid{3437, 580, false};
    const Domain::Hearer right{3462, 580, false};
    EXPECT_FALSE(Domain::HelloReaches(3512, 720, true, mid, {left, right}));
    EXPECT_TRUE(Domain::HelloReaches(3512, 720, true, right, {left, mid}));
    // Level with it he faces it facing the other way to it
    EXPECT_TRUE(Domain::FaceForHello(3437, mid));
    EXPECT_FALSE(Domain::FaceForHello(3512, Domain::Hearer{3600, 580, true}));
    EXPECT_TRUE(Domain::HelloReaches(3437, 720, true, mid, {left, right}));
    EXPECT_FALSE(Domain::HelloReaches(3437, 720, false, mid, {left, right}));
    // From 3462 facing left the one level with him is nearest
    EXPECT_FALSE(Domain::HelloReaches(3462, 720, true, mid, {left, right}));
    // Alone, it answers from anywhere he faces it
    EXPECT_TRUE(Domain::HelloReaches(3512, 720, true, mid, {}));
}

// AE, saving them, the Brewery's path 5 (Zulag 6): the five whose way wants switch 36 off to walk past its wall and on to drop
// through its trap doors. Led as far as the doors (the opening value left out), then dropped by the lever (TrapGathers).
TEST(BotDomain, ZulagSixsTrapDropIsSplitAtTheDoors)
{
    const std::vector<Goap::Fact> both{{Key::kRegion, 2}, {Key::Mud(1001), 0}, {Key::Switch(31), 1}, {Key::Switch(36), 0}, {Key::Switch(36), 1}};
    std::vector<Goap::Fact> lead;
    ASSERT_TRUE(Domain::TrapDropSplit(both, 36, 1, 0, lead));
    EXPECT_EQ(lead.size(), 4u);
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 1}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(31), 1}), lead.end());
    // (the wall's value taken out of the rescue's wants by the open door's, as once #9000 is saved: put back for the lead)
    const std::vector<Goap::Fact> openOnly{{Key::kRegion, 2}, {Key::Switch(31), 1}, {Key::Switch(36), 1}};
    ASSERT_TRUE(Domain::TrapDropSplit(openOnly, 36, 1, 0, lead));
    EXPECT_EQ(lead.size(), 3u);
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 1}), lead.end());
    EXPECT_NE(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    // (a door that opens on 0 the other way round)
    ASSERT_TRUE(Domain::TrapDropSplit(both, 36, 0, 1, lead));
    EXPECT_EQ(std::find(lead.begin(), lead.end(), Goap::Fact{Key::Switch(36), 0}), lead.end());
    // Not a way with no wall that wants the other value, nor a rescue that doesn't want the door open
    EXPECT_FALSE(Domain::TrapDropSplit(both, 36, 1, 1, lead));
    const std::vector<Goap::Fact> shutOnly{{Key::kRegion, 2}, {Key::Switch(36), 0}, {Key::Switch(31), 1}};
    EXPECT_FALSE(Domain::TrapDropSplit(shutOnly, 36, 1, 0, lead));
}

TEST(BotDomain, BreweryZulagFoursGreeterOffThePortalsScreenIsNotWaitedFor)
{
    // Greeter#1008 at 662 on its own screen, portal #3004 at 962: #4005 at 1262 isn't waited on it, #1005 at 437 is
    EXPECT_TRUE(Domain::GreeterOffTheWay(662, 1262, 962, false));
    EXPECT_FALSE(Domain::GreeterOffTheWay(662, 437, 962, false));
    // On the portal's screen: always
    EXPECT_FALSE(Domain::GreeterOffTheWay(837, 1262, 962, true));
    EXPECT_FALSE(Domain::GreeterOffTheWay(1100, 1262, 962, false));
}

TEST(BotDomain, BreweryZulagFoursGreeterInTheGasIsShotBeforeItsLever)
{
    // Greeter#1008 (650..674,444) in the gas of sw202 (425..753, 340..442); #3005 at 837 not in the gas of sw203 (1124..1452)
    EXPECT_TRUE(Domain::GreeterInGas(662, 444, 425, 753, 340, 442));
    EXPECT_FALSE(Domain::GreeterInGas(837, 444, 1124, 1452, 341, 443));
    EXPECT_FALSE(Domain::GreeterInGas(662, 720, 425, 753, 340, 442));
}

// Zulag 8's pens, cut down: three Mudokons on the trap doors of switches 42, 40 and 28, each rescued from the floor once its
// trap door is open ("dropped through its trap door first"), and a flying Slig's pulls that open 42 and 40 but not 28. The two
// are led to the portal together, the one furthest right first and the one nearest the portal leading, after the Slogs of
// the floor are got; every rescue of the three one at a time is left out, and so is a Mudokon's pull of a lever.
TEST(BotDomain, TheMudokonsDroppedFromThePensAreLedToThePortalTogether)
{
    Domain d;
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 2007, 950, 600, 974, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3003, 1375, 600, 1399, 624));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 5002, 2125, 600, 2149, 624));
    SlogAt slog;
    slog.mX = 1059;
    slog.mY = 719;
    world.mSlogs.push_back(slog);
    // (and a Sloggie past them all, by the ledge he comes down from: got first as well)
    slog.mX = 2525;
    world.mSlogs.push_back(slog);
    const auto action = [&d](const std::string& name, StepKind kind, u32 entity, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        step.mEntity = entity;
        step.mOther = 1003;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Rescue Mudokon#2007 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 2007, {{Key::kRegion, 2}, {Key::Switch(42), 1}}, {{Key::Mud(2007), 1}, {Key::Switch(5), 1}});
    action("Rescue Mudokon#3003 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 3003, {{Key::kRegion, 6}, {Key::Switch(40), 1}, {Key::Switch(42), 1}}, {{Key::Mud(3003), 1}, {Key::Switch(5), 1}});
    action("Rescue Mudokon#5002 via BirdPortal#1003, dropped through its trap door first", StepKind::eRescue, 5002, {{Key::kRegion, 10}, {Key::Switch(28), 1}}, {{Key::Mud(5002), 1}});
    action("Rescue Mudokon#2007 via BirdPortal#1003", StepKind::eRescue, 2007, {{Key::kRegion, 47}}, {{Key::Mud(2007), 1}});
    action("Have the flying Slig of FlierSpawner#11006 pull Lever#2006 sw22 on", StepKind::eFlierPull, 11006, {{Key::kRegion, 13}}, {{Key::Switch(22), 1}, {Key::Switch(42), 1}});
    action("Have the flying Slig of FlierSpawner#11006 pull Lever#3002 sw21 on", StepKind::eFlierPull, 11006, {{Key::kRegion, 13}}, {{Key::Switch(21), 1}, {Key::Switch(40), 1}});
    action("Use Lever#5001 sw19 on", StepKind::eUse, 5001, {{Key::kRegion, 22}}, {{Key::Switch(28), 1}});
    action("Have Mudokon#3003 work Lever#3002 sw21 from 1337,720", StepKind::eUse, 3003, {{Key::kRegion, 6}}, {{Key::Switch(21), 1}});
    // (and one dropped already, on the floor under its pen: led with them)
    Entity dropped = MakeEntity(EntityKind::eMudokon, 4007, 1700, 600, 1724, 624);
    dropped.mLive = true;
    dropped.mLiveX = 1712;
    dropped.mLiveY = 720;
    world.mEntities.push_back(dropped);
    action("Rescue Mudokon#4007 via BirdPortal#1003", StepKind::eRescue, 4007, {{Key::kRegion, 6}}, {{Key::Mud(4007), 1}});
    Domain::PenGroup group;
    ASSERT_TRUE(Domain::PenDrops(d, world, group));
    ASSERT_EQ(group.mMuds, (std::vector<u32>{4007, 3003, 2007}));
    EXPECT_EQ(group.mLead, 2007u);
    EXPECT_EQ(group.mPortal, 1003u);
    const auto has = [](const std::vector<Goap::Fact>& facts, const Goap::Fact& f) { return std::find(facts.begin(), facts.end(), f) != facts.end(); };
    // (from where the one furthest right is had, with its trap door and the other's open, and the Slogs burst over)
    EXPECT_TRUE(has(group.mPre, {Key::kRegion, 6}));
    EXPECT_FALSE(has(group.mPre, {Key::kRegion, 2}));
    EXPECT_TRUE(has(group.mPre, {Key::Switch(40), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::Switch(42), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::PenSlogs(0), 1}));
    EXPECT_TRUE(has(group.mPre, {Key::PenSlogs(1), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(2007), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(3003), 1}));
    EXPECT_TRUE(has(group.mGives, {Key::Mud(4007), 1}));
    EXPECT_FALSE(has(group.mGives, {Key::Mud(5002), 1}));
    for (const Goap::Action& a : d.mActions)
    {
        const bool out = d.mSteps[a.mTag].mKind == StepKind::eRescue || a.mName.rfind("Have Mudokon#", 0) == 0;
        EXPECT_EQ(has(a.mPre, {Key::Switch(255), 7}), out) << a.mName;
    }
    // (with only one to be had: no group, and its own rescue once the Slogs are burst)
    Domain one;
    one.mSteps = d.mSteps;
    one.mActions = {d.mActions[0], d.mActions[4]};
    one.mActions[0].mPre.pop_back();
    EXPECT_FALSE(Domain::PenDrops(one, world, group));
    EXPECT_FALSE(has(one.mActions[0].mPre, {Key::Switch(255), 7}));
    EXPECT_TRUE(has(one.mActions[0].mPre, {Key::PenSlogs(0), 1}));
}

// AO save_all: the count a level's way out sets (KillUnsavedMuds) is not a Mudokon's death
TEST(BotDomain, AnAoLevelsWayOutWritingOffTheOnesLeftIsNoMudokonsDeath)
{
    // the Stock Yards' path 6: 28 to kill less the rescued
    EXPECT_TRUE(Domain::AoWrittenOff(28, 2, 0, 26));
    EXPECT_TRUE(Domain::AoWrittenOff(28, 27, 0, 1));
    // one more after that is a death; so is one in a path without the TLV; all saved is nothing
    EXPECT_FALSE(Domain::AoWrittenOff(28, 2, 26, 27));
    EXPECT_FALSE(Domain::AoWrittenOff(0, 2, 0, 26));
    EXPECT_FALSE(Domain::AoWrittenOff(28, 2, 0, 1));
    EXPECT_FALSE(Domain::AoWrittenOff(28, 28, 0, 0));
}

// AO save_all: a Slig's beat turns at the left edge of its right bound
TEST(BotDomain, AnAoSligsBeatEndsShortOfItsRightBoundsLeftEdge)
{
    // RuptureFarms' path 16: bounds 6377..6401 and 6597..6621 (it turns at 6584); the other's 6574..6598 and 6748..6772
    Entity left = MakeEntity(EntityKind::eSlig, 7012, 6499, 294, 6523, 318);
    left.mBeatMin = 6377;
    left.mBeatMax = 6621;
    left.mBeatTurnMax = 6597;
    Entity right = MakeEntity(EntityKind::eSlig, 7011, 6699, 293, 6722, 317);
    right.mBeatMin = 6574;
    right.mBeatMax = 6772;
    right.mBeatTurnMax = 6748;
    // the trap door, two cells from 6598 (and as its TLV has it, 6623..6647)
    EXPECT_FALSE(Domain::AoBeatReaches(left, 6598, 6648));
    EXPECT_FALSE(Domain::AoBeatReaches(left, 6623, 6647));
    EXPECT_TRUE(Domain::AoBeatReaches(right, 6598, 6648));
    // a door left of its left bound's left edge: no
    EXPECT_FALSE(Domain::AoBeatReaches(right, 6500, 6570));
    // bounds not known: as before
    left.mBeatTurnMax = 0;
    EXPECT_TRUE(Domain::AoBeatReaches(left, 6598, 6648));
}

// AO save_all: the Mudokon's own way is wanted open where Abe has a way round
TEST(BotDomain, DISABLED_AnAoRescueWantsTheMudokonsOwnWayOpenWhereAbeHasAWayRound)
{
    // A floor with an electric wall on it (switch 26, on), and a ledge over it with a hoist at each end
    NavInput in = AoInput();
    in.mSaves = true;
    in.mLines.push_back(Line(0, 195, 1000, 195, 0));
    in.mLines.push_back(Line(240, 100, 615, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 250, 100, 274, 195));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 560, 100, 584, 195));
    // (AO's cells lie between 240 and 615 of each camera)
    NavFeature wall = Feature(FeatureKind::eBarrier, 400, 175, 424, 195);
    wall.mSwitch = 26;
    wall.mStartClosed = true;
    wall.mBeam = true;
    in.mFeatures.push_back(wall);
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1002, 500, 171, 524, 195));
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 1003, 290, 171, 314, 195);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const auto rescuePre = [&world](const NavGraph& nav, bool saves)
    {
        const Domain d = Domain::Build(nav, world, nav.NodeAt(512, 195, false), nullptr, false, saves);
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#1002 via", 0) == 0)
            {
                return a.mPre;
            }
        }
        return std::vector<Goap::Fact>{};
    };
    const Domain d = Domain::Build(g, world, g.NodeAt(512, 195, false), nullptr, false, true);
    ASSERT_GE(g.NodeAt(512, 195, false), 0) << g.Text();
    ASSERT_GE(g.NodeAt(302, 195, false), 0);
    ASSERT_EQ(d.mRegions[g.NodeAt(512, 195, false)], d.mRegions[g.NodeAt(302, 195, false)]) << g.Text();
    const std::vector<Goap::Fact> pre = rescuePre(g, true);
    if (pre.empty())
    {
        std::string names;
        for (const Goap::Action& a : d.mActions)
        {
            names += a.mName + "\n";
        }
        ADD_FAILURE() << names << g.Text();
    }
    ASSERT_FALSE(pre.empty());
    EXPECT_NE(std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(26), 1}), pre.end());
    // AO `any`, and AE: as before, nothing wanted of the wall
    const std::vector<Goap::Fact> any = rescuePre(g, false);
    EXPECT_EQ(std::find(any.begin(), any.end(), Goap::Fact{Key::Switch(26), 1}), any.end());
    NavInput ae = in;
    NavGraph gae;
    gae.Build(ae);
    const std::vector<Goap::Fact> aePre = rescuePre(gae, true);
    EXPECT_EQ(std::find(aePre.begin(), aePre.end(), Goap::Fact{Key::Switch(26), 1}), aePre.end());
}

TEST(BotDomain, AGreeterInTheGasIsDeadBeforeItsLeverInAnyPath)
{
    // The same plan in Zulag 4's path 18 and any other path of the Brewery: no rule depends on the path
    const auto build = [](s32 path)
    {
        NavInput in;
        in.mSaves = true;
        in.mPath = path;
        in.mLines.push_back(Line(0, 444, 900, 444, 0));
        World world;
        Entity gas = MakeEntity(EntityKind::eLaughingGas, 2000, 425, 340, 753, 442);
        gas.mSwitch = 202;
        world.mEntities.push_back(gas);
        Entity lever = MakeEntity(EntityKind::eLever, 1001, 100, 420, 124, 444);
        lever.mSwitch = 202;
        lever.mOp = 2;
        world.mEntities.push_back(lever);
        Entity mud = MakeEntity(EntityKind::eMudokon, 1005, 500, 420, 524, 440);
        world.mEntities.push_back(mud);
        world.mEntities.push_back(MakeEntity(EntityKind::eGreeter, 1008, 650, 420, 674, 444));
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 444, false), nullptr, false, true);
        return d.Text();
    };
    EXPECT_EQ(build(18), build(4));
}

TEST(BotDomain, NoFartFlownFromAnAwakeSligsFloorInTheOpen)
{
    NavNode open;
    open.mY = 980;
    EXPECT_TRUE(Domain::FartStandInItsSight(open, 980, true));
    // not on its screen, on another floor, or hidden
    EXPECT_FALSE(Domain::FartStandInItsSight(open, 980, false));
    EXPECT_FALSE(Domain::FartStandInItsSight(open, 880, true));
    NavNode shade = open;
    shade.mHidden = true;
    EXPECT_FALSE(Domain::FartStandInItsSight(shade, 980, true));
}

// AE, saving them: a Slog that goes along a floor of the next screen is a hazard for the Shrykull's zap in any level, with no
// rescue chanted before a planned zap (8.6, 8.7, 8.8)
// (9.5) the Greeters and Slogs gone are dead from the start in any level
TEST(BotDomain, DISABLED_GasHazardsAreClearedBeforeItsLeverInAnyLevel)
{
    for (const bool brewery : {true, false})
    {
        NavInput in;
        in.mSaves = true;
        in.mLines.push_back(Line(0, 444, 900, 444, 0));
        World world;
        Entity gas = MakeEntity(EntityKind::eLaughingGas, 2000, 425, 340, 753, 442);
        gas.mSwitch = 202;
        world.mEntities.push_back(gas);
        Entity lever = MakeEntity(EntityKind::eLever, 1001, 100, 420, 124, 444);
        lever.mSwitch = 202;
        lever.mOp = 2;
        world.mEntities.push_back(lever);
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1005, 500, 420, 524, 440));
        Entity slog = MakeEntity(EntityKind::eSlog, 1009, 600, 420, 624, 444);
        slog.mGone = true;
        world.mEntities.push_back(slog);
        NavGraph g;
        g.Build(in);
        const Domain d = Domain::Build(g, world, g.NodeAt(12, 444, false), nullptr, false, true);
        EXPECT_EQ(d.mStart.Get(Key::Mud(1009)), 2) << brewery;
    }
}

TEST(BotDomain, AnAoShrykullPortalsGroupIsLedInAtOneChantForThePower)
{
    const NavGraph g = AoShrykullGraph();
    const World world = AoShrykullWorld(2);
    const s32 abe = g.NodeAt(1412, 195, false);
    ASSERT_GE(abe, 0) << g.Text();
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    // Each led to wait by it, and the other led in with it waiting there: both saved, and the power
    const Goap::Action* wait = FindAction(d, "Lead Mudokon#6002 to wait by BirdPortal#8004");
    ASSERT_NE(wait, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(wait->mEffects.begin(), wait->mEffects.end(), Goap::Fact{Key::LedDown(6002), 1}), wait->mEffects.end());
    const Goap::Action* group = FindAction(d, "Rescue Mudokon#8005 via BirdPortal#8004 with the 1 waiting there");
    ASSERT_NE(group, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(group->mPre.begin(), group->mPre.end(), Goap::Fact{Key::LedDown(6002), 1}), group->mPre.end());
    for (const Goap::Fact& f : {Goap::Fact{Key::Mud(6002), 1}, Goap::Fact{Key::Mud(8005), 1}, Goap::Fact{Key::kShrykull, 1}})
    {
        EXPECT_NE(std::find(group->mEffects.begin(), group->mEffects.end(), f), group->mEffects.end()) << f.mKey;
    }
    // One alone loses the power: dearer than the two together
    const Goap::Action* single = FindAction(d, "Rescue Mudokon#6002 via BirdPortal#8004");
    ASSERT_NE(single, nullptr);
    EXPECT_GE(single->mCost, Domain::kShrykullSingleDearer);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(6002), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss;
    bool viaGroup = false;
    for (const s32 i : plan.mSteps)
    {
        viaGroup = viaGroup || d.mActions[i].mName.find("waiting there, for the Shrykull") != std::string::npos;
    }
    EXPECT_TRUE(viaGroup);
}

TEST(BotDomain, AnAoShrykullPortalWithTooFewMudokonsLeftPlansNoGroup)
{
    const NavGraph g = AoShrykullGraph();
    const World world = AoShrykullWorld(3);
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    EXPECT_EQ(FindAction(d, "Lead Mudokon#6002 to wait by"), nullptr);
    const Goap::Action* single = FindAction(d, "Rescue Mudokon#6002 via BirdPortal#8004");
    ASSERT_NE(single, nullptr) << ActionNames(d);
    EXPECT_LT(single->mCost, Domain::kShrykullSingleDearer);
    EXPECT_EQ(FindAction(d, "Zap the screen"), nullptr);
}

TEST(BotDomain, AnAoMudokonOnTheShrykullPortalsFloorRunsInWithTheOthers)
{
    // (Mudokon::FindBirdPortal: one on its floor within the display's width runs to it when it opens: no lead for it)
    const NavGraph g = AoShrykullGraph();
    World world = AoShrykullWorld(2);
    world.mEntities[0].mX1 = 1988;
    world.mEntities[0].mX2 = 2012;
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    EXPECT_EQ(d.mStart.Get(Key::LedDown(6002)), 1);
    EXPECT_EQ(FindAction(d, "Lead Mudokon#6002 to wait by"), nullptr) << ActionNames(d);
    ASSERT_NE(FindAction(d, "Rescue Mudokon#8005 via BirdPortal#8004 with the 1 waiting there"), nullptr) << ActionNames(d);
}

TEST(BotDomain, AnAoShrykullZapKillsTheSligsOfAScreenAndChantsWaitForIt)
{
    const NavGraph g = AoShrykullGraph();
    const World world = AoShrykullWorld(2);
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    // A screen of a Slig alone is zapped (AO Shrykull::CanKill), and the Slig is dead
    const Goap::Action* zap = FindAction(d, "Zap the screen");
    ASSERT_NE(zap, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Mud(6005), 2}), zap->mEffects.end());
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::kShrykull, 0}), zap->mEffects.end());
    // With the power a chant is the Shrykull's: the rescues wait for the zap
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Rescue ", 0) == 0)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kShrykull, 0}), a.mPre.end()) << a.mName;
        }
    }
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(6005), 2}}, d.mActions);
    EXPECT_TRUE(plan.mFound) << plan.mMiss;
    // (AO `any`: no group, no zap)
    const Domain any = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, false);
    EXPECT_EQ(FindAction(any, "Zap the screen"), nullptr);
    EXPECT_EQ(FindAction(any, "Lead Mudokon#6002 to wait by"), nullptr);
}

TEST(BotDomain, OnlyAPlainChantWaitsForTheShrykullsZap)
{
    EXPECT_TRUE(Domain::ShrykullChantWaits(StepKind::eRescue, "Rescue Mudokon#1 via BirdPortal#2"));
    EXPECT_TRUE(Domain::ShrykullChantWaits(StepKind::eSligLock, "Open SligLock#2003 sw29 with Slig#3008 called by Lever#3003"));
    EXPECT_TRUE(Domain::ShrykullChantWaits(StepKind::eUse, "Take over Slig#11006 from 2313,215 and pull Lever#7002 sw84 with it"));
    EXPECT_FALSE(Domain::ShrykullChantWaits(StepKind::eShrykull, "Zap the screen of 1,2 as the Shrykull from 3,4"));
    EXPECT_FALSE(Domain::ShrykullChantWaits(StepKind::eLeadOff, "Lead Mudokon#6002 to wait by BirdPortal#8004 for the Shrykull"));
    EXPECT_FALSE(Domain::ShrykullChantWaits(StepKind::eCross, "Cross walk 1,2->3,4"));
}

// AO, saving them: one of a Shrykull portal's group whose way to it is a lift ride is no member of it (the Rupture Farms
// return's path 7: led onto the lift for portal 10001, "the Mudokon keeps wandering off")
TEST(BotDomain, DISABLED_AnAoWayToAPortalOnlyByALiftNeedsTheLift)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 100, 176, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 300, 176, 324));
    NavGraph g;
    g.Build(in);
    const s32 bottom = g.NodeAt(37, 300, false);
    ASSERT_GE(bottom, 0) << g.Text();
    EXPECT_TRUE(Domain::AoWayNeedsLift(g, 37, 100, false, bottom));
    // (along its own floor: no lift)
    EXPECT_FALSE(Domain::AoWayNeedsLift(g, 87, 300, false, bottom));
    // (no way at all: not a lift's)
    EXPECT_FALSE(Domain::AoWayNeedsLift(g, 37, 900, false, bottom));
}

// AO: a moving bomb is a TimedMine to the game, which the Shrykull zaps (Shrykull::CanKill; the Rupture Farms return's path 2,
// #5005 by the mines on the way to 6001 and 6002)
TEST(BotDomain, AnAoShrykullZapTakesTheMovingBombsOfItsScreen)
{
    const NavGraph g = AoShrykullGraph();
    World world = AoShrykullWorld(2);
    Entity bomb = MakeEntity(EntityKind::eMovingBomb, 5005, 2688, 171, 2712, 195);
    bomb.mSwitch = 7005;
    world.mEntities.push_back(bomb);
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    const Goap::Action* zap = FindAction(d, "Zap the screen");
    ASSERT_NE(zap, nullptr) << ActionNames(d);
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Switch(7005), 1}), zap->mEffects.end());
}

// AO: a spawner's Slig not let out yet is not zapped (the Rupture Farms return's path 2, Slig#5006 of the alarm zone of 200:
// "A single Slig will arrive just after the blast")
TEST(BotDomain, AnAoLeversSpawnerSligThatWalksOffItsScreenIsChantedAtFromALedgeItWalksUnder)
{
    // AO: the lever's spawner lets its Slig down onto the floor, and it walks the floor off its screen. Chanted at from the
    // lever it walked off as the chant took; from the ledge of the next screen it walks under it was his. The Rupture Farms
    // return's path 7: the lever of 74, Slig#9008 off the lift and along 1274, the ledge of 1464,1173: "Run back to the right
    // and jump to the ledge where you can chant and possess the Slig".
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 1274, 1700, 1274, 0));
    in.mLines.push_back(Line(1450, 1173, 1650, 1173, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 1462, 1173, 1486, 1270));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eLever, 9004, 290, 1250, 340, 1274));
    world.mEntities.back().mSwitch = 74;
    Entity spawner = MakeEntity(EntityKind::eSlig, 9008, 425, 1054, 449, 1078);
    spawner.mSwitch = 74;
    world.mEntities.push_back(spawner);
    s32 side = 0;
    const s32 ledge = Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side);
    ASSERT_GE(ledge, 0);
    EXPECT_EQ(g.Nodes()[ledge].mY, 1173);
    EXPECT_EQ(g.CameraOf(g.Nodes()[ledge].mX, 1168), g.CameraOf(1500, 1168));
    EXPECT_EQ(side, 1);
    // (not one that starts out after him: it comes down shooting, SpawnLandsOn's)
    world.mEntities[1].mInputs[0] = 1;
    EXPECT_LT(Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side), 0);
    world.mEntities[1].mInputs[0] = 0;
    // (nor to a screen another Slig is awake on)
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 8003, 1527, 1250, 1551, 1274));
    EXPECT_LT(Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side), 0);
    world.mEntities.back().mGone = true;
    EXPECT_GE(Domain::SpawnWalkOffCell(g, world, world.mEntities[0], world.mEntities[1], &side), 0);
}

TEST(BotDomain, AnAoShrykullZapDoesNotTakeASpawnersSligNotOutYet)
{
    const NavGraph g = AoShrykullGraph();
    World world = AoShrykullWorld(2);
    Entity spawner = MakeEntity(EntityKind::eSlig, 5006, 2488, 171, 2512, 195);
    spawner.mSwitch = 200;
    world.mEntities.push_back(spawner);
    EXPECT_TRUE(Domain::ShrykullSpawnerNotOut(world, world.mEntities.back()));
    const Domain d = Domain::Build(g, world, g.NodeAt(1412, 195, false), nullptr, false, true);
    const Goap::Action* zap = FindAction(d, "Zap the screen");
    ASSERT_NE(zap, nullptr) << ActionNames(d);
    EXPECT_EQ(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Mud(5006), 2}), zap->mEffects.end());
    EXPECT_NE(std::find(zap->mEffects.begin(), zap->mEffects.end(), Goap::Fact{Key::Mud(6005), 2}), zap->mEffects.end());
    // (once out it is)
    world.mEntities.back().mLive = true;
    EXPECT_FALSE(Domain::ShrykullSpawnerNotOut(world, world.mEntities.back()));
}

// AO, saving them: a Mudokon a cell from a mine is led out of the reach of its blast and told to wait before it is blown up
// (the Rupture Farms return's path 16, #6002 by Mine#6022: "Have the Mudokon follow you to the left and tell him to wait")
TEST(BotDomain, AMudokonByAMineIsLedOutOfItsBlastBeforeItIsBlownUpInAoSaveAll)
{
    NavInput in;
    in.mSaves = true;
    in.mLines.push_back(Line(0, 100, 1000, 100, 0));
    NavFeature mine = Feature(FeatureKind::eHazard, 600, 80, 624, 104);
    mine.mSwitch = World::HazardSwitch(20);
    in.mFeatures.push_back(mine);
    NavGraph g;
    g.Build(in);
    World world;
    Entity m = MakeEntity(EntityKind::eMine, 20, 600, 80, 624, 104);
    m.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(m);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 9, 563, 60, 587, 100));
    world.mRocks = 2;
    const Goap::Fact blown{Key::Switch(World::HazardSwitch(20)), 1};
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr, false, true);
    const Goap::Action* aside = nullptr;
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind == StepKind::eMudAside)
        {
            aside = &a;
        }
        if (d.mSteps[a.mTag].mKind == StepKind::eBlow)
        {
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Aside(9), 1}), a.mPre.end()) << a.mName;
        }
    }
    ASSERT_NE(aside, nullptr) << d.Text();
    // (led to a cell out of the blast's reach with a margin, on its side of the mine)
    const NavNode& stage = g.Nodes()[d.mSteps[aside->mTag].mEdge];
    EXPECT_FALSE(Domain::InBlast(612, 104, stage.mX, stage.mY, false, 75)) << stage.mX;
    EXPECT_LT(stage.mX, 600);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {blown}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << d.Text();
    bool asideFirst = false;
    for (const s32 k : plan.mSteps)
    {
        const StepKind kind = d.mSteps[d.mActions[k].mTag].mKind;
        asideFirst = asideFirst || kind == StepKind::eMudAside;
        if (kind == StepKind::eBlow)
        {
            break;
        }
    }
    EXPECT_TRUE(asideFirst);

    // A Mudokon out of the blast's reach is no matter
    world.mEntities.back() = MakeEntity(EntityKind::eMudokon, 9, 263, 60, 287, 100);
    const Domain far = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr, false, true);
    for (const Goap::Action& a : far.mActions)
    {
        EXPECT_NE(far.mSteps[a.mTag].mKind, StepKind::eMudAside) << a.mName;
    }
}

// AO: any chant lets a held ring go (Abe::Motion_150_Chant), so the plain chants (a rescue, a take-over) use it up; and a ring
// is brought only into a path with mines and no giver of its own
TEST(BotDomain, AChantUsesUpAHeldRingInAo)
{
    Domain d;
    d.mStart.Set(Key::kRing, 1);
    const auto action = [&d](const std::string& name, StepKind kind, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mCost = 100;
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Take over Slig#7 and burst it from 100,100", StepKind::eBurstSlig, {{Key::Mud(7), 0}}, {{Key::Mud(7), 2}});
    action("Blow up the bombs of screen 5 with the ring from 200,100", StepKind::eRingBlast, {{Key::kRing, 1}}, {{Key::kRing, 0}, {Key::Switch(20), 1}});
    action("Use Lever#3 sw9 on", StepKind::eUse, {}, {{Key::Switch(9), 1}});
    Domain::ChantsSpendRing(d);
    EXPECT_NE(std::find(d.mActions[0].mEffects.begin(), d.mActions[0].mEffects.end(), Goap::Fact{Key::kRing, 0}), d.mActions[0].mEffects.end());
    EXPECT_EQ(d.mActions[2].mEffects.size(), 1u);
    // (a plan that lets the ring go on the take-over, blowing nothing up, ranks after any that doesn't)
    const Goap::Plan burst = Goap::Planner::Find(d.mStart, {{Key::Mud(7), 2}}, d.mActions);
    ASSERT_TRUE(burst.mFound) << burst.mMiss;
    EXPECT_TRUE(::Bot::Bot::PlanWastesRing(burst, d.mActions, d));
    const Goap::Plan blast = Goap::Planner::Find(d.mStart, {{Key::Switch(20), 1}, {Key::Mud(7), 2}}, d.mActions);
    ASSERT_TRUE(blast.mFound) << blast.mMiss;
    EXPECT_FALSE(::Bot::Bot::PlanWastesRing(blast, d.mActions, d));
    const Goap::Plan lever = Goap::Planner::Find(d.mStart, {{Key::Switch(9), 1}}, d.mActions);
    EXPECT_FALSE(::Bot::Bot::PlanWastesRing(lever, d.mActions, d));
    PathSummary next;
    EXPECT_FALSE(next.WantsRingBrought());
    next.mMines = 2;
    EXPECT_TRUE(next.WantsRingBrought());
    next.mRingGivers = 1;
    EXPECT_FALSE(next.WantsRingBrought());
}

// AO: a ring's blast takes the Sligs that stand within the reach of the still bombs of its screen, as a mine's blast takes a Slig
// asleep by it (SleeperMines). The Rupture Farms return's path 16, Slig#7012 between the UXBs of 6486 and 6534.
TEST(BotDomain, ARingBlastKillsASligByTheBombsInAo)
{
    NavInput in;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 1000, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mRing = true;
    Entity uxb = MakeEntity(EntityKind::eUxb, 20, 600, 80, 624, 100);
    uxb.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(uxb);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 30, 625, 50, 649, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 31, 900, 50, 924, 100));
    // (a disarmed UXB goes up with the ring too, and takes the Slig by it)
    Entity off = MakeEntity(EntityKind::eUxb, 22, 300, 80, 324, 100);
    off.mSwitch = World::HazardSwitch(22);
    off.mGone = true;
    world.mEntities.push_back(off);
    UxbAt offAt;
    offAt.mX = 312;
    offAt.mY = 100;
    offAt.mOff = true;
    world.mUxbs.push_back(offAt);
    world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 32, 330, 50, 354, 100));
    const Domain d = Domain::Build(g, world, g.NodeAt(465, 100, false), nullptr);
    s32 blasts = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (d.mSteps[a.mTag].mKind != StepKind::eRingBlast)
        {
            continue;
        }
        blasts++;
        EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(30), 2}), a.mEffects.end()) << a.mName;
        EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(32), 2}), a.mEffects.end()) << a.mName;
        EXPECT_EQ(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(31), 2}), a.mEffects.end()) << a.mName;
        // (and from out of the disarmed one's reach)
        EXPECT_FALSE(Domain::InBlast(312, 100, g.Nodes()[d.mSteps[a.mTag].mEdge].mX, 100, false)) << a.mName;
    }
    EXPECT_GE(blasts, 1) << d.Text();
}

// AO: with no ring and none to be had here, a ring is fetched from the next path that has a giver, by the exit into it, and back
// (the only ways out on that errand are the ones back)
TEST(BotDomain, ARingIsFetchedFromTheNextPathWithAGiverInAo)
{
    NavInput in;
    in.mPath = 16;
    in.mCamW = 1024;
    in.mCamH = 480;
    // (the way out a drop off the floor's end, as in BotNav.TheWayOutCanBeADropOffTheEndOfAFloor; AO's cells are 240..615 of a camera)
    in.mLines.push_back(Line(230, 100, 520, 100, 0));
    NavFeature exit = Feature(FeatureKind::ePathExit, 530, 160, 700, 280);
    exit.mAnyScale = true;
    exit.mDestPath = 18;
    exit.mDestLevel = 3;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    Entity mine = MakeEntity(EntityKind::eMine, 20, 303, 80, 327, 104);
    mine.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(mine);
    const auto fetches = [&](const Domain& d)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eRingFetch)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRing, 1}), a.mEffects.end());
                EXPECT_EQ(d.mSteps[a.mTag].mOther, 18u);
            }
        }
        return n;
    };
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr)), 0);
    world.mRingPaths.insert(18);
    world.mRingLevel = 3;
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr);
    std::string exits;
    for (const NavExit& x : g.Exits())
    {
        exits += " node " + std::to_string(x.mNode) + (x.mNode >= 0 ? " at " + std::to_string(g.Nodes()[x.mNode].mX) + " region " + std::to_string(d.mRegions[x.mNode]) : std::string()) + " dest " +
                 std::to_string(g.Input().mFeatures[x.mFeature].mDestPath);
    }
    ASSERT_GE(fetches(d), 1) << "nodes " << g.Nodes().size() << ", exits:" << exits << "\n" << d.Text();
    // (and with it the mine is blown up)
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Switch(World::HazardSwitch(20)), 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << d.Text();
    EXPECT_EQ(d.mSteps[d.mActions[plan.mSteps.front()].mTag].mKind, StepKind::eRingFetch);
    ASSERT_GE(g.Exits().size(), 1u);
    EXPECT_TRUE(::Bot::Bot::RingErrandExit(g, 0, 18, StepKind::eExit));
    EXPECT_FALSE(::Bot::Bot::RingErrandExit(g, 0, 19, StepKind::eExit));
    EXPECT_FALSE(::Bot::Bot::RingErrandExit(g, 0, 18, StepKind::eRingFetch));
}

// AO: a ring errand to the next path, given up (no way back with the ring, as in Scrabania's path 4 -> 6, where the bot went
// out and back six times to STUCK "back and forth between paths"), is not planned again from the same path while nothing there
// has changed; it is once something has. The setup of ARingIsFetchedFromTheNextPathWithAGiverInAo: the mine is only had by
// the fetch.
TEST(BotDomain, ARingErrandGivenUpIsLeftOutOfThePlanTillSomethingChanges)
{
    NavInput in;
    in.mPath = 4;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(230, 100, 520, 100, 0));
    NavFeature exit = Feature(FeatureKind::ePathExit, 530, 160, 700, 280);
    exit.mAnyScale = true;
    exit.mDestPath = 6;
    exit.mDestLevel = 9;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    Entity mine = MakeEntity(EntityKind::eMine, 20, 303, 80, 327, 104);
    mine.mSwitch = World::HazardSwitch(20);
    world.mEntities.push_back(mine);
    world.mRingPaths.insert(6);
    world.mRingLevel = 9;
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr);
    const std::vector<Goap::Fact> goal{{Key::Switch(World::HazardSwitch(20)), 1}};
    std::map<s32, u64> givenUp;
    const auto usable = [&](u64 stateNow)
    {
        std::vector<Goap::Action> out;
        for (const Goap::Action& a : d.mActions)
        {
            if (!::Bot::BotMemory::RingFetchGivenUp(d, a, givenUp, 9, 4, stateNow))
            {
                out.push_back(a);
            }
        }
        return out;
    };
    // Before: the errand is the plan
    const Goap::Plan before = Goap::Planner::Find(d.mStart, goal, usable(77));
    ASSERT_TRUE(before.mFound) << before.mMiss << "\n" << d.Text();
    // Given up from path 4 with the world as it is: no plan for the mine (the errand isn't planned again)
    givenUp[::Bot::BotMemory::RingErrandKey(9, 4, 6)] = 77;
    EXPECT_FALSE(Goap::Planner::Find(d.mStart, goal, usable(77)).mFound);
    // Something changed in path 4 since: planned again
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, goal, usable(78)).mFound);
    // Given up from another path: no matter here
    givenUp.clear();
    givenUp[::Bot::BotMemory::RingErrandKey(9, 5, 6)] = 77;
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, goal, usable(77)).mFound);
}

// AO, saving them: a plan that has him take on the Shrykull's power from a bird portal's group ranks before one that doesn't
// (Bot's goal order, PlanGainsShrykull). The Rupture Farms return's path 16, #6002 led to #8005 before the way west for #1003.
TEST(BotDomain, APlanThatGainsTheShrykullIsKnownInAo)
{
    Domain d;
    const auto action = [&d](const std::string& name, StepKind kind, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects)
    {
        DomainStep step;
        step.mKind = kind;
        Goap::Action a;
        a.mName = name;
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mCost = 100;
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(a);
    };
    action("Rescue Mudokon#6002 via BirdPortal#8004 with the 1 waiting there, for the Shrykull", StepKind::eRescue, {{Key::Mud(6002), 0}}, {{Key::Mud(6002), 1}, {Key::kShrykull, 1}});
    action("Rescue Mudokon#1003 via BirdPortal#1002", StepKind::eRescue, {{Key::Mud(1003), 0}}, {{Key::Mud(1003), 1}});
    const Goap::Plan group = Goap::Planner::Find(d.mStart, {{Key::Mud(6002), 1}}, d.mActions);
    const Goap::Plan plain = Goap::Planner::Find(d.mStart, {{Key::Mud(1003), 1}}, d.mActions);
    ASSERT_TRUE(group.mFound && plain.mFound);
    EXPECT_TRUE(::Bot::Bot::PlanGainsShrykull(group, d.mActions, d));
    EXPECT_FALSE(::Bot::Bot::PlanGainsShrykull(plain, d.mActions, d));
    // (not when he has it already)
    d.mStart.Set(Key::kShrykull, 1);
    EXPECT_FALSE(::Bot::Bot::PlanGainsShrykull(group, d.mActions, d));
}

// AO, saving them: a follower's way through a wall of a switch that a saw nearer the Mudokon never rests at, with a lever of that
// switch (a timer's) between the saw and the wall: the switch is wanted the other way, for the saw (Domain::TurnedOnTheWay)
TEST(BotDomain, AnAoWallSwitchASawBeforeItNeverRestsAtIsWantedTheOtherWay)
{
    NavInput in = Rf15Floor();
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 15009, 1453, 796, 1525, 820);
    lever.mSwitch = 12;
    lever.mOp = 2;
    Entity to14 = MakeEntity(EntityKind::eSwitchLogic, 15008, 1556, 726, 1580, 750);
    to14.mSwitch = 14;
    to14.mInputs[0] = 12;
    to14.mHoldOnly = true;
    world.mEntities = {lever, to14};
    // (sw14 off: the saw of 1537 rests 30, and none with sw14 on, which the wall of 1437 wants)
    world.mSweeps = {Rf15Saw(1447, 0, 30), Rf15Saw(1523, 30, 0)};
    EXPECT_TRUE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 1));
    // (as it is, the way it wants it: kept)
    EXPECT_FALSE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 0));
    // (sw14 on now: the same saw by its rest the other way)
    world.mSwitches[14] = 1;
    world.mSweeps = {Rf15Saw(1447, 30, 0), Rf15Saw(1523, 0, 30)};
    EXPECT_TRUE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 1));
    // (no lever between the saw and the wall: kept)
    world.mEntities = {to14};
    EXPECT_FALSE(Domain::TurnedOnTheWay(g, world, 1614, 798, false, 1464, 14, 1));
}

// AO: with no grenade, grenades are fetched from a path an exit leads into from which a boom machine of the level is had, and
// carried back: the Rupture Farms return's path 16, whose only boom machine is past the drop it is wanted for, and path 20's
// boom machine three paths off by way of path 18. Not with one in hand, nor where the level's throwable is rocks.
TEST(BotDomain, GrenadesAreFetchedFromABoomMachineSomePathsOffInAo)
{
    NavInput in;
    in.mPath = 16;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(230, 100, 520, 100, 0));
    NavFeature exit = Feature(FeatureKind::ePathExit, 530, 160, 700, 280);
    exit.mAnyScale = true;
    exit.mDestPath = 18;
    exit.mDestLevel = 3;
    in.mFeatures.push_back(exit);
    NavGraph g;
    g.Build(in);
    World world;
    world.mRingLevel = 3;
    const auto fetches = [&](const Domain& d, s32* cost)
    {
        s32 n = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (d.mSteps[a.mTag].mKind == StepKind::eGrenadeFetch)
            {
                n++;
                EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kRocks, 1}), a.mEffects.end());
                EXPECT_EQ(d.mSteps[a.mTag].mOther, 18u);
                *cost = a.mCost;
            }
        }
        return n;
    };
    s32 cost = 0;
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr), &cost), 0);
    world.mGrenadePaths[18] = 3;
    const Domain d = Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr);
    ASSERT_EQ(fetches(d, &cost), 1) << d.Text();
    EXPECT_EQ(cost, 3 * Domain::kGrenadeFetchCost);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::kRocks, 1}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << plan.mMiss << "\n" << d.Text();
    EXPECT_EQ(d.mSteps[d.mActions[plan.mSteps.back()].mTag].mKind, StepKind::eGrenadeFetch);
    // (one in hand already, or rocks for the level's throwable: none)
    world.mRocks = 1;
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr), &cost), 0);
    world.mRocks = 0;
    world.mRealRocks = true;
    EXPECT_EQ(fetches(Domain::Build(g, world, g.NodeAt(415, 100, false), nullptr), &cost), 0);
}

// AO: the level's paths walked for a grenade errand: the Rupture Farms return's 15, 16, 18, 19 and 20 (boom machines in 15, 16 and
// 20). From 16 by way of 18 the nearest is 20, three paths off; by way of 15, 15 itself. With 15 and 16 left out (dry), the
// errand goes 16 -> 18 -> 19 -> 20, stocks up in 20, and comes back 20 -> 19 -> 18 -> 16.
// AO: a grenade errand comes back in where the way back from the boom machine comes in, not always by the exit he left by: the
// Rupture Farms return's path 16, out west into path 18, back from 18 at its east end (camera 7), past a drop he can't go back up.
// The plan's fetch gives the region of a way out on that camera.
TEST(BotDomain, AGrenadeErrandComesBackInWhereTheWayBackComesIn)
{
    // (his way out west at cell 3 on camera 1, the east one at cell 40 on camera 7)
    const std::vector<std::pair<s32, s32>> ways{{3, 1}, {40, 7}};
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {7}), 40);
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {1}), 3);
    // (not known: by his own; a camera with no way out: none)
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {}), 3);
    EXPECT_EQ(Domain::GrenadeLanding(3, 1, ways, {5}), -1);
}

// AO, saving them: a Mudokon's own lead out of a blast's reach (Key::Aside) doesn't make it wanted as it is: that is a step
// on its own way to its portal (the Rupture Farms return's path 16, #10005 by Mine#10011 left for its own lead aside, and the
// mine in the way of its portal never went)
TEST(BotDomain, AMudokonLedOutOfABlastIsNotWantedAsItIsForThat)
{
    const u32 here = Key::kRegion;
    const Goap::Fact saved{Key::Mud(10005), 1};
    std::vector<Goap::Action> actions;
    actions.push_back({"Lead Mudokon#10005 out of the blast", {{here, 1}, {Key::Mud(10005), 0}, {Key::Aside(10005), 0}}, {{Key::Aside(10005), 1}, {here, 1}}, 300});
    actions.push_back({"Blow up the mine", {{here, 1}, {Key::Aside(10005), 1}}, {{Key::Switch(11), 1}}, 300});
    actions.push_back({"Rescue", {{here, 1}, {Key::Mud(10005), 0}, {Key::Switch(11), 1}}, {saved}, 400});
    Goap::State start;
    start.Set(here, 1);
    EXPECT_FALSE(Domain::WantedAsItIs(start, saved, actions, false));
    // another Mudokon's lead aside is no step of its own
    actions[0].mEffects.push_back({Key::Aside(10006), 1});
    actions[0].mEffects.erase(actions[0].mEffects.begin());
    EXPECT_TRUE(Domain::WantedAsItIs(start, saved, actions, false));
}

// AO, saving them: a Slig taken over is walked into the zone that lets out spawners' Sligs which walk no chase (SpawnZoneWalk): the
// take-over gives the zone's switch, the throws at the Sligs it lets out want that switch, and the way down into the zone wants
// them dead. So the plan for them is: the Slig taken over and walked in, then a grenade from over the hole. The Rupture Farms
// return's path 15: "Possess the Slig below you and have him drop down one level ... Four other Sligs fall from the sky and kill
// you. Now ... start throwing grenades down the hole".
TEST(BotDomain, AnAoSligTakenOverIsWalkedIntoTheZoneThatLetsOutSligsToBeThrownAt)
{
    const NavInput in = SpawnTrapInput();
    World world = SpawnTrapWorld();
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(5485, 792, false, 12);
    ASSERT_GE(from, 0);
    const NavFeature& zone = in.mFeatures.back();
    ASSERT_EQ(zone.mKind, FeatureKind::eSwitchZone);
    const s32 into = Domain::SpawnZoneWalk(g, world, from, zone);
    std::string downs;
    for (const NavEdge& e : g.Edges())
    {
        if (g.Nodes()[e.mFrom].mY == 792 && g.Nodes()[e.mTo].mY != 792)
        {
            downs += std::string(EdgeKindName(e.mKind)) + " " + std::to_string(g.Nodes()[e.mFrom].mX) + "->" + std::to_string(g.Nodes()[e.mTo].mX) + "," + std::to_string(g.Nodes()[e.mTo].mY) + "; ";
        }
    }
    ASSERT_GE(into, 0) << downs;
    EXPECT_EQ(g.Nodes()[static_cast<std::size_t>(into)].mY, 1175);
    EXPECT_GE(g.Nodes()[static_cast<std::size_t>(into)].mX, 5573);
    EXPECT_LE(g.Nodes()[static_cast<std::size_t>(into)].mX, 5745);
    const s32 abe = g.NodeAt(5635, 690, false, 12);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    s32 walkIn = -1;
    std::set<u32> thrown;
    bool downNeedsThemDead = false;
    s32 inAfter = 0;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        const Goap::Action& a = d.mActions[i];
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind == StepKind::eBurstSlig && st.mEntity == 17008 && st.mZone != 0 && HasFact(a.mEffects, Key::Switch(60), 1))
        {
            walkIn = static_cast<s32>(i);
            EXPECT_TRUE(HasFact(a.mEffects, Key::Mud(17008), 2));
            EXPECT_EQ(st.mZone - 1, into);
        }
        // (a grenade for the one that stands on that floor is gone in after, down the hole into the zone: with the four dead first)
        if (st.mKind == StepKind::eGrenade && st.mEntity == 18002 && g.Nodes()[static_cast<std::size_t>(st.mEdge)].mY < 1000)
        {
            inAfter++;
            for (u32 id = 18009; id <= 18012; id++)
            {
                EXPECT_TRUE(HasFact(a.mPre, Key::Mud(id), 2)) << a.mName << " " << id;
            }
        }
        if (st.mKind == StepKind::eGrenade && st.mEntity >= 18009)
        {
            EXPECT_TRUE(HasFact(a.mPre, Key::Switch(60), 1)) << a.mName;
            EXPECT_TRUE(HasFact(a.mEffects, Key::Mud(st.mEntity), 2)) << a.mName;
            thrown.insert(st.mEntity);
        }
        if (st.mKind == StepKind::eCross && st.mEdge >= 0 && g.Edges()[static_cast<std::size_t>(st.mEdge)].mKind == EdgeKind::eFall)
        {
            const NavNode& to = g.Nodes()[g.Edges()[static_cast<std::size_t>(st.mEdge)].mTo];
            const NavNode& off = g.Nodes()[g.Edges()[static_cast<std::size_t>(st.mEdge)].mFrom];
            if (off.mY == 792 && to.mY == 1175 && to.mX >= 5573 && to.mX <= 5745 && !HasFact(a.mPre, Key::kInvisNow, 1))
            {
                downNeedsThemDead = true;
                for (u32 id = 18009; id <= 18012; id++)
                {
                    EXPECT_TRUE(HasFact(a.mPre, Key::Mud(id), 2)) << a.mName << " " << id;
                }
            }
        }
    }
    ASSERT_GE(walkIn, 0) << d.Text();
    EXPECT_EQ(thrown, (std::set<u32>{18009, 18010, 18011, 18012})) << d.Text();
    EXPECT_TRUE(downNeedsThemDead) << d.Text();
    EXPECT_GT(inAfter, 0) << d.Text();
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(18011), 2}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << d.Text();
    bool sprung = false;
    std::string steps;
    for (const s32 step : plan.mSteps)
    {
        const Goap::Action& a = d.mActions[static_cast<std::size_t>(step)];
        sprung = sprung || (d.mSteps[static_cast<std::size_t>(a.mTag)].mKind == StepKind::eBurstSlig && d.mSteps[static_cast<std::size_t>(a.mTag)].mZone != 0 && HasFact(a.mEffects, Key::Switch(60), 1));
        steps += d.mActions[static_cast<std::size_t>(step)].mName + "; ";
    }
    EXPECT_TRUE(sprung) << steps;
    EXPECT_EQ(d.mSteps[static_cast<std::size_t>(d.mActions[static_cast<std::size_t>(plan.mSteps.back())].mTag)].mKind, StepKind::eGrenade);
    // sprung already: nothing to walk a Slig into
    world.mSwitches[60] = 1;
    EXPECT_LT(Domain::SpawnZoneWalk(g, world, from, zone), 0);
    // ones that come out chasing: not walked into
    const World chasers = SpawnTrapWorld(true);
    EXPECT_LT(Domain::SpawnZoneWalk(g, chasers, from, zone), 0);
}

// AO, saving them: after the Slig taken over was walked in and shot some of them, the ones left are out on their floor (seen there,
// each its spawner's own) with the zone's switch on: thrown at from the screen over them, and planned so. The Rupture Farms
// return's path 15: Slig#17008 shot #18002, #18009 and #18012 before it died; #18010 at 5585 and #18011 at 5660 were left with
// him on the ledge of 690, and no throw was planned for them.
TEST(BotDomain, AnAoSpawnersSligsLeftAfterTheWalkInAreThrownAtFromOverThem)
{
    const NavInput in = SpawnTrapInput();
    World world = SpawnTrapWorld();
    NavGraph g;
    g.Build(in);
    world.mSwitches[60] = 1;
    world.mAbeX = 5410;
    world.mAbeY = 690;
    for (Entity& e : world.mEntities)
    {
        if (e.mId == 17008 || e.mId == 18002 || e.mId == 18009 || e.mId == 18012)
        {
            e.mGone = true;
        }
        if (e.mId == 18010 || e.mId == 18011)
        {
            e.mLive = true;
            // (each with its back to where the way down lands, 5685: no Slig faces it)
            e.mLiveX = e.mId == 18010 ? 5585 : 5710;
            e.mLiveY = 1174;
            SligAt at;
            at.mX = e.mLiveX;
            at.mY = 1174;
            at.mFacingLeft = e.mId == 18010;
            at.mId = e.mId;
            at.mBeatMin = e.mBeatMin;
            at.mBeatMax = e.mBeatMax;
            world.mSligs.push_back(at);
        }
    }
    std::set<u32> targets;
    for (const Domain::GrenadeTarget& t : Domain::GrenadeTargets(in, world, &g))
    {
        if (t.mSlig >= 18009)
        {
            targets.insert(t.mSlig);
            EXPECT_TRUE(t.mStays) << t.mSlig;
            EXPECT_EQ(t.mLetOut, 0) << t.mSlig;
        }
    }
    EXPECT_EQ(targets, (std::set<u32>{18010, 18011}));
    const s32 abe = g.NodeAt(5410, 690, false, 12);
    ASSERT_GE(abe, 0);
    const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
    const Goap::Plan plan = Goap::Planner::Find(d.mStart, {{Key::Mud(18010), 2}, {Key::Mud(18011), 2}}, d.mActions);
    ASSERT_TRUE(plan.mFound) << d.Text();
    s32 throws = 0;
    for (const s32 step : plan.mSteps)
    {
        const Goap::Action& a = d.mActions[static_cast<std::size_t>(step)];
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind == StepKind::eGrenade)
        {
            throws++;
            // (from up over them, not from their floor)
            EXPECT_LT(g.Nodes()[static_cast<std::size_t>(st.mEdge)].mY, 1000) << a.mName;
        }
    }
    EXPECT_EQ(throws, 2);
    // (and the way down to their floor is there still, with the two dead first)
    s32 downs = 0;
    std::string falls;
    for (const Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[static_cast<std::size_t>(st.mEdge)];
        // (seen: unseen is another matter)
        if (g.Nodes()[e.mFrom].mY < 1000 && g.Nodes()[e.mTo].mY == 1175 && !HasFact(a.mPre, Key::kInvisNow, 1))
        {
            downs++;
            falls += a.mName + "; ";
            std::string needs;
            for (const Goap::Fact& f : a.mPre)
            {
                needs += std::to_string(f.mKey) + "=" + std::to_string(f.mValue) + " ";
            }
            EXPECT_TRUE(HasFact(a.mPre, Key::Mud(18010), 2) && HasFact(a.mPre, Key::Mud(18011), 2)) << a.mName << " needs " << needs;
        }
    }
    EXPECT_GT(downs, 0) << d.Text();
    // (with the power to go unseen in hand, the same: they are watchers known by name, and the way down seen is there with them dead)
    world.mInvisCharge = true;
    const Domain withPower = Domain::Build(g, world, abe, nullptr, false, true);
    s32 seenDowns = 0;
    for (const Goap::Action& a : withPower.mActions)
    {
        const DomainStep& st = withPower.mSteps[static_cast<std::size_t>(a.mTag)];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = g.Edges()[static_cast<std::size_t>(st.mEdge)];
        if (g.Nodes()[e.mFrom].mY < 1000 && g.Nodes()[e.mTo].mY == 1175 && !HasFact(a.mPre, Key::kInvisNow, 1))
        {
            seenDowns++;
            EXPECT_TRUE(HasFact(a.mPre, Key::Mud(18010), 2) && HasFact(a.mPre, Key::Mud(18011), 2)) << a.mName;
        }
    }
    EXPECT_GT(seenDowns, 0) << withPower.Text();
}

// AO: what sets switch 70 ends the game, and that is the way out of the path too (as AE's Final Exit wheel is): with only the
// lever of switch 70 in reach, a plan for the way out is had. The Boardroom: #6003's rescue at the portal past the 3 UXBs,
// below falls with no way back to the door, was "no way out after 11 steps", and he was left.
TEST(BotDomain, AnAoLeverThatEndsTheGameIsAWayOut)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 520, 100, 0));
    NavGraph g;
    g.Build(in);
    World world;
    Entity lever = MakeEntity(EntityKind::eLever, 8013, 400, 80, 474, 104);
    lever.mSwitch = 70;
    lever.mOp = 2;
    world.mEntities.push_back(lever);
    const Domain d = Domain::Build(g, world, NodeNear(g, 262, 100), nullptr, false, true);
    const Goap::Plan ended = Goap::Planner::Find(d.mStart, {{Key::kGameEnded, 1}}, d.mActions);
    ASSERT_TRUE(ended.mFound) << g.Text() + d.Text();
    EXPECT_TRUE(Goap::Planner::Find(d.mStart, {{Key::kExited, 1}}, d.mActions).mFound) << g.Text() + d.Text();
}

// Zulag 9's walker of 1412..1562 (any: stuck, 49-56 deaths at 1337,980): the Slig's own place is on the screen from 1500, the cell it is flown at from on the one before, and
// its beat crosses the edge: it sees that cell. A beat on one screen is that screen only.
TEST(BotDomain, ASligWalksOnEveryScreenItsBeatCrosses)
{
    NavInput in;
    in.mLines.push_back(Line(0, 984, 3000, 984, 0));
    NavGraph g;
    g.Build(in);
    Entity slig = MakeEntity(EntityKind::eSlig, 9010, 1524, 960, 1548, 984);
    slig.mBeatMin = 1412;
    slig.mBeatMax = 1562;
    EXPECT_TRUE(Domain::SligWalksOnScreenOf(g, slig, 1337, 980));
    EXPECT_TRUE(Domain::SligWalksOnScreenOf(g, slig, 1537, 980));
    EXPECT_FALSE(Domain::SligWalksOnScreenOf(g, slig, 1037, 980));
    slig.mBeatMin = 1512;
    EXPECT_FALSE(Domain::SligWalksOnScreenOf(g, slig, 1337, 980));
}

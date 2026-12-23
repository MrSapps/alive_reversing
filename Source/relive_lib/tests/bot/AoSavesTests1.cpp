#include "../BotTestsShared.hpp"
#include "../../Bot/Actions/ActionTask.hpp"
#include "../../Bot/Facts/Throws.hpp"

TEST(BotAoSaves, ALeadIsNoFallOffALiftsStop)
{
    // The Rupture Farms return's path 7: #3006 led down from the top, by the fall off the lift's stop of 694 to the portal's floor
    // of 814 under it: it stayed on the lift at 440,694, with no floor's end to be called down off. A lead's way has no fall off a
    // lift's stop (GoToTask::AoLeadFallOffLift); off a floor's end it may.
    NavInput in;
    in.mSaves = true;
    in.mLiftsStay = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 100, 400, 100, 0));
    in.mLines.push_back(Line(476, 220, 700, 220, 0));
    in.mLines.push_back(Line(300, 300, 400, 300, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 400, 100, 476, 124));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 400, 300, 476, 324));
    NavGraph g;
    g.Build(in);
    s32 offLift = 0;
    for (const NavEdge& e : g.Edges())
    {
        const bool fromStop = g.Nodes()[e.mFrom].mLiftStop >= 0 && g.Nodes()[e.mTo].mLiftStop < 0;
        if (e.mKind == EdgeKind::eFall && fromStop)
        {
            offLift++;
            EXPECT_TRUE(::Bot::GoToTask::AoLeadFallOffLift(g, e));
        }
        else
        {
            EXPECT_FALSE(::Bot::GoToTask::AoLeadFallOffLift(g, e)) << EdgeKindName(e.mKind);
        }
    }
    EXPECT_GE(offLift, 1) << g.Text();
}

TEST(BotAoSaves, AMudokonOnItsPortalsFloorRunsToItAlone)
{
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 346));
    EXPECT_FALSE(Domain::AoRunsToPortalAlone(4436, 346, 4436 + 640, 346));
    EXPECT_FALSE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 356));
    EXPECT_TRUE(Domain::AoRunsToPortalAlone(4436, 346, 4700, 355));
}

// AO save_all, Stock Yards' path 6: a Mudokon on a floor he can't get to, working on its portal's floor, runs to the portal by
// itself when it opens: chanted for from the cell of his own floor nearest to him
TEST(BotAoSaves, DISABLED_AMudokonHeCantGetToIsChantedForFromHisSideInAo)
{
    std::string seen;
    const auto chants = [&seen](bool isAe, s32 mudY, s32& spotX, s32& abeX)
    {
        seen.clear();
        NavInput in;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 240;
        in.mLines.push_back(Line(250, 200, 330, 200, 0));
        in.mLines.push_back(Line(520, 100, 615, 100, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 538, mudY - 20, 562, mudY));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 580, 80, 604, 100);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const s32 abe = g.NodeAt(262, 200, false);
        EXPECT_GE(abe, 0);
        abeX = abe >= 0 ? g.Nodes()[abe].mX : 0;
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        bool found = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0)
            {
                seen += "(action " + a.mName + ") ";
            }
            if (a.mName.find("Rescue Mudokon#1007") == 0 && a.mName.find(" by a chant from ") != std::string::npos)
            {
                found = true;
                spotX = g.Nodes()[d.mSteps[a.mTag].mEdge].mX;
                EXPECT_EQ(d.mRegions[d.mSteps[a.mTag].mEdge], d.mRegions[abe]);
                EXPECT_EQ(a.mPre[0].mKey, Key::kRegion);
            }
        }
        return found;
    };
    s32 spotX = 0;
    s32 abeX = 0;
    ASSERT_TRUE(chants(false, 100, spotX, abeX)) << seen;
    // The cell nearest to Abe, not to the portal
    EXPECT_EQ(spotX, abeX);
    // Not for one off its portal's floor
    EXPECT_FALSE(chants(false, 85, spotX, abeX));
    // AE as before: the cell nearest to the portal
    ASSERT_TRUE(chants(true, 100, spotX, abeX)) << seen;
    EXPECT_GT(spotX, abeX);
}

TEST(BotAoSaves, AMudokonThatDiesFourTimesWithHimElsewhereIsLost)
{
    EXPECT_FALSE(::Bot::Bot::AoMudDeathIsFate(3));
    EXPECT_TRUE(::Bot::Bot::AoMudDeathIsFate(4));
}

// AO save_all, RuptureFarms' path 15: a claw on the portal's screen zaps the chant: the rescue wants it blown up first
TEST(BotAoSaves, DISABLED_ARescueUnderALiveClawWantsTheClawGoneFirst)
{
    // 1: every Rescue action has the fact, 0: none has, -1: no rescue action at all
    const auto wantsClawGone = [](bool isAe, bool clawGone, bool otherScreen) -> int
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 240;
        in.mLines.push_back(Line(250, 200, 330, 200, 0));
        in.mLines.push_back(Line(520, 100, 615, 100, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 1007, 538, 80, 562, 100));
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 1011, 580, 80, 604, 100);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        Entity claw = MakeEntity(EntityKind::eSecurityOrb, 1020, otherScreen ? 700 : 300, 20, otherScreen ? 724 : 324, 44);
        claw.mGone = clawGone;
        world.mEntities.push_back(claw);
        const s32 abe = g.NodeAt(262, 200, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        const Goap::Fact blown{Key::Switch(World::HazardSwitch(1020)), 1};
        int with = 0;
        int without = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Rescue Mudokon#1007") == 0)
            {
                (std::find(a.mPre.begin(), a.mPre.end(), blown) != a.mPre.end() ? with : without)++;
            }
        }
        return with + without == 0 ? -1 : (without == 0 ? 1 : (with == 0 ? 0 : 2));
    };
    EXPECT_EQ(wantsClawGone(false, false, false), 1);
    EXPECT_EQ(wantsClawGone(false, true, false), 0);
    EXPECT_EQ(wantsClawGone(false, false, true), 0);
    EXPECT_EQ(wantsClawGone(true, false, false), 0);
}

TEST(BotAoSaves, DISABLED_ASligWhoseBeatLeavesTheClawsScreenIsNotLured)
{
    EXPECT_GE(CountLureActions(true, 3100, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(true, 2630, 3582, false, false), 0);
    EXPECT_GE(CountLureActions(false, 2630, 3582, false, false), 1);
}

TEST(BotAoSaves, NoLureFromALedgeAnotherSligWalks)
{
    EXPECT_GE(CountLureActions(true, 3100, 3582, false, false), 1);
    EXPECT_EQ(CountLureActions(true, 3100, 3582, true, false), 0);
    EXPECT_GE(CountLureActions(false, 3100, 3582, true, false), 1);
    EXPECT_GE(CountLureActions(true, 3100, 3582, true, true), 1);
}

TEST(BotAoSaves, APairIsNotTakenOverFromACellLevelWithTheOneThatShoots)
{
    const auto at400 = [](const std::vector<s32>& ys)
    {
        return std::count(ys.begin(), ys.end(), 400);
    };
    EXPECT_EQ(at400(TakeOverCellYs(true, false)), 0);
    EXPECT_GE(at400(TakeOverCellYs(false, false)), 1);
    EXPECT_GE(at400(TakeOverCellYs(true, true)), 1);
}

TEST(BotAoSaves, TheSecondOfAPairIsWalkedOnToShootTheSligsOfTheNextScreens)
{
    const Domain d = PairOnScreens(true, false, false);
    const Goap::Action* next = PairShootsOn(d, "1005");
    ASSERT_NE(next, nullptr);
    const auto gives = [](const Goap::Action& act, u32 id)
    {
        return std::find(act.mEffects.begin(), act.mEffects.end(), Goap::Fact{Key::Mud(id), 2}) != act.mEffects.end();
    };
    EXPECT_TRUE(gives(*next, 2000));
    EXPECT_TRUE(gives(*next, 2001));
    EXPECT_TRUE(gives(*next, 1005));
    EXPECT_FALSE(gives(*next, 4004));
    // (the one two screens on: the one on the way there is shot too)
    const Goap::Action* far = PairShootsOn(d, "4004");
    ASSERT_NE(far, nullptr);
    EXPECT_TRUE(gives(*far, 1005));
    EXPECT_TRUE(gives(*far, 4004));
    // (not past one on the way that fires at a Slig taken over, nor over a gap in the floor, nor without Mudokons to save)
    EXPECT_EQ(PairShootsOn(PairOnScreens(true, true, false), "4004"), nullptr);
    EXPECT_EQ(PairShootsOn(PairOnScreens(true, false, true), "1005"), nullptr);
    EXPECT_EQ(PairShootsOn(PairOnScreens(false, false, false), "1005"), nullptr);
}

TEST(BotAoSaves, DISABLED_NotOntoAChaseSpawnersFloorFromAnotherScreenWhileItsSwitchIsOn)
{
    s32 abe = -1;
    s32 lever = -1;
    s32 below = -1;
    s32 belowOn = -1;
    const Goap::Fact clear{Key::Switch(World::ChaseSpawnSwitch(3005)), 1};
    const auto waits = [&clear](const Domain& d)
    {
        for (const Goap::Action& act : d.mActions)
        {
            if (std::find(act.mPre.begin(), act.mPre.end(), clear) != act.mPre.end())
            {
                return true;
            }
        }
        return false;
    };
    {
        const Domain d = ChaseSpawnerScreens(true, false, &abe, &lever, &below, &belowOn);
        EXPECT_NE(d.mRegions[abe], d.mRegions[lever]);
        EXPECT_TRUE(waits(d));
        EXPECT_FALSE(d.mStart.Has(clear));
        // (the floor under it is no matter)
        EXPECT_EQ(d.mRegions[below], d.mRegions[belowOn]);
    }
    {
        // (its switch off: the way is free)
        const Domain d = ChaseSpawnerScreens(false, false, &abe, &lever, &below, &belowOn);
        EXPECT_TRUE(d.mStart.Has(clear));
        // (and no region apart: nothing in a plan turns it back, and a crossing given up early would keep it shut)
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
    {
        // (nor with the Shrykull's power in hand: they are zapped as they come)
        const Domain d = ChaseSpawnerScreens(true, true, &abe, &lever, &below, &belowOn);
        EXPECT_TRUE(d.mStart.Has(clear));
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
    {
        // (nor when the rescues for a Shrykull portal set it off: they come with the power, its birds still in the air)
        const Domain d = ChaseSpawnerScreens(true, false, &abe, &lever, &below, &belowOn, 3276, true);
        EXPECT_TRUE(d.mStart.Has(clear));
    }
    {
        // (one on the far side of the screen is in front of him as he comes in: that way is left be)
        const Domain d = ChaseSpawnerScreens(true, false, &abe, &lever, &below, &belowOn, 3650);
        EXPECT_EQ(d.mRegions[abe], d.mRegions[lever]);
    }
}

// AO save_all, RuptureFarms' path 15: what failed four times from one spot is not gone back to from another floor, nor
// under the name of the next cell, until something in the world changes
TEST(BotAoSaves, WhatFailsFourTimesFromOneSpotIsLeftUntilSomethingChanges)
{
    using B = ::Bot::Bot;
    EXPECT_EQ(Domain::FailKey("Rescue Mudokon#18001 via BirdPortal#18002 by a chant from 6709,1174"),
              Domain::FailKey("Rescue Mudokon#18001 via BirdPortal#18002 by a chant from 6684,1174"));
    EXPECT_EQ(Domain::FailKey("Use Lever#4000 sw3 on"), "Use Lever#4000 sw3 on");
    B::SpotFail f;
    B::NoteSpotFail(f, 6709, 1174, 7);
    B::NoteSpotFail(f, 6709, 1174, 7);
    B::NoteSpotFail(f, 6684, 1174, 7);
    EXPECT_FALSE(B::SpotBanned(f, 7));
    B::NoteSpotFail(f, 6684, 1174, 7);
    EXPECT_TRUE(B::SpotBanned(f, 7));
    EXPECT_FALSE(B::SpotBanned(f, 8));
    B::NoteSpotFail(f, 6684, 1174, 8);
    EXPECT_EQ(f.mCount, 1);
    B::SpotFail g;
    for (int i = 0; i < 4; i++)
    {
        B::NoteSpotFail(g, i * 500, 1174, 7);
    }
    EXPECT_FALSE(B::SpotBanned(g, 7));
}

TEST(BotAoSaves, ForgivingWhatFailedIsSpentAfterFourTimesAtOneSpotWithNothingChanged)
{
    using B = ::Bot::Bot;
    B::SpotFail f;
    for (s32 i = 0; i < B::kSpotFails; i++)
    {
        EXPECT_TRUE(B::ForgiveAgain(f, 6509, 314, 7));
    }
    EXPECT_FALSE(B::ForgiveAgain(f, 6509, 314, 7));
    EXPECT_FALSE(B::ForgiveAgain(f, 6484, 314, 7)); // (about the same spot)
    EXPECT_TRUE(B::ForgiveAgain(f, 6509, 314, 8));  // (a switch set, a thing gone: a new count)
    B::SpotFail g;
    for (s32 i = 0; i < 10; i++)
    {
        EXPECT_TRUE(B::ForgiveAgain(g, i * 500, 314, 7)); // (from somewhere else each time)
    }
}

TEST(BotAoSaves, AMudokonOnATrapDoorHasNoCellOfItsOwnLineBesideIt)
{
    NavGraph g;
    g.Build(TrapDoorFloor());
    const s32 on = g.NodeAt(7658, 313, false);
    const s32 beside = g.NodeAt(7633, 313, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(beside, 0);
    EXPECT_GE(g.Nodes()[on].mTrapDoor, 0);
    EXPECT_NE(g.Nodes()[on].mLine, g.Nodes()[beside].mLine);
}

TEST(BotAoSaves, AMudokonOnATrapDoorIsToldFromTheFloorBesideIt)
{
    NavGraph g;
    g.Build(TrapDoorFloor());
    const s32 on = g.NodeAt(7658, 313, false);
    const s32 beside = g.NodeAt(7633, 313, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(beside, 0);
    const s32 withAlt = GoToTask::TalkCamera(g, on, 1, 5, 0, g.Nodes()[beside].mLine);
    const s32 without = GoToTask::TalkCamera(g, on, 1, 5, 0, -1);
    EXPECT_GE(withAlt, 0);
    EXPECT_NE(withAlt, without);
}

TEST(BotAoSaves, DISABLED_NoTrapDoorIsOpenedUnderAMudokonNotYetSaved)
{
    int sets = 0;
    EXPECT_EQ(SwitchActionsWithoutTheMudokonSaved(true, 7646, &sets), 0);
    EXPECT_GT(sets, 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(true, 7700, &sets), 0);
    EXPECT_GT(SwitchActionsWithoutTheMudokonSaved(false, 7646, &sets), 0);
}

TEST(BotAoSaves, DISABLED_ARescueByASligOfItsWayWantsItDeadFirst)
{
    const SligOfItsWay gone = RescueBySligOfItsWay(true, true, true, 0);
    EXPECT_EQ(gone.dead, 0);
    ASSERT_GE(gone.plain, 1);
    const SligOfItsWay with = RescueBySligOfItsWay(true, true, false, 0);
    EXPECT_TRUE(with.takeOver);
    EXPECT_GE(with.dead, 1);
    EXPECT_TRUE(with.deadHasFact);
    EXPECT_GE(with.plain, 1);
    EXPECT_EQ(with.plainCost, gone.plainCost + Domain::kPlainRescueSurcharge);
    // not a Slig of another screen
    EXPECT_EQ(RescueBySligOfItsWay(true, true, false, 1024).dead, 0);
    EXPECT_EQ(RescueBySligOfItsWay(false, true, false, 0).dead, 0);
}

TEST(BotAoSaves, ARescueByASligNothingKillsStaysAsItWas)
{
    const SligOfItsWay without = RescueBySligOfItsWay(true, false, false, 0);
    const SligOfItsWay gone = RescueBySligOfItsWay(true, false, true, 0);
    EXPECT_FALSE(without.takeOver);
    EXPECT_EQ(without.dead, 0);
    EXPECT_EQ(without.plainCost, gone.plainCost);
}

TEST(BotAoSaves, DISABLED_AnArmedChaserOnARescuesWayIsShotFirstByTheSligThatPullsTheLever)
{
    const ArmedChaserResult on = ArmedChaserRescue({});
    EXPECT_TRUE(on.pullKills) << on.names;
    EXPECT_TRUE(on.rescueWants);
    // (off, set by the zone the Slig is taken over from: the same)
    ArmedChaserCase zone;
    zone.switchOn = false;
    zone.zone = true;
    const ArmedChaserResult z = ArmedChaserRescue(zone);
    EXPECT_TRUE(z.pullKills);
    EXPECT_TRUE(z.rescueWants);
    // (off, and nothing sets it: it never comes out)
    ArmedChaserCase off;
    off.switchOn = false;
    const ArmedChaserResult o = ArmedChaserRescue(off);
    EXPECT_FALSE(o.pullKills);
    EXPECT_FALSE(o.rescueWants);
    // (not one that comes out asleep or on patrol, and not AE)
    ArmedChaserCase still;
    still.chase = false;
    EXPECT_FALSE(ArmedChaserRescue(still).pullKills);
    EXPECT_FALSE(ArmedChaserRescue(still).rescueWants);
    ArmedChaserCase ae;
    ae.isAe = true;
    EXPECT_FALSE(ArmedChaserRescue(ae).pullKills);
}

TEST(BotAoSaves, AChantFromTheFloorASpawnersSligThatIsOutDropsOntoWantsItDeadFirst)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, true, false);
    NavGraph g;
    g.Build(w.in);
    const s32 floor = g.NodeAt(6637, 1174, false);
    const s32 ledge = g.NodeAt(6537, 791, false);
    ASSERT_GE(floor, 0);
    ASSERT_GE(ledge, 0);
    EXPECT_EQ(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[floor]), std::vector<u32>{18010u});
    // (not the ledge over it, on another screen)
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[ledge]).empty());
    // (nor with it seen about: that is the Slig itself, told as such; nor asleep; nor with its switch off)
    World seen = w.world;
    seen.mEntities[1].mLive = true;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, seen, g.Nodes()[floor]).empty());
    World asleep = w.world;
    asleep.mEntities[1].mState = 1;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, asleep, g.Nodes()[floor]).empty());
    World off = w.world;
    off.mSwitches[60] = 0;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, off, g.Nodes()[floor]).empty());
}

// AO: a chant from a cell in the zone that lets a spawner's Slig out onto that floor, its switch still off: that Slig dead
// first too (standing there lets it out). The Rupture Farms return's path 15, the zone of 60 under the four spawners by #18022:
// "Four other Sligs fall from the sky and kill you"; planned first from the way in, he died there over a hundred times.
TEST(BotAoSaves, AChantFromTheZoneThatLetsASpawnersSligOutOntoItsFloorWantsItDeadFirst)
{
    SpawnedSligWorld w;
    MakeSpawnedSligWorld(w, false, false);
    NavFeature zone = Feature(FeatureKind::eSwitchZone, 6600, 1129, 6700, 1181);
    zone.mSwitch = 60;
    w.in.mFeatures.push_back(zone);
    NavGraph g;
    g.Build(w.in);
    const s32 in = g.NodeAt(6637, 1174, false);
    const s32 out = g.NodeAt(6537, 1174, false);
    ASSERT_GE(in, 0);
    ASSERT_GE(out, 0);
    EXPECT_EQ(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[in]), std::vector<u32>{18010u});
    // (out of the zone: as before, nothing while it is not out)
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, w.world, g.Nodes()[out]).empty());
    // (its Slig dead: nothing)
    World dead = w.world;
    dead.mEntities[1].mGone = true;
    EXPECT_TRUE(Domain::SpawnedSligsLevel(g, dead, g.Nodes()[in]).empty());
}

TEST(BotAoSaves, ARescueOnTheFloorOfASpawnersSligThatIsOutWantsItDeadFirst)
{
    const auto wants = [](bool switchOn)
    {
        SpawnedSligWorld w;
        MakeSpawnedSligWorld(w, switchOn, false);
        w.world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 18022, 6688, 1150, 6712, 1174));
        w.world.mTlvs.push_back(&w.none);
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 18021, 6438, 1150, 6462, 1174);
        portal.mRescuePortal = true;
        w.world.mEntities.push_back(portal);
        w.world.mTlvs.push_back(&w.none);
        w.world.mRocks = 1;
        NavGraph g;
        g.Build(w.in);
        const s32 abe = g.NodeAt(6537, 791, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, w.world, abe, nullptr, false, true);
        const Goap::Fact dead{Key::Mud(18010), 2};
        bool want = false;
        std::string names;
        for (const Goap::Action& a : d.mActions)
        {
            names += a.mName + "\n";
            want = want || (a.mName.rfind("Rescue Mudokon#18022", 0) == 0 && std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end());
        }
        return std::make_pair(want, names);
    };
    const auto on = wants(true);
    EXPECT_TRUE(on.first) << on.second;
    EXPECT_FALSE(wants(false).first);
}

TEST(BotAoSaves, DISABLED_ASligThatChasesIsLuredUnderWhatALeverDrops)
{
    const Domain d = BuildLureDomain(LureOptions());
    ASSERT_EQ(CountLuresUnder(d), 1);
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Lure Slig#7000 under Dropper#6000", 0) == 0)
        {
            const DomainStep& step = d.mSteps[a.mTag];
            EXPECT_EQ(step.mKind, StepKind::eLureSlig);
            EXPECT_EQ(step.mLever2, 6002u);
            EXPECT_NE(std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Mud(7000), 2}), a.mEffects.end());
            ASSERT_GE(step.mTarget, 1u);
        }
    }
    LureOptions o;
    o.chase = 0;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.wait = 0;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.state = 1;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.zone = false;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.leverX = 7797;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.dropGone = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.switchOn = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.isAe = true;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
    o = LureOptions();
    o.saves = false;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
}

TEST(BotAoSaves, ASligWhoseBeatGoesUnderTheThingIsNotLuredThere)
{
    LureOptions o;
    o.beatMin = 7700;
    EXPECT_EQ(CountLuresUnder(BuildLureDomain(o)), 0);
}

TEST(BotAoSaves, ALuredSligIsDeadBeforeTheRescuesItsWayGoesBy)
{
    LureOptions o;
    o.rescue = true;
    const Domain d = BuildLureDomain(o);
    int dead = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Rescue Mudokon#7017", 0) == 0 && a.mName.find(" dead first") != std::string::npos)
        {
            dead++;
            EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}), a.mPre.end());
        }
    }
    EXPECT_GE(dead, 1);
}

TEST(BotAoSaves, DISABLED_ALeverAndItsSelfClosingTrapDoorAreOneStepInAo)
{
    int joined = 0;
    int plain = 0;
    CountTimedDoor(true, &joined, &plain);
    EXPECT_GE(joined, 1);
    EXPECT_GE(plain, 1);
    CountTimedDoor(true, &joined, &plain);
    EXPECT_GE(joined, 1);
    EXPECT_EQ(plain, 0);
    CountTimedDoor(false, &joined, &plain);
    EXPECT_EQ(joined, 0);
}

TEST(BotAoSaves, DISABLED_AZonesChaserOverALeversTrapDoorIsTakenOverAndBurstBeforeTheLever)
{
    const ChaserDoorResult r = ChaserOverTrapDoor(false);
    ASSERT_TRUE(r.through) << r.names;
    EXPECT_TRUE(r.throughWantsDead) << r.names;
    ASSERT_NE(r.burst, nullptr) << r.names;
    EXPECT_EQ(r.burstKind, StepKind::eZone);
    EXPECT_EQ(r.burstEntity, 3005u);
    EXPECT_TRUE(r.chantOnLedge);
    // (past the zone, on the spawner's side, only with it dead: walked past alive, it was let out onto him and he went on west)
    EXPECT_TRUE(r.ledgeApart);
    EXPECT_NE(std::find(r.burst->mEffects.begin(), r.burst->mEffects.end(), Goap::Fact{Key::Switch(World::ChaseZoneSwitch(3005)), 1}), r.burst->mEffects.end());
    EXPECT_NE(std::find(r.burst->mEffects.begin(), r.burst->mEffects.end(), Goap::Fact{Key::Switch(World::ChaseSpawnSwitch(3005)), 1}), r.burst->mEffects.end());
    EXPECT_NE(std::find(r.burst->mPre.begin(), r.burst->mPre.end(), Goap::Fact{Key::Switch(172), 0}), r.burst->mPre.end());
    // (its switch on already: the zone lets nothing out, as before)
    const ChaserDoorResult on = ChaserOverTrapDoor(true);
    EXPECT_FALSE(on.throughWantsDead);
    EXPECT_FALSE(on.ledgeApart);
    EXPECT_EQ(on.burst, nullptr);
}

// AO save_all, the Board Room's path 6: the zone of switch 66 under the chase spawners of 1196 and 1245 on 234, with nothing that
// takes their Slig over as it comes. The zone's guard is the other half of that take-over; with none, it shut the floor past
// the zone for good, the only way to the end with it, and he went back and forth between paths 6 and 11 till he was stuck.
TEST(BotAoSaves, AChaseZonesGuardWithNothingThatDealsWithItsSligIsLeftOpen)
{
    // (no ledge for it to come out onto and be taken over from: nothing deals with it)
    const ChaserDoorResult none = ChaserOverTrapDoor(false, false);
    EXPECT_EQ(none.burst, nullptr) << none.names;
    EXPECT_TRUE(none.guardOpen);
    // (with the take-over there, the guard waits for it)
    const ChaserDoorResult with = ChaserOverTrapDoor(false);
    ASSERT_NE(with.burst, nullptr) << with.names;
    EXPECT_FALSE(with.guardOpen);
}

TEST(BotAoSaves, DISABLED_ALeverByTheGapBetweenTwoCamerasIsPulledFromItsOtherSide)
{
    NavGraph g;
    g.Build(AoZulag3Door1(false, true));
    const World world = AoZulag3Door1World();
    const s32 gap = g.NodeAt(1264, 316, false);
    ASSERT_GE(gap, 0);
    EXPECT_TRUE(Domain::AoGapCell(g, gap));
    EXPECT_FALSE(Domain::AoGapCell(g, g.NodeAt(1289, 316, false)));
    bool left = false;
    EXPECT_EQ(Domain::UseNode(g, world.mEntities[0], &left), g.NodeAt(1314, 316, false));
    EXPECT_TRUE(left);
    // (AE has no gaps)
    NavInput ae = AoZulag3Door1(false, true);
    NavGraph h;
    h.Build(ae);
    EXPECT_FALSE(Domain::AoGapCell(h, h.NodeAt(1264, 316, false)));
}

TEST(BotAoSaves, SligsATrapDoorDropsAliveOntoTheLeversFloorAreForATakenOverSligToShootNotDropsOfHis)
{
    for (const bool deep : {false, true})
    {
        NavGraph g;
        g.Build(AoZulag3Door1(deep, true));
        const World world = AoZulag3Door1World(deep);
        EXPECT_EQ(Domain::AoTrapDropDepth(g, 0) <= 180, !deep);
        s32 door = -1;
        const std::vector<u32> alive = Domain::AoLeverDropsAlive(g, world, world.mEntities[0], g.NodeAt(1314, deep ? 716 : 316, false), &door);
        EXPECT_EQ(alive, deep ? std::vector<u32>{} : (std::vector<u32>{2006, 2015}));
        EXPECT_EQ(door, deep ? -1 : 0);
        const Domain d = Domain::Build(g, world, g.NodeAt(1314, deep ? 716 : 316, false), nullptr, false, true);
        int drops = 0;
        for (const Goap::Action& a : d.mActions)
        {
            drops += a.mName.rfind("Drop Slig#", 0) == 0 ? 1 : 0;
        }
        EXPECT_EQ(drops > 0, deep);
    }
}

// AO save_all: the lever of a self-closing trap door is pressed for a Slig walking onto it so that the door opens with the Slig
// over it: the lever's noise as it is pulled stops a walking Slig where it is (AO Lever::VUpdate, Slig::Brain_Walking), so
// one pulled for too far off stops short and turns back. RuptureFarms return's path 12: pressed for #2012 at 1452 walking
// right, four cells off the door of 1552..1576, it stopped at 1514 each time, 22 pulls, and #1003 was given up.
TEST(BotAoSaves, ATrapDoorLeverIsPulledForASligSoItOpensWithTheSligOverIt)
{
    using ::Bot::ClearSligTask;
    const s32 lead = ClearSligTask::SligWalkPixels(18);
    EXPECT_EQ(lead, 49);
    // (four cells off, walking onto it: the door opens with it at 1501, short of it)
    EXPECT_FALSE(ClearSligTask::DropPullNow(1452, false, 1552, 1576, lead));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1480, false, 1552, 1576, lead));
    // (two cells off: it is at the door's edge or on it as it opens)
    EXPECT_TRUE(ClearSligTask::DropPullNow(1505, false, 1552, 1576, lead));
    EXPECT_TRUE(ClearSligTask::DropPullNow(1520, false, 1552, 1576, lead));
    // (on the door already, walking on: off it by the time it opens)
    EXPECT_FALSE(ClearSligTask::DropPullNow(1560, false, 1552, 1576, lead));
    // (the same from the right)
    EXPECT_TRUE(ClearSligTask::DropPullNow(1614, true, 1552, 1576, lead));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1676, true, 1552, 1576, lead));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1560, true, 1552, 1576, lead));
    // (walking away: never)
    EXPECT_FALSE(ClearSligTask::DropPullNow(1505, true, 1552, 1576, lead));
    // (one that stands: on the door only)
    EXPECT_TRUE(ClearSligTask::DropPullNow(1564, false, 1552, 1576, 0));
    EXPECT_FALSE(ClearSligTask::DropPullNow(1520, false, 1552, 1576, 0));
}

// AO save_all: a lever whose self-closing trap door drops Sligs alive onto the floor it is pulled from is not pulled by him with them
// still about: they land and shoot (RuptureFarms return's path 12 from a save with no Slig to take over)
TEST(BotAoSaves, ALeverThatDropsSligsAliveOntoHisFloorIsPulledByHimOnlyWithThemDead)
{
    NavGraph g;
    g.Build(AoZulag3Door1(false, true));
    const World world = AoZulag3Door1World();
    const Domain d = Domain::Build(g, world, g.NodeAt(1314, 316, false), nullptr, false, true);
    s32 uses = 0;
    for (const Goap::Action& a : d.mActions)
    {
        if (a.mName.rfind("Use Lever#2003", 0) != 0)
        {
            continue;
        }
        uses++;
        EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2006), 2}), a.mPre.end()) << a.mName;
        EXPECT_NE(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2015), 2}), a.mPre.end()) << a.mName;
    }
    EXPECT_GT(uses, 0);
    // (deep under the door, they die in the fall: pulled at once)
    NavGraph h;
    h.Build(AoZulag3Door1(true, true));
    const World deep = AoZulag3Door1World(true);
    const Domain e = Domain::Build(h, deep, h.NodeAt(1314, 716, false), nullptr, false, true);
    for (const Goap::Action& a : e.mActions)
    {
        if (a.mName.rfind("Use Lever#2003", 0) == 0)
        {
            EXPECT_EQ(std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(2006), 2}), a.mPre.end()) << a.mName;
        }
    }
}

TEST(BotAoSaves, AMudokonIsLedRoundASelfClosingTrapDoorWhereItHasAnotherWay)
{
    for (const bool ledgeEnd : {true, false})
    {
        NavGraph g;
        g.Build(AoZulag3Door1(false, ledgeEnd));
        World world;
        Entity mud = MakeEntity(EntityKind::eMudokon, 1003, 555, 192, 579, 216);
        world.mEntities.push_back(mud);
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 3001, 2628, 295, 2652, 319);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        const Domain d = Domain::Build(g, world, g.NodeAt(590, 215, false), nullptr, false, true);
        bool rescue = false;
        bool needsOpen = false;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.rfind("Rescue Mudokon#1003", 0) == 0)
            {
                rescue = true;
                needsOpen = needsOpen || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(123), 1}) != a.mPre.end();
            }
        }
        EXPECT_TRUE(rescue);
        // (with the ledge's end there to come down off, not through the door, which can't be held open for it)
        if (ledgeEnd)
        {
            EXPECT_FALSE(needsOpen);
        }
        bool timed = false;
        for (const NavEdge& e : g.Edges())
        {
            timed = timed || Domain::AoTimedTrapFall(g, e);
        }
        EXPECT_TRUE(timed);
    }
}

// (and where the door is its only way down to the portal: led onto the shut door, told to wait, and the lever pulled under
// it: "lead him to that same trap door. Tell him to wait then go right and drop down and flip the lever to drop him down")
TEST(BotAoSaves, AMudokonIsLedOntoASelfClosingTrapDoorAndDroppedWhereThatIsItsOnlyWay)
{
    // (no floor under the Mudokon's ledge, nothing past the door's ledge, and the portal on the floor under the door)
    NavInput in;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(476, 215, 812, 215, 0));
    in.mLines.push_back(Line(1023, 316, 1885, 316, 0));
    in.mLines.push_back(Line(1025, 214, 1551, 214, 0));
    in.mLines.push_back(Line(1577, 214, 1880, 214, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 1552, 214, 1576, 238);
    trap.mSwitch = 123;
    trap.mStartClosed = true;
    trap.mB = 20;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    World world = AoZulag3Door1World();
    world.mEntities.resize(1);
    Entity mud = MakeEntity(EntityKind::eMudokon, 1003, 555, 192, 579, 216);
    world.mEntities.push_back(mud);
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 3001, 1602, 296, 1626, 320);
    portal.mRescuePortal = true;
    world.mEntities.push_back(portal);
    const Domain d = Domain::Build(g, world, g.NodeAt(590, 215, false), nullptr, false, true);
    bool lead = false;
    bool drop = false;
    std::string names;
    for (const Goap::Action& a : d.mActions)
    {
        names += a.mName + "\n";
        // (a cell past the door: it stops following on it, the cell behind him)
        lead = lead || a.mName == "Lead the Mudokons #1003 onto the trap doors of switch 123 at 1589,214 and leave them there";
        if (a.mName == "Drop the Mudokons #1003 through the trap doors of switch 123 with Lever#2003")
        {
            drop = true;
            // (the door shuts again by itself)
            for (const Goap::Fact& f : a.mEffects)
            {
                EXPECT_FALSE(f.mKey == Key::Switch(123));
            }
        }
    }
    EXPECT_TRUE(lead) << names;
    EXPECT_TRUE(drop);
    // (and the lead onto the door, a step on its own way, doesn't keep it "as it is" for something else)
    EXPECT_FALSE(Domain::WantedAsItIs(d.mStart, {Key::Mud(1003), 1}, d.mActions, false, nullptr, false));
    // (and left waiting there: saved from under the door, dropped through it first, with him at the floor under it)
    world.mEntities[1].mLive = true;
    world.mEntities[1].mLiveX = 1564;
    world.mEntities[1].mLiveY = 214;
    const Domain on = Domain::Build(g, world, g.NodeAt(1589, 214, false), nullptr, false, true);
    bool dropped = false;
    for (const Goap::Action& a : on.mActions)
    {
        if (a.mName.rfind("Rescue Mudokon#1003", 0) == 0 && a.mName.find(", dropped through its trap door first") != std::string::npos)
        {
            dropped = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Switch(123), 1}) != a.mPre.end();
        }
    }
    EXPECT_TRUE(dropped);
    // (and the lever that drops it is pulled with it not saved yet: the door drops it onto a floor it lands on alive)
    bool pull = false;
    for (const Goap::Action& a : on.mActions)
    {
        if (a.mName.rfind("Use Lever#2003", 0) == 0)
        {
            pull = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(1003), 1}) == a.mPre.end();
        }
    }
    EXPECT_TRUE(pull);
    // (and falling through it: saved from where it lands)
    world.mEntities[1].mLiveY = 260;
    const Domain falling = Domain::Build(g, world, g.NodeAt(1314, 316, false), nullptr, false, true);
    bool rescue = false;
    for (const Goap::Action& a : falling.mActions)
    {
        rescue = rescue || a.mName.rfind("Rescue Mudokon#1003", 0) == 0;
    }
    EXPECT_TRUE(rescue);
}

// (AO: a Slig under a claw is shot when the claw's alarm lets nothing out: the Rupture Farms return's path 12, the claw of
// 1346,150 over the floor the trap door of 123 drops Sligs onto, its alarm of switch 0)
TEST(BotAoSaves, ASligUnderAClawIsShotWhenItsAlarmLetsNothingOut)
{
    World world;
    Entity claw = MakeEntity(EntityKind::eSecurityOrb, 2001, 1333, 119, 1366, 148);
    world.mEntities.push_back(claw);
    // (an orb read without its alarm's switch: kept clear of, as before)
    EXPECT_TRUE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    world.mEntities[0].mInputs[1] = 1;
    EXPECT_FALSE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    world.mEntities[0].mInputs[0] = 55;
    EXPECT_FALSE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    Entity spawner = MakeEntity(EntityKind::eSlig, 2002, 1500, 190, 1524, 214);
    spawner.mSwitch = 55;
    world.mEntities.push_back(spawner);
    EXPECT_TRUE(::Bot::ClearSligTask::AlarmLetsOut(world, world.mEntities[0]));
    // (and the Slig on its floor under it a target, or not)
    ::Bot::SligAt me;
    me.mX = 1314;
    me.mY = 315;
    ::Bot::SligAt other;
    other.mX = 1564;
    other.mY = 315;
    world.mSligs = {me, other};
    world.mSligs[0].mPossessed = true;
    s32 x = 0;
    const GameType was = GetGameType();
    SetGameType(GameType::eAo);
    EXPECT_FALSE(::Bot::ClearSligTask::Target(world, world.mSligs[0], nullptr, x));
    world.mEntities.pop_back();
    EXPECT_TRUE(::Bot::ClearSligTask::Target(world, world.mSligs[0], nullptr, x));
    EXPECT_EQ(x, 1564);
    SetGameType(was);
}

// The Scrabanian Temple's path 1, Secret Area A: the floor of 319 across cameras 7 and 8, the Slog kennels of switches 52 and 51
// at 634 and 291 either side of their zones of 428..625, Slig#7000 on the floor at 1500 and UXB#7005 between it and them at 1340:
// the walk into the zone between the kennels, and the UXB on its way to be turned off (the Domain plans the walk only once it is)
TEST(BotAoSaves, ASligIsWalkedIntoTheZoneBetweenTwoKennelsPastAUxbTurnedOffFirst)
{
    NavInput in;
    in.mSaves = true;
    in.mSligsPullLevers = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(86, 319, 753, 319, 0));
    in.mLines.push_back(Line(1126, 319, 1793, 319, 0));
    NavFeature uxb = Feature(FeatureKind::eHazard, 1328, 295, 1352, 319);
    uxb.mSwitch = 8005;
    in.mFeatures.push_back(uxb);
    for (const s32 sw : {52, 51})
    {
        NavFeature zone = Feature(FeatureKind::eSwitchZone, 428, 295, 625, 319);
        zone.mSwitch = sw;
        in.mFeatures.push_back(zone);
    }
    NavGraph g;
    g.Build(in);
    World world;
    world.mSlogSpawners.push_back(std::array<s32, 4>{634, 319, 52, 10});
    world.mSlogSpawners.push_back(std::array<s32, 4>{291, 319, 51, 10});
    const s32 from = g.NodeAt(1514, 319, false);
    ASSERT_GE(from, 0);
    std::vector<s32> clears;
    std::vector<std::size_t> kennels;
    const s32 into = Domain::AoKennelZoneWalk(g, world, from, in.mFeatures[1], &clears, &kennels);
    ASSERT_GE(into, 0);
    EXPECT_GE(g.Nodes()[into].mX, 428);
    EXPECT_LE(g.Nodes()[into].mX, 625);
    // (no spawn points in the world: the middle of the zone, as before)
    EXPECT_LE(std::abs(g.Nodes()[into].mX - 462), 25);
    EXPECT_EQ(clears, std::vector<s32>{8005});
    EXPECT_EQ(kennels, (std::vector<std::size_t>{0, 1}));
    clears.clear();
    kennels.clear();
    // (a zone with no kennel of more than one Slog: none)
    world.mSlogSpawners[0][3] = 1;
    world.mSlogSpawners[1][3] = 1;
    EXPECT_LT(Domain::AoKennelZoneWalk(g, world, from, in.mFeatures[1], &clears, &kennels), 0);
}

// The same two kennels with their spawn points known (279 and 622, one facing each way): the Slig is walked to the mouth of the right one (615, 7 px in
// front of 622), facing the left; a zone that ends at 590 has no such cell and keeps the middle one, "not certain".
TEST(BotAoSaves, BetweenTwoKennelsTheSligStandsAtAKennelsMouth)
{
    const auto walk = [](s32 zoneEnd, bool* certain)
    {
        NavInput in;
        in.mSaves = true;
        in.mSligsPullLevers = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(90, 319, 753, 319, 0));
        in.mLines.push_back(Line(1126, 319, 1793, 319, 0));
        for (const s32 sw : {52, 51})
        {
            NavFeature zone = Feature(FeatureKind::eSwitchZone, 428, 295, zoneEnd, 319);
            zone.mSwitch = sw;
            in.mFeatures.push_back(zone);
        }
        NavGraph g;
        g.Build(in);
        World world;
        world.mSlogSpawners.push_back(std::array<s32, 4>{634, 319, 52, 10});
        world.mSlogSpawners.push_back(std::array<s32, 4>{291, 319, 51, 10});
        world.mSlogSpawnAt.push_back({622, 1, 0});
        world.mSlogSpawnAt.push_back({279, 0, 0});
        const s32 from = g.NodeAt(1514, 319, false);
        std::vector<s32> clears;
        std::vector<std::size_t> kennels;
        const s32 into = Domain::AoKennelZoneWalk(g, world, from, in.mFeatures[0], &clears, &kennels, certain);
        return into < 0 ? -1 : g.Nodes()[static_cast<std::size_t>(into)].mX;
    };
    bool certain = false;
    const s32 x = walk(625, &certain);
    EXPECT_GE(x, 600);
    EXPECT_LE(x, 625);
    EXPECT_TRUE(certain);
    certain = true;
    const s32 shortZone = walk(590, &certain);
    EXPECT_GE(shortZone, 428);
    EXPECT_LE(shortZone, 590);
    EXPECT_FALSE(certain);
}

TEST(BotAoSaves, WaitingForADrillLeadingOneTheFollowerIsGreetedBeforeItStands150Frames)
{
    s32 hellos = 0;
    const s32 first = FirstHelloWaitingForADrill(true, &hellos);
    EXPECT_GE(first, 90);
    EXPECT_LT(first, 150);
    EXPECT_GE(hellos, 4);
    // No one following: nothing said
    EXPECT_LT(FirstHelloWaitingForADrill(false, &hellos), 0);
    EXPECT_EQ(hellos, 0);
}

TEST(BotAoSaves, LeadingOneUnderAMeatSawOneCellWideIsAtARunWhileItRests)
{
    // (the Rupture Farms return's path 18: the saw of 6667..6693 rests 3 to 25 frames between strokes, and a walk with #7012
    // a cell behind him never fitted. "Run through the grinder when it's at the top")
    ::Bot::Bot bot;
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(0, 100, 800, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 402, 41, 426, 130));
    BotTestAccess::Set(bot, in, true, 437, 100);
    World& world = BotTestAccess::TheWorld(bot);
    SweepAt saw;
    saw.mId = 9;
    saw.mVertical = true;
    saw.mSign = -1;
    saw.mTravel = 65 * 256;
    saw.mOffset = 65 * 256;
    saw.mSpeed = 8 * 256;
    saw.mPhase = 0;
    saw.mPause = 40;
    saw.mRest = 3;
    saw.mWillStart = true;
    saw.mX1 = 396;
    saw.mX2 = 422;
    saw.mY1 = 11;
    saw.mY2 = 35;
    saw.mByMiddle = true;
    world.mSweeps.push_back(saw);
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 9, 402, 41, 426, 130));
    Entity mud = MakeEntity(EntityKind::eMudokon, 7012, 452, 50, 472, 100);
    mud.mLive = true;
    mud.mLiveX = 462;
    mud.mLiveY = 100;
    mud.mFollowing = true;
    world.mEntities.push_back(mud);
    const NavGraph& nav = bot.Nav();
    const s32 to = NodeNear(nav, 237, 100);
    GoToTask task("to the portal", [to](s32 n)
                  { return n == to; });
    task.SetLeading(true);
    const TaskStep step = task.Next(bot, "");
    ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
    ASSERT_EQ(step.mPrim.mKind, Prim::Kind::eMoveTo) << step.mPrim.Text();
    EXPECT_EQ(step.mPrim.mGait, Gait::eRun) << step.mPrim.Text();
    EXPECT_LT(step.mPrim.mX, 380);
}

TEST(BotAoSaves, AHelloIsNotSaidFromUnderAMeatSawAtWork)
{
    // Two cells off it, under the saw: he moves off to talk
    const TaskStep under = AoHelloUnderASaw(true, 412);
    ASSERT_EQ(under.mKind, TaskStep::Kind::ePrim);
    EXPECT_NE(under.mPrim.mKind, Prim::Kind::ePress) << under.mPrim.Text();
    // Two cells off it on the other side, clear of the saw: hello from there
    const TaskStep clear = AoHelloUnderASaw(true, 312);
    ASSERT_EQ(clear.mKind, TaskStep::Kind::ePrim);
    bool talks = clear.mPrim.mKind == Prim::Kind::ePress || clear.mPrim.mKind == Prim::Kind::eFace;
    EXPECT_TRUE(talks) << clear.mPrim.Text();
}

TEST(BotAoSaves, ANoLeverAndHopOverATrapDoorThatIsAFloorWhileShut)
{
    // A ledge in two parts with a trap door between them (switch 27, shut again after a while), a lever on the near part, a floor
    // under the whole of it: the far part's end is a way down with no lever, the door as it stands being a floor
    std::string report;
    const auto hasAtOnce = [&report](bool wayRound, bool saves)
    {
        NavInput in;
        in.mSaves = saves;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 100, 360, 100, 0));
        in.mLines.push_back(Line(420, 100, 520, 100, 0));
        in.mLines.push_back(wayRound ? Line(240, 200, 615, 200, 0) : Line(360, 200, 420, 200, 0));
        NavFeature trap = Feature(FeatureKind::eTrapDoor, 360, 100, 420, 120);
        trap.mSwitch = 27;
        trap.mB = 50;
        trap.mStartClosed = true;
        in.mFeatures.push_back(trap);
        NavGraph g;
        g.Build(in);
        World world;
        Entity lever = MakeEntity(EntityKind::eLever, 7002, 250, 80, 324, 104);
        lever.mSwitch = 27;
        lever.mOp = 2;
        world.mEntities.push_back(lever);
        const Domain d = Domain::Build(g, world, NodeNear(g, 262, 100), nullptr, false, saves);
        bool atOnce = false;
        for (const Goap::Action& a : d.mActions)
        {
            atOnce = atOnce || a.mName.find("and at once") != std::string::npos;
        }
        report = g.Text() + d.Text();
        return atOnce;
    };
    // Where the way down by the far part's end needs no lever: no hurried lever and drop
    EXPECT_FALSE(hasAtOnce(true, true));
    // The trap door over the only way down: it is there
    EXPECT_TRUE(hasAtOnce(false, true)) << report;
}

TEST(BotAoSaves, AWayHeIsTurnedBackOnSixTimesBetweenTwoCellsFailsInsteadOfFourHundredSteps)
{
    GoToTask task("to nowhere", [](s32)
                  { return false; });
    // A, B, A, B ...: the sixth return is the eighth cell
    s32 first = -1;
    for (s32 i = 0; i < 20 && first < 0; i++)
    {
        if (task.TurnedBack(i % 2 == 0 ? 5 : 9))
        {
            first = i;
        }
    }
    EXPECT_EQ(first, 7);
    EXPECT_EQ(task.TurnPrev(), 5);
    EXPECT_EQ(task.TurnCell(), 9);
    // A third cell in between: not a turning back
    GoToTask other("to nowhere", [](s32)
                   { return false; });
    for (s32 i = 0; i < 40; i++)
    {
        const s32 cell = i % 3 == 0 ? 5 : (i % 3 == 1 ? 9 : 12);
        EXPECT_FALSE(other.TurnedBack(cell));
    }
    // Standing at the same cell, nothing
    GoToTask still("to nowhere", [](s32)
                   { return false; });
    for (s32 i = 0; i < 40; i++)
    {
        EXPECT_FALSE(still.TurnedBack(5));
    }
}

TEST(BotAoSaves, DISABLED_ATurnedBackWalkGivesUpInAoSavingThemOnly)
{
    const s32 ao = StepsToTurnBackFailure(true);
    EXPECT_GE(ao, 0);
    EXPECT_LE(ao, 40);
    EXPECT_EQ(StepsToTurnBackFailure(false), -1);
}

TEST(BotAoSaves, AOneWayStepThatLedToNoPlanIsBannedAfterTheRewindToThePathsStart)
{
    EXPECT_TRUE(OneWayBanned(true, StuckWhy::eNoPlan, 3));
    EXPECT_TRUE(OneWayBanned(true, StuckWhy::eNoPlan, 7));
    // not before the path's first save is where the rewind goes, nor for another kind of stuck
    EXPECT_FALSE(OneWayBanned(true, StuckWhy::eNoPlan, 2));
    EXPECT_FALSE(OneWayBanned(true, StuckWhy::eOther, 3));
}

TEST(BotAoSaves, DISABLED_NoOneWayStepIsBannedInAeNorWithoutSavingThem)
{
    EXPECT_FALSE(OneWayBanned(false, StuckWhy::eNoPlan, 3));
}

TEST(BotAoSaves, DISABLED_APennedSligIsTakenOverFromAShadowOnItsOwnFloorPastItsStopper)
{
    const std::vector<std::string> base = PennedSligActions(true, 300, true, 0, true);
    ASSERT_TRUE(HasHiddenOnItsFloor(base));
    s32 cells = 0;
    for (const std::string& n : base)
    {
        cells += n.find("hidden on its floor") != std::string::npos ? 1 : 0;
    }
    EXPECT_EQ(cells, 1);
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(true, 10, true, 0, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(true, 300, false, 0, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(true, 300, true, 1, true)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(true, 300, true, 0, false)));
    EXPECT_FALSE(HasHiddenOnItsFloor(PennedSligActions(false, 300, true, 0, true)));
    EXPECT_EQ(PennedSligActions(false, 300, true, 0, true), PennedSligActions(false, 300, false, 0, true));
}

TEST(BotAoSaves, TheChantFromHisShadowOnASligsFloorWaitsForItsBack)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 615, 214, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 320, 119, 425, 244));
    for (const bool faceHim : {true, false})
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 375, 214);
        BotTestAccess::TheWorld(bot).mEntities.push_back(MakeEntity(EntityKind::eSlig, 9003, 488, 174, 512, 214));
        SligAt s;
        s.mX = 500;
        s.mY = 214;
        s.mId = 9003;
        s.mFacingLeft = faceHim;
        BotTestAccess::SetSligs(bot, {s});
        std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
        task->Taking(9003);
        task->OwnFloor(true);
        bool chanted = false;
        for (s32 i = 0; i < 10; i++)
        {
            const TaskStep step = task->Next(bot, "");
            ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
            chanted = chanted || (step.mPrim.mBits & static_cast<u32>(Btn::eChant)) != 0;
        }
        // (a Slig seen only with its back turned is waited for as well: its next turn away is the moment, h10)
        EXPECT_FALSE(chanted);
    }
}

TEST(BotAoSaves, ASligTakenOverGoesDownOffALedgesEndWhereHeHoistsDownAndShootsBothOfTheFloorBelow)
{
    const std::vector<std::string> names = SecretAreaCActions(false, true, false);
    const std::string shoot = ShootAction(names);
    ASSERT_FALSE(shoot.empty());
    EXPECT_NE(shoot.find(" and shoot Slig#8009 and Slig#8010 with it"), std::string::npos) << shoot;
    // one of them fires at a Slig taken over: the one-target action as before
    const std::string one = ShootAction(SecretAreaCActions(false, true, true));
    EXPECT_EQ(one.find(" and Slig#"), std::string::npos) << one;
    // no change for AE and for a run not saving them
    for (const bool ae : {true, false})
    {
        const std::string other = ShootAction(SecretAreaCActions(ae, ae, false));
        EXPECT_EQ(other.find(" and Slig#"), std::string::npos) << other;
        EXPECT_EQ(SecretAreaCActions(ae, ae, false), SecretAreaCActions(ae, ae, true));
    }
}

TEST(BotAoSaves, ASligTakenOverSaysLookOutAndFiresOnlyWhileTheMudokonsInItsLineAreDown)
{
    bool spoke = false;
    bool standing = false;
    bool late = false;
    s32 ducked = 0;
    LookOutRun(true, true, &spoke, &standing, &ducked, &late);
    EXPECT_TRUE(spoke);
    EXPECT_FALSE(standing);
    EXPECT_FALSE(late);
    EXPECT_GT(ducked, 0);
    // down from an earlier one as it is said, and up again before their duck for this one: not fired on the old duck
    // (the Stock Yards' path 2: #8011 down at 781 as it was said, up at 739 nine frames on, shot)
    LookOutRun(true, true, &spoke, &standing, &ducked, &late, true);
    EXPECT_TRUE(spoke);
    EXPECT_FALSE(standing);
    EXPECT_FALSE(late);
    EXPECT_GT(ducked, 0);
    // no Mudokon in the line: fired at once
    LookOutRun(true, false, &spoke, &standing, &ducked, &late);
    EXPECT_FALSE(spoke);
    EXPECT_GT(ducked, 0);
    // not saving them: as it was, fired at once
    LookOutRun(false, true, &spoke, &standing, &ducked, &late);
    EXPECT_FALSE(spoke);
    EXPECT_GT(ducked, 0);
}

TEST(BotAoSaves, AMudokonShotByTheSligHeIsInIsNotBookedAsFate)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 796, 600, 796, 0));
    NavGraph g;
    g.Build(in);
    World world;
    const Entity mud = MakeEntity(EntityKind::eMudokon, 8011, 374, 736, 398, 796);
    SligAt slig;
    slig.mX = 560;
    slig.mY = 796;
    slig.mPossessed = true;
    world.mSligs.push_back(slig);
    EXPECT_TRUE(::Bot::Bot::SligHeIsInSees(world, g, mud));
    world.mSligs[0].mPossessed = false;
    EXPECT_FALSE(::Bot::Bot::SligHeIsInSees(world, g, mud));
    // (on another screen)
    world.mSligs[0].mPossessed = true;
    world.mSligs[0].mX = 1500;
    EXPECT_FALSE(::Bot::Bot::SligHeIsInSees(world, g, mud));
}

TEST(BotAoSaves, NoChantSpotReachedOnlyThroughTheSligsOwnBeat)
{
    // from the left end of the top floor the ledge past the Slig's beat is only got to through it
    const std::vector<std::string> shut = ChantSpotsFrom(true, 262, 214);
    EXPECT_FALSE(HasSpotOnLedge(shut));
    // from the ledge it is his own
    EXPECT_TRUE(HasSpotOnLedge(ChantSpotsFrom(true, 540, 317)));
    // not saving them: the list as it was
    EXPECT_TRUE(HasSpotOnLedge(ChantSpotsFrom(false, 262, 214)));
}

TEST(BotAoSaves, TheChantOnASligsFloorWaitsForATurnSeen)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 214, 615, 214, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 320, 119, 425, 244));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 375, 214);
    BotTestAccess::TheWorld(bot).mEntities.push_back(MakeEntity(EntityKind::eSlig, 9003, 488, 174, 512, 214));
    SligAt s;
    s.mX = 500;
    s.mY = 214;
    s.mId = 9003;
    std::unique_ptr<ClearSligTask> task = ClearSligTask::Ambush();
    task->Taking(9003);
    task->OwnFloor(true);
    // (Abe is left of it: facing left is facing him)
    const bool faces[] = {false, false, true, true, false};
    for (s32 i = 0; i < 5; i++)
    {
        s.mFacingLeft = faces[i];
        BotTestAccess::SetSligs(bot, {s});
        const TaskStep step = task->Next(bot, "");
        ASSERT_EQ(step.mKind, TaskStep::Kind::ePrim);
        // the chant begins on the call it faces away after it was seen facing him, and on no other
        EXPECT_EQ(PressesBtn(step, Btn::eChant), i == 4) << i;
    }
}

TEST(BotAoSaves, DISABLED_AStuckRewindBooksNoMudokonDeath)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 300, 100);
        EXPECT_EQ(BotTestAccess::PutStuckCountsBack(bot, 25, 4, 27), 25);
    }
    {
        // AE, and a run not saving them: as it was
        NavInput ae = in;
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, ae, true, 300, 100);
        EXPECT_EQ(BotTestAccess::PutStuckCountsBack(bot, 25, 4, 27), 27);
        ::Bot::Bot bot2;
        BotTestAccess::Set(bot2, in, false, 300, 100);
        EXPECT_EQ(BotTestAccess::PutStuckCountsBack(bot2, 25, 4, 27), 27);
    }
}

TEST(BotAoSaves, DISABLED_ABirdPortalWithItsDovesGoneIsToldFromOneWaitingOrOpen)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 390, 40, 430, 100));
    NavGraph g;
    g.Build(in);
    const NavFeature& portal = in.mFeatures[0];
    AbeState abe;
    abe.mX = 300;
    abe.mY = 100;
    World world;
    EXPECT_TRUE(GoToTask::DovesGone(world, g, portal, abe));
    // waiting, or opening: not gone
    RockAt idle;
    idle.mX = 410;
    idle.mY = 100;
    world.mAoPortalsIdle.push_back(idle);
    EXPECT_FALSE(GoToTask::DovesGone(world, g, portal, abe));
    world.mAoPortalsIdle.clear();
    // open: not gone
    RockAt open;
    open.mX = 410;
    open.mY = 100;
    world.mPortalsOpen.push_back(open);
    EXPECT_FALSE(GoToTask::DovesGone(world, g, portal, abe));
    world.mPortalsOpen.clear();
    // not on its screen: not known
    abe.mX = 1500;
    EXPECT_FALSE(GoToTask::DovesGone(world, g, portal, abe));
    abe.mX = 300;
    // AE: as it was
    NavInput ae = in;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(GoToTask::DovesGone(world, ga, portal, abe));
}

// A Mudokon chanted for from a ledge over its portal (RuptureFarms' path 15, Secret Area C): the grenade that burst the claw
// on that screen scared the portal's doves off, and no chant opens it until its screen is come back to
TEST(BotAoSaves, DISABLED_AChantForAMudokonWhosePortalLostItsDovesGoesOffTheScreenFirst)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    in.mLines.push_back(Line(240, 200, 600, 200, 0));
    NavGraph g;
    g.Build(in);
    const Entity portal = MakeEntity(EntityKind::eBirdPortal, 18002, 398, 176, 422, 200);
    AbeState abe;
    abe.mX = 384;
    abe.mY = 100;
    World world;
    // gone: neither waiting nor open
    EXPECT_TRUE(RescueTask::ChantPortalGone(world, g, portal, abe));
    // waiting for the chant
    RockAt idle;
    idle.mX = 410;
    idle.mY = 196;
    world.mAoPortalsIdle.push_back(idle);
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, g, portal, abe));
    world.mAoPortalsIdle.clear();
    // open
    RockAt open;
    open.mX = 410;
    open.mY = 160;
    world.mPortalsOpen.push_back(open);
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, g, portal, abe));
    world.mPortalsOpen.clear();
    // off its screen: not known
    abe.mX = 1500;
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, g, portal, abe));
    abe.mX = 384;
    // AE: as it was
    NavInput ae = in;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_FALSE(RescueTask::ChantPortalGone(world, ga, portal, abe));
}

TEST(BotAoSaves, DISABLED_OffAPortalsScreenAndBackIsByAHoistUpOverTheScreensEdge)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3176, 1276, 3904, 1276, 0));
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1174, 3577, 1270));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3546, 795, 3572, 1170));
    NavGraph g;
    g.Build(in);
    const s32 below = g.NodeAt(3462, 1276, false);
    const s32 foot = g.NodeAt(3562, 1174, false);
    const s32 top = g.NodeAt(3562, 795, false);
    ASSERT_GE(below, 0);
    ASSERT_GE(foot, 0);
    ASSERT_GE(top, 0);
    ASSERT_NE(FindEdge(g, foot, top, EdgeKind::eHoistUp), nullptr);
    const s32 cam = g.CameraOf(3636, 1271);
    const NavGraph::EdgeCost cost = [](const NavEdge& e) { return e.mCost; };
    EXPECT_EQ(RescueTask::HangTripFoot(g, below, cam, cost), foot);
    EXPECT_EQ(RescueTask::HangTripFoot(g, foot, cam, cost), foot);
    // from off the screen: none
    EXPECT_EQ(RescueTask::HangTripFoot(g, top, cam, cost), -1);
    // a floor that runs on off the screen nearer than the hoist: that way, as before
    NavInput side = in;
    side.mLines[0] = Line(3176, 1276, 4200, 1276, 0);
    NavGraph gw;
    gw.Build(side);
    EXPECT_EQ(RescueTask::HangTripFoot(gw, gw.NodeAt(4062, 1276, false), gw.CameraOf(3636, 1271), cost), -1);
    EXPECT_EQ(RescueTask::HangTripFoot(gw, gw.NodeAt(3462, 1276, false), gw.CameraOf(3636, 1271), cost), gw.NodeAt(3562, 1174, false));
    // the floor up there on the same screen: no hoist off it
    NavInput same = in;
    same.mLines[2] = Line(3142, 1000, 3571, 1000, 0);
    same.mFeatures[1] = Feature(FeatureKind::eHoist, 3546, 1000, 3572, 1170);
    NavGraph gs;
    gs.Build(same);
    EXPECT_EQ(RescueTask::HangTripFoot(gs, gs.NodeAt(3462, 1276, false), gs.CameraOf(3636, 1271), cost), -1);
    // AE: as it was
    NavInput ae = in;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_EQ(RescueTask::HangTripFoot(ga, ga.NodeAt(3462, 1276, false), ga.CameraOf(3636, 1271), cost), -1);
}

// AO: a bird portal of Abe's whose doves an awake Slig on its floor walks within reach of (BirdPortal::IsScaredAway) opens for no
// chant while it is there: the way through it wants that Slig dead (Domain::PortalScarers). RuptureFarms' return path 16: the portal
// of 3353,795 by the beat of Slig#9010, the only way out from under the floor of 795.
TEST(BotAoSaves, DISABLED_AnAbePortalWhoseDovesASligWalksBy)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3142, 795, 3571, 795, 0));
    in.mLines.push_back(Line(3523, 695, 3797, 695, 0));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 3353, 774, 3377, 798));
    NavGraph g;
    g.Build(in);
    NavEdge e;
    e.mKind = EdgeKind::ePortal;
    e.mFeature = 0;
    World world;
    Entity slig = MakeEntity(EntityKind::eSlig, 9010, 3451, 773, 3475, 797);
    world.mEntities.push_back(slig);
    // awake, walking its screen: it comes by
    EXPECT_EQ(Domain::PortalScarers(g, world, e), std::vector<u32>{9010});
    // asleep: not
    world.mEntities[0].mState = 1;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mState = 0;
    // one that stands and listens 98 off: not
    world.mEntities[0].mInputs[6] = 1;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mInputs[6] = 0;
    // a beat that comes within 75: it does; one that stops 87 short: not
    world.mEntities[0].mBeatMin = 3420;
    world.mEntities[0].mBeatMax = 3600;
    EXPECT_EQ(Domain::PortalScarers(g, world, e).size(), 1u);
    world.mEntities[0].mBeatMin = 3440;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mBeatMin = 0;
    world.mEntities[0].mBeatMax = 0;
    // dead: not
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0].mGone = false;
    // on the floor over it: not
    world.mEntities[0] = MakeEntity(EntityKind::eSlig, 9018, 3627, 672, 3651, 696);
    EXPECT_TRUE(Domain::PortalScarers(g, world, e).empty());
    world.mEntities[0] = slig;
    // not a portal edge, or AE: nothing
    NavEdge walk = e;
    walk.mKind = EdgeKind::eWalk;
    EXPECT_TRUE(Domain::PortalScarers(g, world, walk).empty());
    NavInput ae = in;
    NavGraph ga;
    ga.Build(ae);
    EXPECT_TRUE(Domain::PortalScarers(ga, world, e).empty());
}

TEST(BotAoSaves, StuckWithNoPlanGivesUpTheMudokonsNotYetSavedAndGoesBackToThePathsFirstSave)
{
    EXPECT_EQ(::Bot::Bot::StuckBackAt(true, StuckWhy::eNoPlan), 1);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(true, StuckWhy::eOther), 3);
    EXPECT_EQ(::Bot::Bot::StuckBackAt(false, StuckWhy::eNoPlan), 3);
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 9006, 300, 60, 324, 100));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10007, 330, 60, 354, 100));
    Entity gone = MakeEntity(EntityKind::eMudokon, 8011, 360, 60, 384, 100);
    gone.mGone = true;
    world.mEntities.push_back(gone);
    BotTestAccess::GiveUpUnsavedAndPutBack(bot, 0);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 9006));
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 10007));
    EXPECT_FALSE(BotTestAccess::GivenUp(bot, 0, 8011));
}

// AO save_all: what a stuck with no plan gave up on is a goal again once a switch holds that shut the way on there (an action at
// the edge of his reach needed it: the roll the lever sw84 opens), not for any other switch (a lever on his own way out, behind
// a one-way portal with nothing at the edge), and stands while he only gets back into the same dead end
TEST(BotAoSaves, AStuckGiveUpIsLiftedOnceASwitchThatShutTheWayOnThereHolds)
{
    // stuck in region 1: the roll to region 2 wants sw84, the walk to region 3 is open, the lever of sw21 is in region 3
    Domain stuck;
    stuck.mStart.Set(Key::kRegion, 1);
    stuck.mActions.push_back({"Cross roll", {{Key::kRegion, 1}, {Key::Switch(84), 1}}, {{Key::kRegion, 2}}});
    stuck.mActions.push_back({"Cross walk", {{Key::kRegion, 1}}, {{Key::kRegion, 3}}});
    stuck.mActions.push_back({"Use Lever sw21 on", {{Key::kRegion, 3}, {Key::Switch(21), 0}}, {{Key::Switch(21), 1}}});
    stuck.mActions.push_back({"Rescue Mudokon#3006", {{Key::kRegion, 2}, {Key::Mud(3006), 0}}, {{Key::Mud(3006), 1}}});
    // and a stuck behind a one-way portal: nothing at the edge of his reach
    Domain portal;
    portal.mStart.Set(Key::kRegion, 24);
    portal.mActions.push_back({"Rescue Mudokon#10002", {{Key::kRegion, 24}, {Key::Mud(10002), 0}}, {{Key::Mud(10002), 1}}});
    portal.mActions.push_back({"Use Lever sw21 on", {{Key::kRegion, 2}, {Key::Switch(21), 0}}, {{Key::Switch(21), 1}}});
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    World& world = BotTestAccess::TheWorld(bot);
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 3006, 300, 60, 324, 100));
    BotTestAccess::NoteStuckOpeners(bot, 0, stuck);
    EXPECT_EQ(BotTestAccess::StuckOpeners(bot, 0), (std::set<std::pair<u32, s32>>{{Key::Switch(84), 1}}));
    BotTestAccess::GiveUpUnsavedAndPutBack(bot, 0);
    // back at the path's first save: given up
    Domain now = stuck;
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 3006));
    // the lever on his way, sw21, on: still given up
    now.mStart.Set(Key::Switch(21), 1);
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 3006));
    // sw84 on: a goal again
    now.mStart.Set(Key::Switch(84), 1);
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_FALSE(BotTestAccess::GivenUp(bot, 0, 3006));
    // stuck with no plan with sw84 on as well: given up for good, also after a rewind that puts the memory back
    Domain again = stuck;
    again.mStart.Set(Key::Switch(84), 1);
    again.mActions[0].mPre[1] = {Key::Switch(80), 1};
    BotTestAccess::NoteStuckOpeners(bot, 0, again);
    EXPECT_EQ(BotTestAccess::StuckOpeners(bot, 0), (std::set<std::pair<u32, s32>>{{Key::Switch(80), 1}}));
    BotTestAccess::GiveUpUnsavedAndPutBack(bot, 0);
    BotTestAccess::StuckGoalsAgain(bot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(bot, 0, 3006));
    // behind the one-way portal: no switch lifts it
    ::Bot::Bot inPortal;
    BotTestAccess::Set(inPortal, in, true, 300, 100);
    BotTestAccess::TheWorld(inPortal).mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10002, 300, 60, 324, 100));
    BotTestAccess::NoteStuckOpeners(inPortal, 0, portal);
    EXPECT_TRUE(BotTestAccess::StuckOpeners(inPortal, 0).empty());
    BotTestAccess::GiveUpUnsavedAndPutBack(inPortal, 0);
    Domain out = portal;
    out.mStart.Set(Key::kRegion, 2);
    out.mStart.Set(Key::Switch(21), 1);
    out.mStart.Set(Key::Switch(207), 1);
    BotTestAccess::StuckGoalsAgain(inPortal, out);
    EXPECT_TRUE(BotTestAccess::GivenUp(inPortal, 0, 10002));
    // AE: as it was (no stuck give-ups to lift)
    NavInput ae = in;
    ::Bot::Bot aeBot;
    BotTestAccess::Set(aeBot, ae, true, 300, 100);
    BotTestAccess::GiveUpGoal(aeBot, 3006);
    BotTestAccess::NoteStuckOpeners(aeBot, 0, stuck);
    BotTestAccess::StuckGoalsAgain(aeBot, now);
    EXPECT_TRUE(BotTestAccess::GivenUp(aeBot, 0, 3006));
}

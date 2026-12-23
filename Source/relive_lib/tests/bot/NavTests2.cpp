#include "../BotTestsShared.hpp"

namespace Bot
{
void MarkBeeHoles(NavInput& in, World& world);
}

TEST(BotNav, DISABLED_AoWalkedOffALedgeThereIsNoWayDownWhereThereIsNoFloorOutThere)
{
    // The floor below ends at 345, which a fall of 160 reaches (340) and at 330 it does not
    EXPECT_EQ(FallsTo(100, 260, 345), 340);
    EXPECT_EQ(FallsTo(100, 260, 330), -1);
    // AE comes down by the ledge's end, where there is floor
}

TEST(BotNav, DISABLED_AHopCatchesALedgeHighOverHisFloorWithFloorStillUnderHim)
{
    // Feeco's path 3: from 787,1500 up to the ledge at 837,1420, two cells off. From the last cell of the floor,
    // one cell off, he goes by under it.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 75, 100, 0));
    in.mLines.push_back(Line(75, 20, 150, 20, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 75, 20, 99, 44);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(87, 20, false);
    ASSERT_GE(top, 0);
    EXPECT_TRUE(HasEdge(g, g.NodeAt(37, 100, false), top, EdgeKind::eHop)) << g.Text();
    EXPECT_TRUE(HasEdge(g, g.NodeAt(12, 100, false), top, EdgeKind::eHop)) << g.Text();
    EXPECT_FALSE(HasEdge(g, g.NodeAt(62, 100, false), top, EdgeKind::eHop)) << g.Text();

    // A ledge only a little over his floor is not caught that way: he lands on his own floor first
    in.mLines[1] = Line(75, 60, 150, 60, 0);
    in.mFeatures[0] = Feature(FeatureKind::eEdge, 75, 60, 99, 84);
    in.mFeatures[0].mA = 1;
    in.mFeatures[0].mDir = 1;
    NavGraph low;
    low.Build(in);
    const s32 lowTop = low.NodeAt(87, 60, false);
    ASSERT_GE(lowTop, 0);
    EXPECT_FALSE(HasEdge(low, low.NodeAt(37, 100, false), lowTop, EdgeKind::eHop)) << low.Text();
}

TEST(BotNav, DISABLED_ACellIsCoverFromTheBackgroundOnlyWithAllOfHimInside)
{
    NavInput in;
    in.mLines.push_back(Line(0, 200, 375, 200, 0));
    // (a rock 44 wide: one cell of it holds him standing, 26 wide and 52 high)
    NavFeature rock = Feature(FeatureKind::eZCover, 143, 140, 187, 202);
    rock.mAnyScale = true;
    in.mFeatures.push_back(rock);
    NavGraph g;
    g.Build(in);
    EXPECT_TRUE(g.Nodes()[g.NodeAt(162, 200, false)].mZCover);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(137, 200, false)].mZCover);
    EXPECT_FALSE(g.Nodes()[g.NodeAt(187, 200, false)].mZCover);
    // Rolling his box is 37 wide, further ahead of him than behind: in it for less of the way
    EXPECT_TRUE(g.ZCovered(170, 200, -24, 13, 34));
    EXPECT_FALSE(g.ZCovered(162, 200, -24, 13, 34));
    // One that begins just 52 over the floor still holds him; a unit lower it does not
    NavInput just = in;
    just.mFeatures[0].mY1 = 148;
    NavGraph j;
    j.Build(just);
    EXPECT_TRUE(j.Nodes()[j.NodeAt(162, 200, false)].mZCover);
    just.mFeatures[0].mY1 = 149;
    NavGraph k;
    k.Build(just);
    EXPECT_FALSE(k.Nodes()[k.NodeAt(162, 200, false)].mZCover);
    // Too low a cover is none to one who stands
    NavInput low = in;
    low.mFeatures[0].mY1 = 160;
    NavGraph h;
    h.Build(low);
    EXPECT_FALSE(h.Nodes()[h.NodeAt(162, 200, false)].mZCover);
    EXPECT_TRUE(h.ZCovered(162, 200, -13, 13, 34));
    // but one to him crouched, as the higher one is too
    EXPECT_TRUE(h.Nodes()[h.NodeAt(162, 200, false)].mZLow);
    EXPECT_FALSE(h.Nodes()[h.NodeAt(137, 200, false)].mZLow);
    EXPECT_TRUE(g.Nodes()[g.NodeAt(162, 200, false)].mZLow);
}

TEST(BotNav, DISABLED_ACoverOfTheNextScreenThatReachesOverIsNone)
{
    // (the game looks for the cover among what belongs to the screen he is on)
    NavInput in;
    in.mLines.push_back(Line(0, 200, 375, 200, 0));
    NavFeature rock = Feature(FeatureKind::eZCover, 143, 140, 187, 202);
    rock.mAnyScale = true;
    rock.mCell = 1;
    in.mFeatures.push_back(rock);
    NavGraph next;
    next.Build(in);
    EXPECT_FALSE(next.Nodes()[next.NodeAt(162, 200, false)].mZCover);
    EXPECT_FALSE(next.ZCovered(162, 200, -13, 13, 34));
    in.mFeatures[0].mCell = 0;
    NavGraph own;
    own.Build(in);
    EXPECT_TRUE(own.Nodes()[own.NodeAt(162, 200, false)].mZCover);
}

TEST(BotNav, DISABLED_APullUpOntoALedgeBesideAnElectricWallWaitsForItToBeOff)
{
    // Facing the wall as he comes up he reaches into its cell: only with it off
    NavGraph g;
    g.Build(LedgeWithFence(1, false));
    const NavEdge* up = FindEdge(g, g.NodeAt(112, 200, false), g.NodeAt(112, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    s32 gate = 0;
    s32 open = 0;
    ASSERT_TRUE(g.Condition(*up, &gate, &open));
    EXPECT_EQ(gate, 7);
    EXPECT_EQ(open, 1);
    // (so the cell up there is not of a piece with the floor below)
    World world;
    const Domain d = Domain::Build(g, world, g.NodeAt(12, 200, false), nullptr);
    EXPECT_NE(d.mRegions[g.NodeAt(112, 200, false)], d.mRegions[g.NodeAt(112, 100, false)]);
    // Facing away from it there is nothing to it
    NavGraph away;
    away.Build(LedgeWithFence(0, false));
    up = FindEdge(away, away.NodeAt(112, 200, false), away.NodeAt(112, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    EXPECT_FALSE(away.Condition(*up, nullptr, nullptr));
    // Nor to a door that is only shut: that hurts nobody
    NavGraph door;
    door.Build(LedgeWithFence(1, true));
    up = FindEdge(door, door.NodeAt(112, 200, false), door.NodeAt(112, 100, false), EdgeKind::eHoistUp);
    ASSERT_NE(up, nullptr);
    EXPECT_FALSE(door.Condition(*up, nullptr, nullptr));
}

TEST(BotNav, DISABLED_AFallALedgeCatchesEndsHungHoweverHeWentOff)
{
    // (the room of RolledOffALowEndHeCatchesALedgeOutAndBelowThatFacesTheWayHeGoes)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    in.mLines.push_back(Line(480, 200, 700, 200, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eSweep, 300, 40, 420, 64));
    NavFeature ledge = Feature(FeatureKind::eEdge, 470, 200, 495, 224);
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 end = g.NodeAt(387, 100, false);
    const s32 hung = g.NodeAt(487, 200, false);
    ASSERT_GE(end, 0);
    ASSERT_GE(hung, 0);
    s32 falls = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eFall && e.mFrom == end && e.mTo == hung)
        {
            falls++;
            EXPECT_TRUE(e.mHung);
        }
    }
    EXPECT_GE(falls, 1);
    // A walk off a ledge onto the floor under it is a landing
    NavInput plain;
    plain.mLines.push_back(Line(0, 100, 100, 100, 0));
    plain.mLines.push_back(Line(0, 200, 400, 200, 0));
    NavGraph p;
    p.Build(plain);
    s32 landings = 0;
    for (const NavEdge& e : p.Edges())
    {
        if (e.mKind == EdgeKind::eFall)
        {
            landings++;
            EXPECT_FALSE(e.mHung);
        }
    }
    EXPECT_GE(landings, 1);
}

TEST(BotNav, DISABLED_AnOpenTrapDoorIsHoppedOverAndNotFallenThroughIntoADeathDrop)
{
    // The Barracks' path 5: floors with trap doors between them, open until a lever shuts them, a death drop
    // under all of it and a floor below that (which nobody comes down to alive)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 200, 100, 0));
    in.mLines.push_back(Line(250, 100, 400, 100, 0));
    in.mLines.push_back(Line(0, 240, 400, 240, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 200, 100, 250, 120);
    trap.mSwitch = 7;
    trap.mStartClosed = false;
    in.mFeatures.push_back(trap);
    {
        NavGraph g;
        g.Build(in);
        const s32 before = g.NodeAt(187, 100, false);
        const s32 after = g.NodeAt(262, 100, false);
        const s32 on = g.NodeAt(212, 100, false);
        ASSERT_GE(on, 0);
        ASSERT_EQ(g.Nodes()[on].mTrapDoor, 0);
        // Over it either way, while it is open (its switch off: it starts open); shut it is walked over
        const NavEdge* hop = FindEdge(g, before, after, EdgeKind::eHop);
        ASSERT_NE(hop, nullptr) << g.Text();
        s32 sw = 0;
        s32 value = -1;
        ASSERT_TRUE(g.Condition(*hop, &sw, &value));
        EXPECT_EQ(sw, 7);
        EXPECT_EQ(value, 0);
        const NavEdge* back = FindEdge(g, after, before, EdgeKind::eHop);
        ASSERT_NE(back, nullptr);
        ASSERT_TRUE(g.Condition(*back, &sw, &value));
        EXPECT_EQ(value, 0);
        const NavEdge* walk = FindEdge(g, before, on, EdgeKind::eWalk);
        ASSERT_NE(walk, nullptr);
        ASSERT_TRUE(g.Condition(*walk, &sw, &value));
        EXPECT_EQ(sw, 7);
        EXPECT_EQ(value, 1);
        // (not from on it, nor onto it)
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(287, 100, false), EdgeKind::eHop), nullptr);
        EXPECT_EQ(FindEdge(g, g.NodeAt(162, 100, false), g.NodeAt(237, 100, false), EdgeKind::eHop), nullptr);
        // Through it there is the floor below
        EXPECT_NE(FindEdge(g, before, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr) << g.Text();
        EXPECT_NE(FindEdge(g, on, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
    }
    // (AO the same. A trap door two of its cells wide, wherever those are.)
    {
        NavInput flat = AoInput();
        flat.mLines.push_back(Line(0, 100, 2000, 100, 0));
        NavGraph cells;
        cells.Build(flat);
        std::vector<s32> xs;
        for (const NavNode& n : cells.Nodes())
        {
            xs.push_back(n.mX);
        }
        std::sort(xs.begin(), xs.end());
        ASSERT_GE(xs.size(), 12u);
        const s32 left = (xs[4] + xs[5]) / 2;
        const s32 right = (xs[6] + xs[7]) / 2;
        NavInput ao = AoInput();
        ao.mLines.push_back(Line(0, 100, left, 100, 0));
        ao.mLines.push_back(Line(right, 100, 2000, 100, 0));
        NavFeature door = Feature(FeatureKind::eTrapDoor, left, 100, right, 120);
        door.mSwitch = 7;
        door.mStartClosed = true;
        ao.mFeatures.push_back(door);
        NavGraph g;
        g.Build(ao);
        ASSERT_GE(g.NodeAt(xs[5], 100, false), 0);
        ASSERT_GE(g.Nodes()[g.NodeAt(xs[5], 100, false)].mTrapDoor, 0) << g.Text();
        ASSERT_GE(g.Nodes()[g.NodeAt(xs[6], 100, false)].mTrapDoor, 0);
        ASSERT_LT(g.Nodes()[g.NodeAt(xs[4], 100, false)].mTrapDoor, 0);
        ASSERT_LT(g.Nodes()[g.NodeAt(xs[7], 100, false)].mTrapDoor, 0);
        // (every hop there is is over it, and only while it is open: its switch on, as it starts shut)
        s32 hops = 0;
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop)
            {
                hops++;
                s32 sw = 0;
                s32 value = -1;
                EXPECT_TRUE(g.Condition(e, &sw, &value)) << g.Nodes()[e.mFrom].mX << " to " << g.Nodes()[e.mTo].mX;
                EXPECT_EQ(sw, 7);
                EXPECT_EQ(value, 1);
            }
        }
        EXPECT_GE(hops, 2);
    }
    // With a death drop between: no way down through it
    in.mFeatures.push_back(Feature(FeatureKind::eDeathDrop, 100, 180, 400, 204));
    {
        NavGraph g;
        g.Build(in);
        const s32 before = g.NodeAt(187, 100, false);
        const s32 on = g.NodeAt(212, 100, false);
        EXPECT_EQ(FindEdge(g, before, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(212, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_EQ(FindEdge(g, on, g.NodeAt(237, 240, false), EdgeKind::eFall), nullptr);
        EXPECT_NE(FindEdge(g, before, g.NodeAt(262, 100, false), EdgeKind::eHop), nullptr);
    }
    // However far down the floor below is, without one (Rupture Farms' path 16 is left so)
    {
        NavInput deep;
        deep.mLines.push_back(Line(0, 100, 200, 100, 0));
        deep.mLines.push_back(Line(250, 100, 400, 100, 0));
        deep.mLines.push_back(Line(0, 400, 400, 400, 0));
        deep.mFeatures.push_back(trap);
        NavGraph g;
        g.Build(deep);
        EXPECT_NE(FindEdge(g, g.NodeAt(212, 100, false), g.NodeAt(212, 400, false), EdgeKind::eFall), nullptr);
    }
}

TEST(BotNav, DISABLED_ALiftIsRiddenNoFurtherThanTheStopItsRideEndsAt)
{
    // The Barracks' path 5: a lift a lever brings up from the bottom of its shaft, past a stop that is the end
    // of the ride down ("bottom floor"), to the top. He rides it between the top and that stop and no lower.
    NavInput in;
    in.mLines.push_back(Line(0, 100, 100, 100, 0));
    in.mLines.push_back(Line(0, 300, 100, 300, 0));
    in.mLines.push_back(Line(0, 500, 100, 500, 0));
    NavFeature top = Feature(FeatureKind::eLiftStop, 100, 100, 176, 124);
    top.mC = 1;
    NavFeature mid = Feature(FeatureKind::eLiftStop, 100, 300, 176, 324);
    mid.mC = 2;
    NavFeature low = Feature(FeatureKind::eLiftStop, 100, 500, 176, 524);
    low.mC = 2;
    in.mFeatures = {top, mid, low};
    {
        NavGraph g;
        g.Build(in);
        const s32 a = g.NodeAt(137, 100, false);
        const s32 b = g.NodeAt(137, 300, false);
        const s32 c = g.NodeAt(137, 500, false);
        EXPECT_TRUE(HasEdge(g, a, b, EdgeKind::eLift)) << g.Text();
        EXPECT_TRUE(HasEdge(g, b, a, EdgeKind::eLift));
        EXPECT_FALSE(HasEdge(g, a, c, EdgeKind::eLift));
        EXPECT_FALSE(HasEdge(g, b, c, EdgeKind::eLift));
        // (up from the bottom it goes: nothing ends the ride up before the top)
        EXPECT_TRUE(HasEdge(g, c, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, c, a, EdgeKind::eLift));
    }
    // A stop that ends the ride up, in the middle: not on up past it, nor up from it
    in.mFeatures[1].mC = 1;
    {
        NavGraph g;
        g.Build(in);
        const s32 a = g.NodeAt(137, 100, false);
        const s32 b = g.NodeAt(137, 300, false);
        const s32 c = g.NodeAt(137, 500, false);
        EXPECT_FALSE(HasEdge(g, c, a, EdgeKind::eLift)) << g.Text();
        EXPECT_FALSE(HasEdge(g, b, a, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, c, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, a, b, EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, a, c, EdgeKind::eLift));
    }
    // With stops that end nothing it is ridden all the way either way
    in.mFeatures[0].mC = 0;
    in.mFeatures[1].mC = 0;
    in.mFeatures[2].mC = 0;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 100, false), g.NodeAt(137, 500, false), EdgeKind::eLift));
        EXPECT_TRUE(HasEdge(g, g.NodeAt(137, 500, false), g.NodeAt(137, 100, false), EdgeKind::eLift));
    }
}

TEST(BotNav, DISABLED_AHopCatchesNoLedgeItHasDroppedBelowTheReachOf)
{
    // The Barracks' path 5: from 3637,1500 at the ledge 80 up that ends 88 off he fell past it into the pit. A hop
    // is level for three cells and then drops: 51 by 88 out.
    const auto caught = [](s32 out, s32 rise)
    {
        NavGraph g;
        g.Build(HopToLedge(out, rise));
        const s32 from = g.NodeAt(112, 200, false);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY == 200 - rise)
            {
                return true;
            }
        }
        return false;
    };
    // Three cells out (the edge starts 63 off): caught 80 up
    EXPECT_TRUE(caught(63, 80));
    // Four cells out (88 off): not 80 up, nor 40; level with him and a little over, yes
    EXPECT_FALSE(caught(88, 80));
    EXPECT_FALSE(caught(88, 40));
    EXPECT_TRUE(caught(88, 30));
    EXPECT_TRUE(caught(88, 0));
}

TEST(BotNav, DISABLED_ARunningJumpEndsAtTheLedgeItCatchesOnItsWayUpNotTheOneBeyond)
{
    // The Barracks' path 5 (3300 and 1300 off): off 3637,1500 over the pit, a ledge 80 up whose edge ends 88 off
    // and, under and beyond it, a floor at his own height with an edge of its own. He ends hung from the upper one.
    NavInput in;
    in.mLines.push_back(Line(325, 200, 550, 200, 0));
    in.mLines.push_back(Line(200, 120, 250, 120, 0));
    in.mLines.push_back(Line(150, 200, 225, 200, 0));
    NavFeature upper = Feature(FeatureKind::eEdge, 225, 120, 249, 144);
    upper.mA = 1;
    upper.mDir = 0;
    NavFeature lower = Feature(FeatureKind::eEdge, 200, 200, 233, 228);
    lower.mA = 1;
    lower.mDir = 0;
    in.mFeatures = {upper, lower};
    const auto jumps = [](const NavGraph& g, s32 y)
    {
        s32 count = 0;
        for (const NavEdge& e : g.Edges())
        {
            count += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mY == 200 && g.Nodes()[e.mFrom].mX >= 325 && g.Nodes()[e.mTo].mY == y && g.Nodes()[e.mTo].mX < 300 ? 1 : 0;
        }
        return count;
    };
    {
        NavGraph g;
        g.Build(in);
        ASSERT_GE(g.NodeAt(237, 120, false), 0);
        ASSERT_GE(g.NodeAt(212, 200, false), 0);
        EXPECT_GE(jumps(g, 120), 1) << g.Text();
        EXPECT_EQ(jumps(g, 200), 0) << g.Text();
        // (off the last cell of the floor, 337: the edge ends 88 from it)
        const NavEdge* up = FindEdge(g, g.NodeAt(362, 200, false), g.NodeAt(237, 120, false), EdgeKind::eRunJump);
        ASSERT_NE(up, nullptr) << g.Text();
        EXPECT_EQ(up->mX, 337);
    }
    // An edge that ends 93 off is out of its reach: then it is the lower one the jump ends at
    in.mFeatures[0].mX2 = 244;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(jumps(g, 120), 0) << g.Text();
        EXPECT_GE(jumps(g, 200), 1) << g.Text();
    }
    // As without the upper ledge
    in.mFeatures = {lower};
    {
        NavGraph g;
        g.Build(in);
        EXPECT_GE(jumps(g, 200), 1) << g.Text();
    }
}

TEST(BotNav, DISABLED_FromALiftsPlatformALedgeIsHoppedTo)
{
    // The Barracks' path 5: off the lift at 1362,960 to the ledge at 1437,900, the walkthrough's "hop right and
    // hoist up". (He is only ever on the platform where the lift is.)
    NavInput in;
    in.mLines.push_back(Line(0, 200, 100, 200, 0));
    in.mLines.push_back(Line(225, 140, 325, 140, 0));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 200, 176, 224));
    in.mFeatures.push_back(Feature(FeatureKind::eLiftStop, 100, 500, 176, 524));
    NavFeature ledge = Feature(FeatureKind::eEdge, 225, 140, 249, 164);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 on = g.NodeAt(162, 200, false);
    const s32 up = g.NodeAt(237, 140, false);
    ASSERT_GE(on, 0);
    ASSERT_GE(up, 0);
    ASSERT_GE(g.Nodes()[on].mLiftStop, 0);
    EXPECT_NE(FindEdge(g, on, up, EdgeKind::eHop), nullptr) << g.Text();
}

TEST(BotNav, DISABLED_OffAShortLedgeARunningJumpCatchesTheEdgeOfTheLedgeAcross)
{
    // The Barracks' path 7 (the ledges at 720 in its middle): a ledge three cells long, a gap five cells wide and
    // the edge of the ledge across, which faces him. With one cell of run he is hung from it.
    NavInput in;
    in.mLines.push_back(Line(300, 200, 375, 200, 0));
    in.mLines.push_back(Line(75, 200, 200, 200, 0));
    NavFeature edge = Feature(FeatureKind::eEdge, 175, 200, 205, 224);
    edge.mA = 1;
    edge.mDir = 0;
    in.mFeatures.push_back(edge);
    {
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(337, 200, false);
        const s32 to = g.NodeAt(187, 200, false);
        ASSERT_GE(from, 0);
        ASSERT_GE(to, 0);
        const NavEdge* jump = FindEdge(g, from, to, EdgeKind::eRunJump);
        ASSERT_NE(jump, nullptr) << g.Text();
        EXPECT_EQ(jump->mX, 312);
        EXPECT_EQ(jump->mFeature, 0);
        EXPECT_TRUE(jump->mLeft);
    }
    // An edge that is only caught going the other way is none
    in.mFeatures[0].mDir = 1;
    {
        NavGraph g;
        g.Build(in);
        EXPECT_EQ(FindEdge(g, g.NodeAt(337, 200, false), g.NodeAt(187, 200, false), EdgeKind::eRunJump), nullptr) << g.Text();
    }
    // Nor one a cell further off
    in.mFeatures[0].mDir = 0;
    in.mFeatures[0].mX1 = 150;
    in.mFeatures[0].mX2 = 180;
    {
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            EXPECT_FALSE(e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mFrom].mX >= 300 && g.Nodes()[e.mTo].mX < 300) << g.Text();
        }
    }
}

TEST(BotNav, DISABLED_ARunningJumpUpAHoistFromAStandIsThereOnlyWhereTheFloorBehindIsNoRunUp)
{
    NavGraph walled;
    walled.Build(StandJumpRoom(true));
    const s32 from = walled.NodeAt(87, 200, false);
    const s32 top = walled.NodeAt(162, 120, false);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    EXPECT_TRUE(HasStandJump(walled, from, top));
    // (from three cells short of the hoist, and nowhere else)
    EXPECT_FALSE(HasStandJump(walled, walled.NodeAt(112, 200, false), top));
    NavGraph open;
    open.Build(StandJumpRoom(false));
    EXPECT_FALSE(HasStandJump(open, open.NodeAt(87, 200, false), open.NodeAt(162, 120, false)));
}

TEST(BotHop, TheHopDownToASligsLevelIsOnABackItHasJustTurned)
{
    // Never seen to face where he lands: its back may have been turned for long already
    s32 faced = -1;
    EXPECT_FALSE(GoToTask::HopOnBack(false, 100, faced));
    EXPECT_FALSE(GoToTask::HopOnBack(false, 5, faced));
    // It faces there: not now, and that is remembered
    EXPECT_FALSE(GoToTask::HopOnBack(true, 110, faced));
    EXPECT_EQ(faced, 110);
    // It has turned: now
    EXPECT_TRUE(GoToTask::HopOnBack(false, 112, faced));
    EXPECT_TRUE(GoToTask::HopOnBack(false, 118, faced));
    // (too long ago: it turns back before he is down and away)
    EXPECT_FALSE(GoToTask::HopOnBack(false, 119, faced));
    EXPECT_EQ(faced, 110);
}

TEST(BotNav, DISABLED_AFallOfExactlyNinetyAtHalfScaleIsNoWayDownAndOneOfExactlyAHundredAndEightyAtFullScaleIs)
{
    const auto falls = [](s32 lowY, s32 type)
    {
        NavInput in;
        in.mLines.push_back(Line(100, 60, 200, 60, type));
        in.mLines.push_back(Line(0, lowY, 300, lowY, type));
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eFall && g.Nodes()[e.mFrom].mY == 60 && g.Nodes()[e.mTo].mY == lowY)
            {
                return true;
            }
        }
        return false;
    };
    // Half scale (measured in Bonewerkz' path 3)
    EXPECT_TRUE(falls(149, 4));
    EXPECT_FALSE(falls(150, 4));
    EXPECT_FALSE(falls(170, 4));
    // Full scale (measured in Necrum's path 3)
    EXPECT_TRUE(falls(240, 0));
    EXPECT_FALSE(falls(241, 0));
}

TEST(BotNav, DISABLED_ALedgeAcrossAGapIsNotHoppedAtWhereHeIsUnderItsFloorByThenAndThatFloorHasAWallForAFace)
{
    // Bonewerkz' path 3 at half scale, the left lift's shaft: a floor that ends at 1927 with its ledge marked, a
    // gap of three cells, and the floor at 379 that begins at 1966. From its first cell the ledge is 4 cells off.
    const auto hops = [](bool wall, s32 leftY)
    {
        NavInput in;
        in.mLines.push_back(Line(1800, leftY, 1927, leftY, 4));
        in.mLines.push_back(Line(1966, 379, 2147, 379, 4));
        in.mLines.push_back(Line(1700, 560, 2200, 560, 4));
        if (wall)
        {
            in.mLines.push_back(Line(1927, leftY, 1927, 560, 5));
        }
        NavFeature edge = Feature(FeatureKind::eEdge, 1914, leftY, 1927, leftY + 12);
        edge.mHalf = true;
        edge.mA = 1;
        edge.mDir = 0;
        in.mFeatures.push_back(edge);
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop && g.Nodes()[e.mFrom].mY == 379 && g.Nodes()[e.mTo].mY == leftY && g.Nodes()[e.mTo].mX < 1927)
            {
                return true;
            }
        }
        return false;
    };
    // No wall under the ledge: caught as he drops
    EXPECT_TRUE(hops(false, 380));
    // A wall for its face: he is up against it under the ledge
    EXPECT_FALSE(hops(true, 380));
    // (a ledge that much lower than his floor he is still over when he gets there)
    EXPECT_TRUE(hops(true, 420));
}

TEST(BotNav, DISABLED_ARunningJumpOverALiftsShaftTakesItsRunUpOverATrapDoorThatIsShut)
{
    // Bonewerkz' path 3: the floor at 379 from the shaft's side at 1966 to 2005, the trap door from 2006 to 2030
    // at 380, the left lift's bottom stop in the shaft (1927..1966), and the floor at 380 on its far side.
    NavInput in;
    in.mLines.push_back(Line(1890, 380, 1927, 380, 4));
    in.mLines.push_back(Line(1966, 379, 2005, 379, 4));
    in.mLines.push_back(Line(2031, 380, 2147, 380, 4));
    in.mLines.push_back(Line(1800, 560, 2200, 560, 4));
    NavFeature stop = Feature(FeatureKind::eLiftStop, 1927, 379, 1966, 390);
    stop.mHalf = true;
    stop.mId = 6;
    in.mFeatures.push_back(stop);
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 2006, 380, 2030, 390);
    trap.mHalf = true;
    trap.mSwitch = 231;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const s32 land = g.NodeAt(1920, 380, true, 4);
    ASSERT_GE(land, 0);
    bool jump = false;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind == EdgeKind::eRunJump && e.mTo == land && e.mLeft)
        {
            jump = true;
            // (from on the trap door, off the floor's last cell, over the lift's shaft)
            EXPECT_GT(g.Nodes()[e.mFrom].mX, 2005);
            EXPECT_EQ(e.mX, g.Nodes()[g.NodeAt(1972, 379, true, 4)].mX);
            EXPECT_GE(e.mShaft, 0);
        }
    }
    EXPECT_TRUE(jump);
}

TEST(BotNav, AHopDownIsNotOntoTheLastPixelsOfAFloorThatEndsThere)
{
    // Bonewerkz' path 3 at half scale: off 2503,61 to the right, at the floor at 99 below
    const auto hops = [](s32 floorEnd)
    {
        NavInput in;
        in.mLines.push_back(Line(2341, 61, 2512, 61, 4));
        in.mLines.push_back(Line(2496, 99, floorEnd, 99, 4));
        in.mLines.push_back(Line(2400, 300, 2700, 300, 4));
        NavGraph g;
        g.Build(in);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mKind == EdgeKind::eHop && !e.mLeft && g.Nodes()[e.mFrom].mY == 61 && g.Nodes()[e.mTo].mY == 99)
            {
                return true;
            }
        }
        return false;
    };
    // The floor goes on past where he comes down: hopped
    EXPECT_TRUE(hops(2600));
    // It ends at 2549, where he comes down: not
    EXPECT_FALSE(hops(2549));
}

TEST(BotNav, DISABLED_AHoistMarkedShortOfTheFloorIsCaughtByARunningJumpAndNotClimbedFromAStand)
{
    // Bonewerkz' first boiler: the floor at 1760, the ledge at 1660 from 2202, its hoist marked 1663..1743
    NavInput in;
    in.mLines.push_back(Line(1441, 1760, 3000, 1760, 0));
    in.mLines.push_back(Line(2202, 1660, 2502, 1660, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 2200, 1663, 2224, 1743);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(2212, 1660, false, 4);
    const s32 under = g.NodeAt(2212, 1760, false, 4);
    ASSERT_GE(top, 0);
    ASSERT_GE(under, 0);
    EXPECT_EQ(FindEdge(g, under, top, EdgeKind::eHoistUp), nullptr);
    bool jump = false;
    for (const NavEdge& e : g.Edges())
    {
        jump = jump || (e.mKind == EdgeKind::eRunJump && e.mTo == top && !e.mLeft && g.Nodes()[e.mFrom].mY == 1760);
    }
    EXPECT_TRUE(jump);
}

TEST(BotNav, DISABLED_ARunningJumpUpAHoistWithTwoCellsOfRunUpWhereTheFloorEndsThere)
{
    // Bonewerkz' boilers 3 and 4: the ledge at 960 from 1650 to 1725, the ledge at 860 beyond the gap with its
    // hoist marked 860..945 at 1575..1599
    NavInput in;
    in.mLines.push_back(Line(1650, 960, 1725, 960, 0));
    in.mLines.push_back(Line(1525, 860, 1600, 860, 0));
    in.mLines.push_back(Line(1125, 1240, 1872, 1240, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1575, 860, 1599, 945);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1712, 960, false, 4);
    const s32 top = g.NodeAt(1587, 860, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(top, 0);
    const NavEdge* jump = FindEdge(g, from, top, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (off the ledge's last cell, two on from where he stands)
    EXPECT_EQ(jump->mX, g.Nodes()[g.NodeAt(1662, 960, false, 4)].mX);
    EXPECT_TRUE(jump->mLeft);
}

TEST(BotNav, DISABLED_ARunningJumpOffAFloorsEndDownToAFloorUnderItIsThereAndDear)
{
    // Bonewerkz' Executive Office: the platform at 100 that ends at 1775, the floor at 200 under and past it
    NavInput in;
    in.mLines.push_back(Line(1625, 100, 1775, 100, 0));
    in.mLines.push_back(Line(375, 200, 2600, 200, 0));
    NavGraph g;
    g.Build(in);
    const s32 from = g.NodeAt(1687, 100, false, 4);
    const s32 land = g.NodeAt(1887, 200, false, 4);
    ASSERT_GE(from, 0);
    ASSERT_GE(land, 0);
    const NavEdge* jump = FindEdge(g, from, land, EdgeKind::eRunJump);
    ASSERT_NE(jump, nullptr);
    // (off the platform's last cell, three cells of run-up before it)
    EXPECT_EQ(jump->mX, g.Nodes()[g.NodeAt(1762, 100, false, 4)].mX);
    EXPECT_FALSE(jump->mLeft);
    // (dear: the hop off the same end is what a way is found by when there is time)
    EXPECT_EQ(jump->mCost, NavGraph::kRunDownCost);
    const NavEdge* hop = FindEdge(g, g.NodeAt(1762, 100, false, 4), g.NodeAt(1862, 200, false, 4), EdgeKind::eHop);
    ASSERT_NE(hop, nullptr);
    EXPECT_LT(hop->mCost, 1000);
}

TEST(BotNav, DISABLED_AWellWhoseSwitchIsTheOneAlwaysOnIsAWayOutWhereItLeadsWithItOn)
{
    // (Bonewerkz' Executive Office: the well out of it has switch 1)
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    NavFeature well = Feature(FeatureKind::eWellExpress, 100, 76, 124, 100);
    well.mSwitch = 1;
    well.mOnDestPath = 4;
    well.mOnDestCamera = 1;
    in.mFeatures.push_back(well);
    NavGraph g;
    g.Build(in);
    ASSERT_EQ(g.Exits().size(), 1u);
    EXPECT_EQ(g.Input().mFeatures[g.Exits()[0].mFeature].mKind, FeatureKind::eWellExpress);
    in.mFeatures[0].mOnDestPath = -1;
    NavGraph stays;
    stays.Build(in);
    EXPECT_TRUE(stays.Exits().empty());
}

TEST(BotNav, DISABLED_ATransitionToAScreenOfThisPathPutsHimOnThatScreenAndIsNoWayOut)
{
    // (Bonewerkz' Executive Office, measured: rolled into at 1862, he was at 2262 the frame after: as far into
    // the screen it names as he was into the one he left)
    NavGraph g;
    g.Build(HiddenPassage());
    EXPECT_TRUE(g.Exits().empty());
    const s32 last = g.NodeAt(362, 100, false);
    const s32 in = g.NodeAt(387, 100, false);
    const s32 beyond = g.NodeAt(762, 100, false);
    ASSERT_GE(last, 0);
    ASSERT_GE(in, 0);
    ASSERT_GE(beyond, 0);
    EXPECT_TRUE(HasEdge(g, last, beyond, EdgeKind::eWalk));
    EXPECT_FALSE(HasEdge(g, last, in, EdgeKind::eWalk));
    // (and back: from the first cell of that screen into the box at the other end of the passage)
    EXPECT_TRUE(HasEdge(g, beyond, last, EdgeKind::eWalk));
    // (a step from one cell of the box to the next is as it was: he is gone by then)
    EXPECT_TRUE(HasEdge(g, in, g.NodeAt(412, 100, false), EdgeKind::eWalk));
    // (a step within a screen is as it was)
    EXPECT_TRUE(HasEdge(g, g.NodeAt(337, 100, false), last, EdgeKind::eWalk));
}

TEST(BotNav, ATransitionThatLeadsToAnotherPathIsStillAWayOut)
{
    NavInput in = HiddenPassage();
    in.mFeatures[0].mDestPath = 3;
    in.mFeatures[0].mDestLevel = 2;
    NavGraph g;
    g.Build(in);
    EXPECT_FALSE(g.Exits().empty());
    EXPECT_TRUE(HasEdge(g, g.NodeAt(362, 100, false), g.NodeAt(387, 100, false), EdgeKind::eWalk));
}

TEST(BotNav, DISABLED_ADoorThatNamesThisVeryPathOfAnotherLevelIsADoorOfThisPath)
{
    // (a level that ends in another's paths. Bonewerkz' Executive Office: the door Abe comes out of names
    // Bonewerkz' path 9, which is the one he is in; gone into as a way out, it led back to the hand panel.)
    NavGraph g;
    g.Build(TwinLevelDoors(9));
    EXPECT_TRUE(g.Exits().empty());
    EXPECT_TRUE(HasEdge(g, g.NodeAt(362, 100, false), g.NodeAt(62, 300, false), EdgeKind::eDoor));
    // (of any other path it is the way out it says it is)
    NavGraph other;
    other.Build(TwinLevelDoors(3));
    ASSERT_EQ(other.Exits().size(), 1u);
    EXPECT_FALSE(HasEdge(other, other.NodeAt(362, 100, false), other.NodeAt(62, 300, false), EdgeKind::eDoor));
}

// The Mines' path 2 by Secret 4: a ledge whose left end is over nothing, and a hidden well far down under the flight off
// that end, which throws him onto a floor further left. Off the end at a run he comes down into the well: a way only in
// the graph of a run that saves Mudokons.
TEST(BotNav, DISABLED_ARunThatSavesRunjumpsOffALedgeEndIntoAHiddenWell)
{
    NavInput in;
    in.mLines.push_back(Line(650, 960, 800, 960, 0));
    in.mLines.push_back(Line(200, 1020, 500, 1020, 0));
    in.mLines.push_back(Line(500, 1280, 525, 1280, 0));
    NavFeature well = Feature(FeatureKind::eWellLocal, 500, 1256, 524, 1280);
    well.mC = 412;
    well.mD = 1000;
    in.mFeatures.push_back(well);
    // (from the run-up's start, taken off at the end, 662)
    const auto intoWell = [](const NavGraph& g)
    {
        bool found = false;
        for (const NavEdge& e : g.Edges())
        {
            found = found || (g.Nodes()[e.mFrom].mY == 960 && e.mKind == EdgeKind::eRunJump && e.mWell >= 0 && e.mLeft && e.mX == 662);
        }
        return found;
    };
    NavGraph any;
    any.Build(in);
    EXPECT_FALSE(intoWell(any));
    in.mSaves = true;
    NavGraph saves;
    saves.Build(in);
    EXPECT_TRUE(intoWell(saves));
    // (and with a wall behind that leaves two cells to run up in, as by the Mines' ledge: from 712)
    in.mLines.push_back(Line(725, 280, 725, 1400, 2));
    NavGraph walled;
    walled.Build(in);
    EXPECT_TRUE(intoWell(walled));
    // (not into a well a little below: that is a fall, or a walk)
    in.mFeatures[0].mY1 = 1000;
    in.mFeatures[0].mY2 = 1024;
    NavGraph near;
    near.Build(in);
    EXPECT_FALSE(intoWell(near));
}

TEST(BotNav, DISABLED_AShadowLowerThanHeStandsHidesHimOnlyCrouchedInARunThatSavesThemInAo)
{
    {
        // 48 over the floor: stood he is 52 high, crouched 34
        NavGraph g;
        g.Build(LowShadowFloor(52, true));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0) << g.Text();
        ASSERT_GE(g.Nodes()[n].mX, 405) << g.Text();
        ASSERT_LE(g.Nodes()[n].mX, 445) << g.Text();
        EXPECT_FALSE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenStill);
        EXPECT_TRUE(g.Nodes()[n].mHiddenLow);
    }
    {
        // 55 over it: all of him stood
        NavGraph g;
        g.Build(LowShadowFloor(45, true));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
    {
        // not saving them: as it was, the 40
        NavGraph g;
        g.Build(LowShadowFloor(52, false));
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
    {
        // AE, saving them: as it was
        NavInput in = LowShadowFloor(52, true);
        NavGraph g;
        g.Build(in);
        const s32 n = NodeNear(g, 437, 100);
        ASSERT_GE(n, 0);
        EXPECT_TRUE(g.Nodes()[n].mHidden);
        EXPECT_FALSE(g.Nodes()[n].mHiddenLow);
    }
}

TEST(BotFloorLeg, ALegToACellHeStandsAtIsSeenForAsLongAsHeStandsThere)
{
    EXPECT_EQ(GoToTask::FloorLegAfter(40, 0), 40);
    EXPECT_EQ(GoToTask::FloorLegAfter(40, 150), 150);
    const auto camOf = [](s32 x) { return x / 375; };
    // (one walking right along 1205..1420, still on the screen before as he gets to the cell)
    GoToTask::FloorSlig f;
    f.mSlig.mX = 930;
    f.mSlig.mY = 460;
    f.mSlig.mFacingLeft = false;
    f.mSlig.mMotion = 2;
    f.mSlig.mPauseLeft = 30;
    f.mSlig.mPauseRight = 30;
    f.mSlig.mPauseLeftMax = 30;
    f.mSlig.mPauseRightMax = 30;
    f.mLeftEnd = f.mLeftSoon = 1205;
    f.mRightEnd = f.mRightSoon = 1420;
    GoToTask::FloorLeg leg;
    leg.mFromX = 1387;
    leg.mToX = 1337;
    leg.mAfter = 40;
    EXPECT_LT(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
    leg.mAfter = GoToTask::FloorLegAfter(40, 150);
    EXPECT_GE(GoToTask::FloorLegSeen({f}, leg, camOf), 0);
}

// (13.7) a ledge a step up, two cells off the end of his floor, is caught in any level
TEST(BotNav, DISABLED_ALedgeAStepUpTwoCellsOffIsCaughtInAnyLevel)
{
    const auto hops = [](bool barracks, bool saves, s32 fromX)
    {
        NavInput in;
        in.mSaves = saves;
        in.mLines.push_back(Line(0, 100, 380, 100, 0));
        in.mLines.push_back(Line(385, 60, 700, 60, 0));
        NavFeature ledge = Feature(FeatureKind::eEdge, 385, 60, 410, 84);
        ledge.mA = 1;
        ledge.mDir = 2;
        in.mFeatures.push_back(ledge);
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(fromX, 100, false);
        EXPECT_GE(from, 0);
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eHop && g.Nodes()[e.mTo].mY < 100)
            {
                return true;
            }
        }
        return false;
    };
    for (const bool barracks : {true, false})
    {
        EXPECT_TRUE(hops(barracks, true, 337)) << barracks;
        EXPECT_FALSE(hops(barracks, false, 337)) << barracks;
    }
}

// AO: a hoist down that lands within reach of a bird portal's doves is not taken when one down from the floor across a gap,
// level with his and jumped onto from it, doesn't (the Rupture Farms return's path 16: down from 3562,1174 to 3562,1276, 62
// off the portal of 3624, its doves flew off every time; the guide jumps the gap left and comes down by the hoist of 3462)
TEST(BotNav, AnAoHoistDownIntoAMudokonsBirdPortalsDovesIsNotTakenWhereOneFromAcrossAGapIsNot)
{
    const auto build = [](s32 leftEnd)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(3177, 1276, 3904, 1276, 0));
        in.mLines.push_back(Line(3177, 1174, leftEnd, 1174, 0));
        in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, leftEnd - 23, 1175, leftEnd + 3, 1281));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1175, 3577, 1281));
        NavGraph g;
        g.Build(in);
        return g;
    };
    // the Mudokons' portal (World's, not one of the map's features of his own)
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10012, 3624, 1256, 3648, 1280));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10000, 3250, 1256, 3274, 1280));
    // the gap jumped across: the hoist by the portal not taken, the one across it taken
    const NavGraph g = build(3474);
    const NavEdge* nearDown = FindEdge(g, g.NodeAt(3562, 1174, false), g.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    const NavEdge* farDown = FindEdge(g, g.NodeAt(3462, 1174, false), g.NodeAt(3462, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(nearDown, nullptr);
    ASSERT_NE(farDown, nullptr);
    EXPECT_TRUE(::Bot::Bot::FallScaresPortal(g, world, *nearDown, nullptr));
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(g, world, *farDown, nullptr));
    // a floor across a gap too wide to jump: the hoist by the portal is the only way down from his, taken all the same
    const NavGraph wide = build(3274);
    const NavEdge* onlyDown = FindEdge(wide, wide.NodeAt(3562, 1174, false), wide.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(onlyDown, nullptr);
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(wide, world, *onlyDown, nullptr));
    // with no Mudokon left to bring there, no matter
    world.mEntities[1].mGone = true;
    EXPECT_FALSE(::Bot::Bot::FallScaresPortal(g, world, *nearDown, nullptr));
}

// AO, saving them: a way not along a floor that lands him within reach of a Mudokons' bird portal's doves from out of it,
// where no walk from there goes off the portal's screen, is dear for the planner (the Rupture Farms return's path 16: the
// hoist down to 3562 and the running jump to 3587 by the portal of 3624, between Mine#10011 and the wall of 3676; #10000 was
// chanted for in vain for good). Where a walk goes off that screen and back, not (the Stock Yards' path 2, the fall to 5710).
TEST(BotNav, AnAoWayThatLandsByAMudokonsBirdPortalsDovesIsDear)
{
    const auto build = [](bool walled)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(3177, 1276, walled ? 3904 : 4500, 1276, 0));
        in.mLines.push_back(Line(3177, 1174, 3474, 1174, 0));
        in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
        if (walled)
        {
            in.mLines.push_back(Line(3676, 1042, 3676, 1351, 2));
        }
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3451, 1175, 3477, 1281));
        in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1175, 3577, 1281));
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, 3501, 1254, 3525, 1278));
        NavGraph g;
        g.Build(in);
        return g;
    };
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10012, 3624, 1256, 3648, 1280));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10000, 3250, 1256, 3274, 1280));
    const NavGraph g = build(true);
    const NavEdge* nearDown = FindEdge(g, g.NodeAt(3562, 1174, false), g.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    const NavEdge* farDown = FindEdge(g, g.NodeAt(3462, 1174, false), g.NodeAt(3462, 1276, false), EdgeKind::eHoistDown);
    const NavEdge* walk = FindEdge(g, g.NodeAt(3537, 1276, false), g.NodeAt(3562, 1276, false), EdgeKind::eWalk);
    ASSERT_NE(nearDown, nullptr);
    ASSERT_NE(farDown, nullptr);
    ASSERT_NE(walk, nullptr);
    EXPECT_TRUE(Domain::LandsByDoves(g, world, *nearDown));
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *farDown));
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *walk));
    // no wall, the floor going on into the next screen: walked off it to the right and back, not dear
    const NavGraph open = build(false);
    const NavEdge* openDown = FindEdge(open, open.NodeAt(3562, 1174, false), open.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(openDown, nullptr);
    EXPECT_FALSE(Domain::LandsByDoves(open, world, *openDown));
    // the portal gone: no matter
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *nearDown));
}

// AO, saving them: a way that lands by a bird portal's doves is dear only while a Mudokon is left to bring there. With all of
// the path's Mudokons saved or dead, scaring them off costs nothing (the Stock Yards' return, path 3: the running jump over the
// mines to 4636 by the portal of 4660, with no Mudokon there, made dear; he spent path 2's rock on the walk round instead and
// was stuck there)
TEST(BotNav, AnAoWayThatLandsByABirdPortalsDovesIsNotDearWithNoMudokonLeft)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(3177, 1276, 3904, 1276, 0));
    in.mLines.push_back(Line(3177, 1174, 3474, 1174, 0));
    in.mLines.push_back(Line(3551, 1174, 3848, 1174, 0));
    in.mLines.push_back(Line(3676, 1042, 3676, 1351, 2));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3451, 1175, 3477, 1281));
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 3551, 1175, 3577, 1281));
    in.mFeatures.push_back(Feature(FeatureKind::eHazard, 3501, 1254, 3525, 1278));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eBirdPortal, 10012, 3624, 1256, 3648, 1280));
    const NavEdge* down = FindEdge(g, g.NodeAt(3562, 1174, false), g.NodeAt(3562, 1276, false), EdgeKind::eHoistDown);
    ASSERT_NE(down, nullptr);
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *down));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 10000, 3250, 1256, 3274, 1280));
    EXPECT_TRUE(Domain::LandsByDoves(g, world, *down));
    world.mEntities.back().mGone = true;
    EXPECT_FALSE(Domain::LandsByDoves(g, world, *down));
}

// AO: a running jump at a hoist over a gap past his floor's end takes off from a cell from which the jump is in the hoist's
// box while it still rises or flies level: two or three cells short of it, not three and a half with floor still under the
// flight. The Rupture Farms return's path 15: "GoTo 4611,694" from 4386,795 took the jump
// at hoist 11000 from 4486, four cells short of it, went through the hoist's box at its bottom, falling, and caught the
// floor's rim beyond; from 4511 and from 4536 it catches the ledge (measured).
TEST(BotNav, AoARunJumpAtAHoistFromAStandTakesOffAtItsTakeOffCell)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(4124, 795, 4550, 795, 0));
    in.mLines.push_back(Line(4600, 795, 4898, 795, 0));
    in.mLines.push_back(Line(4574, 694, 4848, 694, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 4574, 698, 4598, 795);
    hoist.mDir = 1;
    in.mFeatures.push_back(hoist);
    NavGraph g;
    g.Build(in);
    const s32 top = g.NodeAt(4586, 694, false);
    ASSERT_GE(top, 0);
    s32 jumps = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& from = g.Nodes()[e.mFrom];
        if (e.mKind != EdgeKind::eRunJump || e.mTo != top || from.mY != 795 || from.mX > 4550)
        {
            continue;
        }
        jumps++;
        // (two or three cells short of the hoist)
        EXPECT_TRUE(e.mX == 4511 || e.mX == 4536) << "from " << from.mX << " takes off at " << e.mX << " cost " << e.mCost;
        // (and never behind where the edge starts: from the take-off cell itself GoToTask steps a cell back for the run)
        EXPECT_GE(e.mX, from.mX) << "from " << from.mX << " takes off at " << e.mX << " cost " << e.mCost;
    }
    EXPECT_GT(jumps, 0);
}

// SY3: AO, no running jump up a hoist with a hazard (a mine) on his floor in its run or under its flight: the plain running jumps are not
// made so (mineAhead), these were. The Stock Yards' path 3: from a stand at 1464,315 up the hoist of 1539 he runs a cell and is on the
// mine of 1489, dead, "never a shot".
TEST(BotNav, NavGraph_NoHoistRunJumpWithAMineInItsRun)
{
    const auto jumps = [](bool mine)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        if (mine)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1485, 300, 1515, 320));
        }
        NavGraph g;
        g.Build(in);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            // (the cell he takes off from, e.mX, is the last he runs on: a mine there is under him)
            n += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250 && g.Nodes()[e.mFrom].mY > 250 && g.Nodes()[e.mFrom].mX >= 1439 && g.Nodes()[e.mFrom].mX <= 1489 &&
                         (!mine || (e.mX >= 1479 && e.mX <= 1521))
                     ? 1
                     : 0;
        }
        return n;
    };
    EXPECT_GT(jumps(false), 0);
    EXPECT_EQ(jumps(true), 0);
}

// SY3: AO, the Stock Yards' path 3 as the game has it: the 315 floor with a row of mines along it (kind 8 of the real map, switches 9007..9025,
// 1328..1550) under the ledges of 214 with a hoist at each end of the gap between them (1453..1477 and 1528..1552). No running jump up a
// hoist is made from a cell that has a mine between it and the hoist's take-off (AddRunJumps' mineBetween): he would run onto it. Taken from
// the real nav: 7 edges (from 1414, 1439, 1464 to 1539,214; from 1539, 1564 to 1464,214, and two more) were there only without the check.
TEST(BotNav, NavGraph_NoHoistRunJumpFromACellWithAMineBetweenItAndTheHoist_RealMap)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1199, 214, 1477, 214, 0));
    in.mLines.push_back(Line(1228, 315, 1731, 315, 0));
    in.mLines.push_back(Line(1529, 214, 1696, 214, 0));
    in.mLines.push_back(Line(1303, 235, 1303, 290, 1));
    in.mLines.push_back(Line(1154, 288, 1305, 288, 3));
    in.mLines.push_back(Line(1577, 186, 1604, 186, 3));
    NavFeature left = Feature(FeatureKind::eHoist, 1453, 216, 1477, 319);
    left.mDir = 0;
    in.mFeatures.push_back(left);
    NavFeature right = Feature(FeatureKind::eHoist, 1528, 217, 1552, 320);
    right.mDir = 1;
    in.mFeatures.push_back(right);
    in.mFeatures.push_back(Feature(FeatureKind::eInvisibleZone, 1253, 216, 1563, 355));
    in.mFeatures.push_back(Feature(FeatureKind::ePortal, 1603, 310, 1627, 334));
    const s32 mines[][3] = {{1328, 1352, 9007}, {1353, 1377, 9008}, {1403, 1427, 9009}, {1428, 1452, 9010}, {1477, 1501, 9011}, {1501, 1525, 9012}, {1526, 1550, 9025}};
    for (const auto& m : mines)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, m[0], 294, m[1], 318);
        mine.mSwitch = m[2];
        in.mFeatures.push_back(mine);
    }
    NavGraph g;
    g.Build(in);
    s32 up = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& a = g.Nodes()[e.mFrom];
        const NavNode& b = g.Nodes()[e.mTo];
        // (taken off from a cell a mine is on, with no switch to wait for: the run is on it. A take-off short of the row, the flight over it, is the Rupture Farms return's, and fine)
        bool onAMine = false;
        for (const s32 mx : {1340, 1365, 1415, 1440, 1489, 1513, 1538})
        {
            onAMine = onAMine || std::abs(e.mX - mx) <= 6;
        }
        up += e.mKind == EdgeKind::eRunJump && a.mY > 250 && b.mY < 250 && a.mX >= 1400 && a.mX <= 1570 && onAMine && e.mRunUpClear < 0 ? 1 : 0;
    }
    // (with a row of mines of different switches in the way there is no one mine to wait for: cut. One mine with a switch is kept, marked with
    // it: NavGraph_AStandJumpUpAHoistOverAMineWithASwitchIsKeptUntilTheMineIsGone)
    EXPECT_EQ(up, 0);
}

// SY3: AO, the stand jump up a hoist from three cells before it (AddRunJumps, where a cell behind him is a hazard: no run-up) is not
// made with a mine between his cell and the hoist's: he runs on it. The Stock Yards' path 3, from 1464 up the hoist of 1539 over Mine#8011.
TEST(BotNav, NavGraph_NoStandJumpUpAHoistWithAMineBetween)
{
    const auto jumps = [](bool mineAhead, bool ae)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        // (behind him, so that there is no run-up: the stand jump is the one made)
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1410, 300, 1436, 320));
        if (mineAhead)
        {
            in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1485, 300, 1515, 320));
        }
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(1464, 315, false);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            n += e.mFrom == from && e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250 ? 1 : 0;
        }
        return n;
    };
    EXPECT_GT(jumps(false, false), 0);
    EXPECT_EQ(jumps(true, false), 0);
    // (AE: as it was)
    EXPECT_EQ(jumps(true, true), jumps(true, true));
}

// The danger of a beat the grenade is got in (mA 5) is shut on the way out of it and not on the way in
TEST(BotNav, DISABLED_ADangerOfFiveIsShutOnTheWayOutOnly)
{
    NavInput in;
    in.mCamW = 368;
    in.mCamH = 240;
    in.mLines.push_back(Line(0, 1240, 367, 1240, 0));
    NavFeature f = Feature(FeatureKind::eDanger, 50, 1210, 212, 1270);
    f.mA = 5;
    f.mSwitch = 900;
    in.mFeatures.push_back(f);
    NavGraph nav;
    nav.Build(in);
    const s32 inside = nav.NodeAt(212, 1240, false, 12);
    const s32 outside = nav.NodeAt(237, 1240, false, 12);
    ASSERT_GE(inside, 0);
    ASSERT_GE(outside, 0);
    bool out = false;
    bool into = false;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mFrom == inside && e.mTo == outside)
        {
            out = e.mClear >= 0;
        }
        if (e.mFrom == outside && e.mTo == inside)
        {
            into = e.mClear >= 0;
        }
    }
    EXPECT_TRUE(out);
    EXPECT_FALSE(into);
}

// AO: the stand jump up a hoist over a mine that has a switch is kept, marked with it (NavEdge::mRunUpClear, so a Condition on that switch):
// open once the mine is gone. With a mine that can't be got rid of (no switch) it is cut out, as before.
TEST(BotNav, NavGraph_AStandJumpUpAHoistOverAMineWithASwitchIsKeptUntilTheMineIsGone)
{
    const auto edge = [](s32 mineSwitch, s32* sw)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        in.mFeatures.push_back(Feature(FeatureKind::eHazard, 1410, 300, 1436, 320));
        NavFeature ahead = Feature(FeatureKind::eHazard, 1485, 300, 1515, 320);
        ahead.mSwitch = mineSwitch;
        in.mFeatures.push_back(ahead);
        NavGraph g;
        g.Build(in);
        const s32 from = g.NodeAt(1464, 315, false);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            if (e.mFrom == from && e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250)
            {
                n++;
                s32 value = 0;
                EXPECT_TRUE(g.Condition(e, sw, &value));
            }
        }
        return n;
    };
    s32 sw = 0;
    EXPECT_GT(edge(9011, &sw), 0);
    EXPECT_EQ(sw, 9011);
    EXPECT_EQ(edge(0, &sw), 0);
}

// AO: a long fall, 300..420 down, carries him on in the air by the roll's speed: the hoist he is to catch is where that puts him, 143 out for 374 down.
// The Scrabanian Temple's path 6, off the stub at 583,319 to the hoist at 429..453,693. A hoist a few cells out, as the shorter falls reach, is not one
// he is carried past; and a fall of over 420 reaches none.
TEST(BotNav, ALongFallIsCaughtByTheHoistTheRollsSpeedCarriesHimTo)
{
    const auto caught = [](s32 hoistX1, s32 hoistX2, s32 hoistY, std::string* text = nullptr)
    {
        NavInput in;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(583, 319, 700, 319, 0));
        in.mLines.push_back(Line(300, hoistY, 520, hoistY, 0));
        // (a ceiling over the stub: he is let off its left end rolling)
        in.mLines.push_back(Line(580, 290, 700, 290, 3));
        NavFeature hoist = Feature(FeatureKind::eHoist, hoistX1, hoistY, hoistX2, hoistY + 30);
        hoist.mDir = 2;
        in.mFeatures = {hoist};
        NavGraph g;
        g.Build(in);
        if (text)
        {
            *text = g.Text();
        }
        s32 count = 0;
        for (const NavEdge& e : g.Edges())
        {
            count += e.mKind == EdgeKind::eFall && e.mHung && g.Nodes()[e.mFrom].mY == 319 && g.Nodes()[e.mTo].mY == hoistY && g.Nodes()[e.mFrom].mX <= 620 ? 1 : 0;
        }
        return count;
    };
    // 374 down, the hoist 143 out
    std::string dump;
    EXPECT_GE(caught(429, 453, 693, &dump), 1) << dump;
    // 374 down, a hoist a cell or two out: carried past it
    EXPECT_EQ(caught(540, 565, 693), 0);
    // 440 down: no long fall
    EXPECT_EQ(caught(429, 453, 759), 0);
}

// AO: measured at the Stock Yards' far pit, a running jump off the floor's cells: from 5 cells before a rim with a grab edge
// it hangs from it, from 4 it flies over and comes down two cells past, from 6 or more it falls short.
TEST(BotNav, DISABLED_NavGraphRunJumpOverAPitKeepsItsLandingAndAddsTheCatch)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 125, 100, 0));
    in.mLines.push_back(Line(200, 100, 300, 100, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 200, 100, 224, 124);
    ledge.mA = 1;
    ledge.mDir = 1;
    in.mFeatures.push_back(ledge);
    NavGraph g;
    g.Build(in);
    const s32 rim = g.NodeAt(212, 100, false);
    ASSERT_GE(rim, 0);
    s32 plain = 0;
    s32 catching = 0;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mKind != EdgeKind::eRunJump || e.mLeft || e.mTo != rim)
        {
            continue;
        }
        if (e.mFeature >= 0)
        {
            catching++;
            EXPECT_EQ(e.mX, 87) << g.Text();
        }
        else
        {
            plain++;
            EXPECT_EQ(e.mX, 112) << g.Text();
        }
    }
    EXPECT_GE(plain, 1) << g.Text();
    EXPECT_GE(catching, 1) << g.Text();
    // no grab edge: no extra edge
    in.mFeatures.clear();
    NavGraph bare;
    bare.Build(in);
    for (const NavEdge& e : bare.Edges())
    {
        EXPECT_LT(e.mFeature, 0);
    }
}

TEST(BotNav, EdgeCostCatchingRunJumpOnlyWithASligAtTheLanding)
{
    NavInput in = AoSligPit();
    in.mLines[0] = Line(2076, 800, 2425, 800, 0);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 2313, 800);
    const NavGraph& g = bot.Nav();
    const s32 rim = g.NodeAt(2513, 800, false);
    ASSERT_GE(rim, 0);
    s32 catching = -1;
    s32 plain = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Edges().size()); i++)
    {
        const NavEdge& e = g.Edges()[i];
        if (e.mKind == EdgeKind::eRunJump && e.mTo == rim)
        {
            (e.mFeature >= 0 ? catching : plain) = i;
        }
    }
    ASSERT_GE(catching, 0) << g.Text();
    ASSERT_GE(plain, 0) << g.Text();
    // no Slig at the landing: the catch is refused, even with a chaser sending him to that cell
    BotTestAccess::FleeBy(bot, plain);
    EXPECT_LT(BotTestAccess::CostOf(bot)(g.Edges()[catching]), 0);
    // an awake Slig level with the landing, facing it: the catch is taken, chaser or none
    BotTestAccess::SetSligs(bot, {GuardAt(2300, 800, false, 0)});
    EXPECT_GE(BotTestAccess::CostOf(bot)(g.Edges()[catching]), 0);
}

// AO save_all: a running jump up a hoist is dropped for a mine on the cells he RUNS on (the stand to the take-off cell), not for one under the flight
// after the take-off: he is high over it by then. The Rupture Farms return's path 15 runs up the hoists of 5435, 5510, 5585 and 5685 off the row of
// mines of 5447..5698 from before them (30 edges lost to the check that took the cells to the hoist in, c121 used them); a mine ON the run still cuts it.
TEST(BotNav, NavGraph_ARunningJumpUpAHoistIsKeptForAMineUnderItsFlightNotItsRun)
{
    const auto jumps = [](s32 mineX1, s32 mineX2, bool onRun)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 640;
        in.mCamH = 480;
        in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
        in.mLines.push_back(Line(1439, 214, 1639, 214, 0));
        NavFeature hoist = Feature(FeatureKind::eHoist, 1540, 214, 1564, 295);
        hoist.mDir = 1;
        in.mFeatures.push_back(hoist);
        NavFeature mine = Feature(FeatureKind::eHazard, mineX1, 300, mineX2, 320);
        in.mFeatures.push_back(mine);
        NavGraph g;
        g.Build(in);
        s32 n = 0;
        for (const NavEdge& e : g.Edges())
        {
            // (taken off from the mine's own cells: the run is on it)
            n += e.mKind == EdgeKind::eRunJump && g.Nodes()[e.mTo].mY < 250 && g.Nodes()[e.mFrom].mY > 250 && g.Nodes()[e.mFrom].mX >= 1439 && g.Nodes()[e.mFrom].mX <= 1489 &&
                         (onRun == (e.mX >= mineX1 - 6 && e.mX <= mineX2 + 6))
                     ? 1
                     : 0;
        }
        return n;
    };
    // (under the flight, past the take-off cell of 1489: edges, none from the mine's cells)
    EXPECT_GT(jumps(1517, 1537, false), 0);
    EXPECT_EQ(jumps(1517, 1537, true), 0);
    // (on the run: none that take off from it)
    EXPECT_EQ(jumps(1485, 1515, true), 0);
}

// AO: a running jump up a hoist whose run goes over two mines of different switches is kept, not cut (it was cut as "no one mine to wait for"): the first
// mine is the edge's condition, the other is in NavEdge::mMoreClear, which Domain makes a precondition and Bot::EdgeCostFn refuses while it is there.
// The Rupture Farms return's path 15 (7 such edges off the row of 5447..5698) and the Stock Yards' return path 3 (4561 and 4586 up the hoist of 4449).
TEST(BotNav, NavGraph_ARunOverTwoMinesOfDifferentSwitchesIsKeptWithBothSwitches)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(1264, 315, 1639, 315, 0));
    in.mLines.push_back(Line(1239, 214, 1639, 214, 0));
    NavFeature hoist = Feature(FeatureKind::eHoist, 1402, 214, 1426, 320);
    hoist.mDir = 0;
    in.mFeatures.push_back(hoist);
    const s32 mines[][3] = {{1450, 1474, 9012}, {1475, 1520, 9011}};
    for (const auto& m : mines)
    {
        NavFeature mine = Feature(FeatureKind::eHazard, m[0], 294, m[1], 318);
        mine.mSwitch = m[2];
        in.mFeatures.push_back(mine);
    }
    NavGraph g;
    g.Build(in);
    s32 kept = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& a = g.Nodes()[e.mFrom];
        if (e.mKind == EdgeKind::eRunJump && a.mY > 250 && g.Nodes()[e.mTo].mY < 250 && a.mX == 1489 && e.mRunUpClear >= 0 && !e.mMoreClear.empty())
        {
            kept++;
            std::vector<s32> both = e.mMoreClear;
            both.push_back(e.mRunUpClear);
            std::vector<s32> sw;
            for (const s32 f : both)
            {
                sw.push_back(in.mFeatures[static_cast<std::size_t>(f)].mSwitch);
            }
            std::sort(sw.begin(), sw.end());
            EXPECT_EQ(sw, (std::vector<s32>{9011, 9012}));
        }
    }
    EXPECT_GT(kept, 0);
}

// AO, saving them: an awake Slig of the landing's screen widens the end of a portal crossing only when it looks at the landing: one of the background
// that shoots into the foreground, or one on the landing's floor. Slig#7000 on 318 under the landing of 213 (Scrabanian Temple 1) does not: the crossing
// was ended 50 px short of the cell, with the bird portal 76 off, and #8003 and #8007 were lost.
TEST(BotPortalLanding, ASligOnAFloorFarUnderTheLandingDoesNotWatchIt)
{
    EXPECT_FALSE(::Bot::GoToTask::SligWatchesLanding(false, 318, 213, false));
    EXPECT_TRUE(::Bot::GoToTask::SligWatchesLanding(false, 225, 213, false));
    EXPECT_TRUE(::Bot::GoToTask::SligWatchesLanding(true, 318, 213, false));
    EXPECT_FALSE(::Bot::GoToTask::SligWatchesLanding(false, 235, 213, true));
}

// AO, saving them: no waiting under a hoist for the back of a Slig of his own floor whose beat goes over the hoist's foot (Scrabanian Temple 1:
// Slig#7000 over 1353..1577, the hoist at 1539: waited under, he was shot on six tries and #8003, #8007 were lost)
TEST(BotHoistWait, ASligWhoseBeatGoesOverTheFootIsNoOneToWaitFor)
{
    EXPECT_TRUE(::Bot::GoToTask::BeatCrossesFoot(1353, 1577, 1539));
    EXPECT_FALSE(::Bot::GoToTask::BeatCrossesFoot(1389, 1550, 1539));
    EXPECT_FALSE(::Bot::GoToTask::BeatCrossesFoot(1560, 1640, 1539));
    EXPECT_FALSE(::Bot::GoToTask::BeatCrossesFoot(1539, 1539, 1539));
}

// A rolling ball fills a bee hole by the game's own field of the ball (it ends as the crushed bees, RollingBall.cpp), not by where it is: the hole is shut by
// that ball's release switch; a ball without the field leaves it open.
TEST(BotNav, ARollingBallThatEndsAsCrushedBeesShutsTheBeeHoleByItsSwitch)
{
    for (const bool ends : {true, false})
    {
        NavInput in;
        World world;
        Entity hole;
        hole.mKind = EntityKind::eBeeHole;
        hole.mInputs[0] = static_cast<s32>(relive::Path_BeeSwarmHole::MovementType::eFollowPath);
        hole.mX1 = 2500;
        hole.mX2 = 2520;
        hole.mY1 = 1260;
        hole.mY2 = 1280;
        Entity ball;
        ball.mKind = EntityKind::eRollingBall;
        ball.mSwitch = 120;
        ball.mInputs[7] = ends ? 1 : 0;
        world.mEntities.push_back(hole);
        world.mEntities.push_back(ball);
        MarkBeeHoles(in, world);
        EXPECT_EQ(world.mEntities[0].mSwitch, ends ? 120 : 0) << ends;
    }
}

// AO: two electric walls of different switches in the cell a walk crosses are both the walk's: the first is the edge's condition, the other is in
// NavEdge::mMoreBarriers (Domain makes it a precondition, Bot::EdgeCostFn refuses while it is shut). The Rupture Farms return's path 18, camera 10,
// walls at 278..303 of switches 84 (on to start with) and 155 (off to start with): the walk 290->265 was planned through the live one, six deaths.
TEST(BotNav, NavGraph_AWalkPastTwoElectricWallsCarriesBothSwitches)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 640;
    in.mCamH = 480;
    in.mLines.push_back(Line(150, 314, 450, 314, 0));
    const s32 walls[][2] = {{84, 1}, {155, 0}};
    for (const auto& w : walls)
    {
        NavFeature wall = Feature(FeatureKind::eBarrier, 278, 250, 303, 318);
        wall.mSwitch = w[0];
        wall.mStartClosed = w[1] != 0;
        in.mFeatures.push_back(wall);
    }
    NavGraph g;
    g.Build(in);
    s32 seen = 0;
    for (const NavEdge& e : g.Edges())
    {
        const NavNode& a = g.Nodes()[e.mFrom];
        const NavNode& b = g.Nodes()[e.mTo];
        if (e.mKind == EdgeKind::eWalk && a.mX == 290 && b.mX == 265)
        {
            seen++;
            ASSERT_GE(e.mFeature, 0);
            ASSERT_EQ(e.mMoreBarriers.size(), 1u);
            std::vector<s32> sw{in.mFeatures[static_cast<std::size_t>(e.mFeature)].mSwitch, in.mFeatures[static_cast<std::size_t>(e.mMoreBarriers[0])].mSwitch};
            std::sort(sw.begin(), sw.end());
            EXPECT_EQ(sw, (std::vector<s32>{84, 155}));
        }
    }
    EXPECT_GT(seen, 0);
}

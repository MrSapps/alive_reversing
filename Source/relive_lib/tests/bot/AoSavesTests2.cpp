#include "../BotTestsShared.hpp"

// AO save_all: a Mudokon given up on in a path is not a goal again; AE and `any` as they were
TEST(BotAoSaves, AMudokonGivenUpAfterAStuckIsNotAGoalAgain)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    const Entity given = MakeEntity(EntityKind::eMudokon, 9006, 300, 60, 324, 100);
    const Entity other = MakeEntity(EntityKind::eMudokon, 10007, 330, 60, 354, 100);
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 300, 100);
    BotTestAccess::GiveUpGoal(bot, 9006);
    EXPECT_TRUE(BotTestAccess::SaveGoalSkipped(bot, given));
    EXPECT_FALSE(BotTestAccess::SaveGoalSkipped(bot, other));
    ::Bot::Bot any;
    BotTestAccess::Set(any, in, false, 300, 100);
    BotTestAccess::GiveUpGoal(any, 9006);
    EXPECT_FALSE(BotTestAccess::SaveGoalSkipped(any, given));
    NavInput ae = in;
    ::Bot::Bot aeBot;
    BotTestAccess::Set(aeBot, ae, true, 300, 100);
    BotTestAccess::GiveUpGoal(aeBot, 9006);
    EXPECT_TRUE(BotTestAccess::SaveGoalSkipped(aeBot, given));
}

// AO save_all: into a hub again with one more rescued is a change, not back and forth; with nothing risen it is the same
TEST(BotAoSaves, IntoAHubAgainAfterARescueIsNotBackAndForth)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    const auto seen = [&in](bool saves, s32 rescued, s32 killed)
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, saves, 300, 100);
        BotTestAccess::TheWorld(bot).mRescued = rescued;
        BotTestAccess::TheWorld(bot).mKilled = killed;
        return BotTestAccess::PathEntrySeen(bot);
    };
    EXPECT_EQ(seen(true, 1, 0), seen(true, 1, 0));
    EXPECT_NE(seen(true, 1, 0), seen(true, 2, 0));
    EXPECT_NE(seen(true, 1, 0), seen(true, 1, 1));
    // `any`: as today
    EXPECT_EQ(seen(false, 1, 0), seen(false, 2, 1));
}

// AO save_all: a Mudokon that can't be had says what its rescue needs, once
TEST(BotAoSaves, ACantBeHadMudokonLogsWhatItsRescueNeeds)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 300, 100);
        const std::string log = BotTestAccess::CantBeHadDiag(bot, "Save Mudokon#4002", GoalId{GoalKind::eSaveMud, 4002});
        EXPECT_NE(log.find("(diag) no usable action rescues Mudokon#4002"), std::string::npos) << log;
        EXPECT_EQ(log.find("(diag)"), log.rfind("(diag)")) << log;
    }
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, false, 300, 100);
        EXPECT_EQ(BotTestAccess::CantBeHadDiag(bot, "Save Mudokon#4002", GoalId{GoalKind::eSaveMud, 4002}).find("(diag)"), std::string::npos);
    }
}

// AO save_all: a rescue whose cheapest plan leaves no way out is planned with the way out in its goal: what the way out
// needs is done on the way
TEST(BotAoSaves, ARescueWithNoWayOutAfterIsPlannedWithTheWayOutInAo)
{
    // The cheap rescue shuts the gate the way out goes through; the dear one, after the lever, leaves it open
    const u32 kMud = 100;
    const u32 kGate = 101;
    const std::vector<Goap::Action> actions = {
        Act("rescue by the short way", {}, {{kMud, 1}, {kGate, 0}}, 10),
        Act("pull lever", {}, {{5, 1}}, 5),
        Act("rescue after the lever", {{5, 1}}, {{kMud, 1}}, 20),
        Act("exit", {{kGate, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(kGate, 1);
    const Goap::Plan plain = Goap::Planner::Find(start, {{kMud, 1}}, actions);
    ASSERT_TRUE(plain.mFound);
    EXPECT_FALSE(Goap::Planner::Find(Goap::Planner::Apply(start, plain, actions), {{Key::kExited, 1}}, actions).mFound);
    const Goap::Plan with = BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, actions);
    ASSERT_TRUE(with.mFound);
    EXPECT_EQ(with.mSteps.size(), 2u);
    EXPECT_TRUE(Goap::Planner::Find(Goap::Planner::Apply(start, with, actions), {{Key::kExited, 1}}, actions).mFound);
    // No way out whatever is done: not a plan
    const std::vector<Goap::Action> none = {Act("rescue", {}, {{kMud, 1}, {kGate, 0}}, 10), Act("exit", {{kGate, 2}}, {{Key::kExited, 1}}, 1)};
    EXPECT_FALSE(BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, none).mFound);
}

// AO save_all: a rescue down a drop whose way back up needs a Slig dead is planned with the kill first, as a goal of its own
TEST(BotAoSaves, ARescueWhoseWayOutNeedsAKillIsPlannedWithTheKillFirst)
{
    const u32 kMud = 100;
    const u32 kSligDead = 101;
    // Region 1 is up, 2 is down; the way up needs the Slig dead, and the kill can only be done from up
    const std::vector<Goap::Action> actions = {
        Act("down", {{Key::kRegion, 1}}, {{Key::kRegion, 2}}, 1),
        Act("kill the Slig", {{Key::kRegion, 1}}, {{kSligDead, 1}}, 30),
        Act("up", {{Key::kRegion, 2}, {kSligDead, 1}}, {{Key::kRegion, 1}}, 1),
        Act("rescue", {{Key::kRegion, 2}}, {{kMud, 1}}, 5),
        Act("exit", {{Key::kRegion, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(Key::kRegion, 1);
    const Goap::Plan plain = Goap::Planner::Find(start, {{kMud, 1}}, actions);
    ASSERT_TRUE(plain.mFound);
    EXPECT_FALSE(Goap::Planner::Find(Goap::Planner::Apply(start, plain, actions), {{Key::kExited, 1}}, actions).mFound);
    const Goap::Plan staged = BotTestAccess::PlanLackedFirst(start, {{kMud, 1}}, plain, actions);
    ASSERT_TRUE(staged.mFound);
    ASSERT_EQ(staged.mSteps.size(), 3u);
    EXPECT_EQ(actions[static_cast<std::size_t>(staged.mSteps[0])].mName, "kill the Slig");
    EXPECT_TRUE(Goap::Planner::Apply(start, staged, actions).HasAll({{kMud, 1}, {kSligDead, 1}}));
    EXPECT_TRUE(Goap::Planner::Find(Goap::Planner::Apply(start, staged, actions), {{Key::kExited, 1}}, actions).mFound);
    // The kill can't be had at all: no plan in stages
    std::vector<Goap::Action> nokill = actions;
    nokill.erase(nokill.begin() + 1);
    const Goap::Plan plain2 = Goap::Planner::Find(start, {{kMud, 1}}, nokill);
    ASSERT_TRUE(plain2.mFound);
    EXPECT_FALSE(BotTestAccess::PlanLackedFirst(start, {{kMud, 1}}, plain2, nokill).mFound);
}

// And the way out comes after the rescue in that plan: leaving first is no way out after it
TEST(BotAoSaves, TheWayOutPlannedWithARescueIsNotTakenBeforeIt)
{
    const u32 kMud = 100;
    const u32 kGate = 101;
    // The rescue shuts the gate the only exit needs: leaving first and "rescuing" after is the one plan that has both facts
    const std::vector<Goap::Action> actions = {
        Act("rescue", {}, {{kMud, 1}, {kGate, 0}}, 10),
        Act("exit", {{kGate, 1}}, {{Key::kExited, 1}}, 1),
    };
    Goap::State start;
    start.Set(kGate, 1);
    const Goap::Plan naive = Goap::Planner::Find(start, {{kMud, 1}, {Key::kExited, 1}}, actions);
    ASSERT_TRUE(naive.mFound);
    EXPECT_EQ(actions[static_cast<std::size_t>(naive.mSteps[0])].mName, "exit");
    EXPECT_FALSE(BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, actions).mFound);
    // With a lever that opens the gate again, the plan is the rescue, and the lever and the exit are for after
    std::vector<Goap::Action> more = actions;
    more.push_back(Act("open the gate again", {{kMud, 1}}, {{kGate, 1}}, 5));
    const Goap::Plan with = BotTestAccess::PlanWithWayOut(start, {{kMud, 1}}, more);
    ASSERT_TRUE(with.mFound);
    ASSERT_EQ(with.mSteps.size(), 1u);
    EXPECT_EQ(more[static_cast<std::size_t>(with.mSteps[0])].mName, "rescue");
}

// AO save_all: down in front of a Slig that faces the landing is waited for; one that never turned in the wait is no plain
// way down any more: only with it dead, taken over from above
TEST(BotAoSaves, DISABLED_ASligThatNeverTurnsFromTheLandingIsTakenOverFromAbove)
{
    // The ways down onto the lower floor: plain (no Slig dead in its needs) and with the Slig dead
    const auto ways = [](bool isAe, bool neverTurns, s32& plain, s32& dead)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 100, 400, 100, 0));
        in.mLines.push_back(Line(240, 200, 610, 200, 0));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eSlig, 7000, 540, 160, 565, 200));
        SligAt slig;
        slig.mId = 7000;
        slig.mX = 552;
        slig.mY = 200;
        slig.mFacingLeft = true;
        world.mSligs.push_back(slig);
        if (neverTurns)
        {
            world.mSligNeverTurns.insert(7000);
        }
        const s32 abe = g.NodeAt(300, 100, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        plain = 0;
        dead = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Cross fall") != 0)
            {
                continue;
            }
            const bool needsDead = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}) != a.mPre.end();
            (needsDead ? dead : plain)++;
        }
    };
    s32 plain = 0;
    s32 dead = 0;
    ways(false, false, plain, dead);
    EXPECT_GT(plain, 0);
    ways(false, true, plain, dead);
    EXPECT_EQ(plain, 0);
    EXPECT_GT(dead, 0);
    // AE: as it was
    ways(true, true, plain, dead);
    EXPECT_GT(plain, 0);
}

// ... and whichever way it looks at the moment: it turns now and then
TEST(BotAoSaves, ASligThatNeverTurnsIsTakenToFaceTheLandingWhicheverWayItLooks)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 400, 100, 0));
    in.mLines.push_back(Line(240, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    SligAt slig;
    slig.mId = 7000;
    slig.mX = 552;
    slig.mY = 200;
    slig.mFacingLeft = false;
    world.mSligs.push_back(slig);
    const s32 from = g.NodeAt(380, 100, false);
    ASSERT_GE(from, 0);
    bool onceFacing = false;
    bool neverFacing = false;
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom != from || e.mKind != EdgeKind::eFall)
        {
            continue;
        }
        onceFacing = onceFacing || Domain::LandsBySlig(g, world, e);
    }
    world.mSligNeverTurns.insert(7000);
    for (const NavEdge& e : g.Edges())
    {
        if (e.mFrom == from && e.mKind == EdgeKind::eFall)
        {
            neverFacing = neverFacing || Domain::LandsBySlig(g, world, e);
        }
    }
    EXPECT_FALSE(onceFacing);
    EXPECT_TRUE(neverFacing);
}

// AO save_all: in over a screen's edge in front of an awake Slig of the map placed facing that edge: only with it dead
TEST(BotAoSaves, InOverAScreensEdgeInFrontOfASligPlacedFacingItIsOnlyWithItDead)
{
    // The walks in from the right screen onto the left one: plain (no Slig dead in its needs) and with the Slig dead
    const auto ways = [](bool saves, bool facesEdge, s32& plain, s32& dead, bool chases = false)
    {
        NavInput in;
        in.mSaves = saves;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(240, 213, 1639, 213, 0));
        NavGraph g;
        g.Build(in);
        World world;
        Entity slig = MakeEntity(EntityKind::eSlig, 7000, 437, 173, 462, 213);
        slig.mOp = facesEdge ? 0 : 1;
        slig.mInputs[1] = chases ? 1 : 0;
        world.mEntities.push_back(slig);
        const s32 abe = g.NodeAt(1500, 213, false);
        EXPECT_GE(abe, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, saves);
        plain = 0;
        dead = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName.find("Cross walk 1") != 0)
            {
                continue;
            }
            const bool needsDead = std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::Mud(7000), 2}) != a.mPre.end();
            (needsDead ? dead : plain)++;
        }
    };
    s32 plain = 0;
    s32 dead = 0;
    ways(true, true, plain, dead);
    EXPECT_EQ(plain, 0);
    EXPECT_GT(dead, 0);
    // (with its back to that edge: no Slig to mind, one region)
    ways(true, false, plain, dead);
    EXPECT_EQ(dead, 0);
    // (not saving them: as it was, dearly)
    ways(false, true, plain, dead);
    EXPECT_GT(plain, 0);
    // (one that comes after him once it has seen him: that walk in is what lures it, Paramonian Temple's path 1, Slig#3001)
    ways(true, true, plain, dead, true);
    EXPECT_GT(plain, 0);
}

// AO save_all: a half scale portal that lets him out at full scale on a floor of its path's screens is a way through, not a way out
TEST(BotAoSaves, HalfScalePortalWithFullScaleExitIsAWayThroughInAo)
{
    const auto build = [](bool isAe, bool saves, NavGraph& g)
    {
        NavInput in;
        in.mSaves = saves;
        in.mCamW = 1024;
        in.mCamH = 480;
        in.mLines.push_back(Line(250, 100, 420, 100, 4));
        in.mLines.push_back(Line(1300, 100, 1500, 100, 0));
        NavFeature portal = Feature(FeatureKind::ePortal, 400, 70, 414, 100);
        portal.mDir = 0;
        portal.mHalf = true;
        portal.mSwitch = 1;
        portal.mCamera = 0;
        portal.mDestCamera = 1;
        in.mFeatures.push_back(portal);
        NavFeature out = Feature(FeatureKind::ePortalExit, 1350, 60, 1375, 100);
        out.mCamera = 1;
        in.mFeatures.push_back(out);
        g.Build(in);
    };
    // Saving them: an edge through the portal onto the exit's floor, and no way out of the path
    NavGraph g;
    build(false, true, g);
    const s32 to = g.NodeAt(1362, 100, false);
    ASSERT_GE(to, 0);
    bool through = false;
    for (std::size_t n = 0; n < g.Nodes().size(); n++)
    {
        through = through || FindEdge(g, static_cast<s32>(n), to, EdgeKind::ePortal) != nullptr;
    }
    EXPECT_TRUE(through);
    EXPECT_TRUE(g.Exits().empty());
    // `any`: no edge, a way out as before
    NavGraph any;
    build(false, false, any);
    const s32 anyTo = any.NodeAt(1362, 100, false);
    bool anyThrough = false;
    for (std::size_t n = 0; n < any.Nodes().size() && anyTo >= 0; n++)
    {
        anyThrough = anyThrough || FindEdge(any, static_cast<s32>(n), anyTo, EdgeKind::ePortal) != nullptr;
    }
    EXPECT_FALSE(anyThrough);
    EXPECT_FALSE(any.Exits().empty());
}

// AO save_all: what he died at in every try, sweeps and all, is ruled out in the path for good, once
TEST(BotAoSaves, DISABLED_DeadAtEveryMomentRulesTheActionOut)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(240, 100, 600, 100, 0));
    const std::string action = "Lure Slig#3004 off its screen from 1514,1176";
    {
        ::Bot::Bot bot;
        BotTestAccess::Set(bot, in, true, 300, 100);
        // With no task or no save to go back to: nothing to rule out, the end as before
        ::Bot::Bot noTask;
        BotTestAccess::Set(noTask, in, true, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(noTask, action, false, true));
        ::Bot::Bot noSave;
        BotTestAccess::Set(noSave, in, true, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(noSave, action, true, false));
        EXPECT_FALSE(BotTestAccess::RuledOut(noSave, action));
        EXPECT_TRUE(BotTestAccess::RuleOut(bot, action, true, true));
        EXPECT_TRUE(BotTestAccess::RuledOut(bot, action));
        EXPECT_EQ(BotTestAccess::FailedCount(bot, action), 2);
        // Once: the second time it is out already, and that is the end
        EXPECT_FALSE(BotTestAccess::RuleOut(bot, action, true, true));
    }
    {
        // `any` and AE keep the old end
        ::Bot::Bot any;
        BotTestAccess::Set(any, in, false, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(any, action, true, true));
        NavInput ae = in;
        ::Bot::Bot aeBot;
        BotTestAccess::Set(aeBot, ae, true, 300, 100);
        EXPECT_FALSE(BotTestAccess::RuleOut(aeBot, action, true, true));
    }
}

// AO save_all: an action left alone for failing from one spot is gone for anyway when it is the only one that gives what it gives
TEST(BotAoSaves, TheOnlyWayToAnErrandIsGoneForAnyway)
{
    const u32 kSwitch = 207;
    const Goap::Action lever = Act("Use Lever#1005 sw207 on", {{Key::kRegion, 11}}, {{Key::Switch(static_cast<s32>(kSwitch)), 1}});
    const Goap::Action other = Act("Open the door by a Slig", {{Key::kRegion, 3}}, {{Key::Switch(static_cast<s32>(kSwitch)), 1}});
    const Goap::Action unrelated = Act("Cross a floor", {{Key::kRegion, 3}}, {{Key::kRegion, 4}});
    // The only giver: not given by another, so it is gone for once more
    EXPECT_FALSE(BotTestAccess::GivenByAnother({lever, unrelated}, lever));
    // With another giver of the same switch: left to that one
    EXPECT_TRUE(BotTestAccess::GivenByAnother({lever, other, unrelated}, lever));
    // A move between regions alone is no giver
    EXPECT_FALSE(BotTestAccess::GivenByAnother({unrelated}, lever));
}

// ---- AO save_all: the helpers of rounds 2 to 4 ----

// T3a, S: a lure runs off as the Slig comes to a stop at the end of its walk away from the way he runs: not when it has stood there a
// while (it is about to turn), and the end is the one it was seen to turn at, which a woken Slig's may be well short of its beat's
TEST(BotAoSaves, LureNotDroppedBesideTheSligsTurningEnd)
{
    // He runs left; the Slig faces right, away; beat 1289..1539, seen to walk all of it
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, true, 1539, 1289, 1539, 1289, 1539, 2));
    // Stood there a while: about to turn round
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 1539, 1289, 1539, 1289, 1539, 40));
    // Not at that end: stood facing right at the other one it has just turned to face the landing
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 1289, 1289, 1539, 1289, 1539, 2));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 1430, 1289, 1539, 1289, 1539, 2));
    // A woken Slig that walks 4386..4436 of a beat of 4373..4471: the end it turns at
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, true, 4436, 4373, 4471, 4386, 4436, 0));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 4386, 4373, 4471, 4386, 4436, 0));
    // Not seen to walk yet: no moment, but for one with no beat at all
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, true, 4436, 4373, 4471, 4436, 4436, 0));
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, true, 1500, 0, 0, 1500, 1500, 0));
    // The other way
    EXPECT_TRUE(LureSligTask::ClearToRunOff(true, false, 1289, 1289, 1539, 1289, 1539, 4));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(true, false, 1539, 1289, 1539, 1289, 1539, 4));
    // `any` and AE keep the end-of-beat rule, whatever was seen
    EXPECT_TRUE(LureSligTask::ClearToRunOff(false, true, 1539, 1289, 1539));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(false, true, 1400, 1289, 1539));
    EXPECT_FALSE(LureSligTask::ClearToRunOff(false, true, 4436, 4373, 4471, 4386, 4436, 0));
    EXPECT_TRUE(LureSligTask::ClearToRunOff(false, true, 1500, 0, 0));
}

// S: the Slig lured comes after him late: it is drawn off once it is seen off its screen, on his floor, behind him
// L2: the follower that stops off the lift's end is brought on from the platform's far end, in AO anywhere
TEST(BotAoSaves, AFollowerOffTheLiftsEndIsCalledOnFromItsFarEnd)
{
    EXPECT_TRUE(GoToTask::StepsToTheLiftsFarEnd(true));
    EXPECT_FALSE(GoToTask::StepsToTheLiftsFarEnd(false));
    // RuptureFarms' path 15: the lift of 9670..9744,313, the follower stopped at 9656: from 9730 its stop two cells off is 9680
    LiftAt lift;
    lift.mX1 = 9670;
    lift.mX2 = 9744;
    lift.mY = 313;
    Entity mud;
    mud.mKind = EntityKind::eMudokon;
    mud.mLive = true;
    mud.mFollowing = true;
    mud.mLiveX = 9656;
    mud.mLiveY = 313;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, false), 9730);
    mud.mLiveX = 9681;
    EXPECT_EQ(GoToTask::OffLiftFarEnd(mud, lift, false), 0);
}

// K6: a path come into a third time with nothing changed has the ways its flying mines left no time for tried again
TEST(BotAoSaves, AThirdEntryTriesTheWaysTheFlyingMinesShutAgain)
{
    EXPECT_FALSE(BotTestAccess::ReentryForgivesMineBlocks(true, 2));
    EXPECT_TRUE(BotTestAccess::ReentryForgivesMineBlocks(true, 3));
    // Before the 4th entry, which is the end
    EXPECT_LT(3, BotTestAccess::PathEntryLimit(true));
    EXPECT_FALSE(BotTestAccess::ReentryForgivesMineBlocks(false, 3));
}

// AO: the moving bombs a grenade can get are blown up first before a rescue too, not only before the door's errand (the
// Rupture Farms return's path 5: Mudokon#2010 is over the gap a moving bomb flies in, and the jumps timed past it killed him)
TEST(BotAoSaves, TheMovingBombsAreBlownUpFirstBeforeARescueToo)
{
    EXPECT_TRUE(BotTestAccess::MovingBombsFirstFor( "Save Mudokon#2010", GoalId{GoalKind::eSaveMud, 2010}));
    EXPECT_TRUE(BotTestAccess::MovingBombsFirstFor( "Set switch 138 for a door of another path", GoalId{GoalKind::eSetSwitch, 138}));
    EXPECT_FALSE(BotTestAccess::MovingBombsFirstFor( "Leave the path", GoalId{GoalKind::eLeavePath, 0}));
}

// K8: put back to a save with a blank memory, the paths he has been in are still known as been in (AO as AE)
// RuptureFarms' path 16, seeds 3 and 4: the way out planned after a missed grenade left the rescues no plan was kept on from the
// save before the throw, and three Mudokons were left behind
TEST(BotAoSaves, AWayOutPlannedAfterTheSaveWithRescuesUnplannedIsThoughtOutAgainThere)
{
    EXPECT_TRUE(BotTestAccess::KeptWayOutStale(true, true, 4456, 4166));
    // made before the save: it held there too
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(true, true, 4100, 4166));
    // no rescue was left unplanned for it
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(true, false, 4456, 4166));
    EXPECT_FALSE(BotTestAccess::KeptWayOutStale(false, true, 4456, 4166));
}

TEST(BotAoSaves, ThePathsBeenInAreKeptOverASaveWithABlankMemory)
{
    EXPECT_TRUE(BotTestAccess::KeepsPathsBeenOverABlankSave(true, false));
    // A save that holds its own memory puts that back
    EXPECT_FALSE(BotTestAccess::KeepsPathsBeenOverABlankSave(true, true));
    EXPECT_FALSE(BotTestAccess::KeepsPathsBeenOverABlankSave(false, false));
}

// K6b: a third entry with nothing changed lets go of what was "left until something does" in that path, and only there
TEST(BotAoSaves, AThirdEntryTriesWhatWasLeftUntilSomethingChanges)
{
    const std::pair<s32, std::size_t> r = BotTestAccess::ForgetSpotFails();
    EXPECT_EQ(r.first, 2);
    EXPECT_EQ(r.second, 1u);
    EXPECT_TRUE(BotTestAccess::ReentryForgivesMineBlocks(true, 3));
}

// A step of a plan the reflex off a floor (a Slig's, a Slog's) turned him back from three times in a path is given up, whether
// the run off began between steps or on the way (Bot::NoteFleeTurn): uncounted on the way, the Rupture Farms return's path 2
// went down a hoist onto an awake Slog's floor and back up for 200,000 frames
TEST(BotAoSaves, AStepTheFleeTurnsHimBackFromThreeTimesIsGivenUp)
{
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp( "Cross walk 2363,316->2338,316", 2, 0));
    EXPECT_TRUE(BotTestAccess::FleeTurnsGiveUp( "Cross walk 2363,316->2338,316", 3, 0));
    // allowed again after a "trying again what failed before", it is given up again at the next turn
    EXPECT_TRUE(BotTestAccess::FleeTurnsGiveUp( "Cross walk 2363,316->2338,316", 4, 0));
    // not twice over, not with no step, not in AE
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp( "Cross walk 2363,316->2338,316", 4, 2));
    EXPECT_FALSE(BotTestAccess::FleeTurnsGiveUp( "", 5, 0));
}

// T3: a pull and through at once whose door is shut again before he is there is given up in that path, every way through it
TEST(BotAoSaves, ATimedPullThatMissesTwiceIsGivenUpInItsPath)
{
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000 and through at once", "no route from 9806,313 (refused: ...)", FailWhy::eNoRoute), "#6000");
    // Another failure of it, and another task, are not a miss
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000 and through at once", "a Slig watches", FailWhy::eOther), "");
    EXPECT_EQ(BotTestAccess::TimedPullMissed("Use #6000", "no route from 9806,313", FailWhy::eNoRoute), "");
    // Every action that pulls it and goes through at once, whichever cell it falls from; not the plain pull, nor another thing's
    EXPECT_TRUE(BotTestAccess::TimedPullOf("Use PullRing#6000 sw5 on and at once Cross fall 8632,316->8657,794", "#6000"));
    EXPECT_TRUE(BotTestAccess::TimedPullOf("Use PullRing#6000 sw5 off and at once Cross walk 8632,316->8657,316", "#6000"));
    EXPECT_FALSE(BotTestAccess::TimedPullOf("Use PullRing#6000 sw5 on", "#6000"));
    EXPECT_FALSE(BotTestAccess::TimedPullOf("Use Lever#3002 sw15 on and at once Cross fall 3537,313->3537,695", "#6000"));
    EXPECT_FALSE(BotTestAccess::TimedPullOf("Use Lever#3002 sw15 on and at once Cross fall 6000,313->6000,695", "#600"));
}

// K7: two goals that undo each other with nothing changed are put in order, the Mudokon's held back
TEST(BotAoSaves, TwoGoalsThatUndoEachOtherArePutInOrder)
{
    const auto at = [](const char* goal, s32 node, u64 seen)
    {
        ::Bot::GoalStart s;
        s.mGoal = goal;
        s.mNode = node;
        s.mSeen = seen;
        return s;
    };
    std::vector<::Bot::GoalStart> starts;
    for (s32 k = 0; k < 3; k++)
    {
        starts.push_back(at("Save Mudokon#18001", 10, 7));
        EXPECT_FALSE(BotTestAccess::GoalsPingPong(starts));
        starts.push_back(at("Stock up on grenades before leaving", 20, 7));
        EXPECT_EQ(BotTestAccess::GoalsPingPong(starts), k == 2);
    }
    // Something changed in between (a rock taken, a Mudokon saved): not it
    starts[3].mSeen = 8;
    EXPECT_FALSE(BotTestAccess::GoalsPingPong(starts));
    starts[3].mSeen = 7;
    // Set out on from another cell: not it
    starts[2].mNode = 11;
    EXPECT_FALSE(BotTestAccess::GoalsPingPong(starts));
    // The Mudokon's goal is the one held back, whichever came last; two that are not Mudokons' are left
    EXPECT_EQ(BotTestAccess::GoalToHold("Save Mudokon#18001", GoalId{GoalKind::eSaveMud, 18001}, "Stock up on grenades before leaving", GoalId{GoalKind::eStockUp, 0}), "Save Mudokon#18001");
    EXPECT_EQ(BotTestAccess::GoalToHold("Leave the path", GoalId{GoalKind::eLeavePath, 0}, "Save Mudokon#18001", GoalId{GoalKind::eSaveMud, 18001}), "Save Mudokon#18001");
    EXPECT_EQ(BotTestAccess::GoalToHold("Save Mudokon#1", GoalId{GoalKind::eSaveMud, 1}, "Save Mudokon#2", GoalId{GoalKind::eSaveMud, 2}), "Save Mudokon#1");
    EXPECT_EQ(BotTestAccess::GoalToHold("Leave the path", GoalId{GoalKind::eLeavePath, 0}, "Stock up on grenades before leaving", GoalId{GoalKind::eStockUp, 0}), "");
}

// S2: a Slig that stands with its back to him is turned with a word
TEST(BotAoSaves, ASligStandingWithItsBackToHimIsHailed)
{
    // RuptureFarms' path 18: the Slig at 8582 faces right, he is at 8457
    EXPECT_TRUE(LureSligTask::BackTurnedToHim(8582, false, 0, 8457));
    // Facing him, or walking away, it is not hailed
    EXPECT_FALSE(LureSligTask::BackTurnedToHim(8582, true, 0, 8457));
    EXPECT_FALSE(LureSligTask::BackTurnedToHim(8582, false, 1, 8457));
    // He is to its right
    EXPECT_TRUE(LureSligTask::BackTurnedToHim(8582, true, 0, 8700));
    EXPECT_FALSE(LureSligTask::BackTurnedToHim(8582, false, 0, 8700));
    // Hailed, it is waited for through its turn, 600 frames at most; one never hailed that faces him is not
    EXPECT_TRUE(LureSligTask::HailedOrToHail(0, true));
    EXPECT_TRUE(LureSligTask::HailedOrToHail(8, false));
    EXPECT_FALSE(LureSligTask::HailedOrToHail(0, false));
    EXPECT_FALSE(LureSligTask::HailedOrToHail(600, true));
}

// S2: the cell to be seen from is the end of a walk that joins two screens: a cell beside it on its floor does
TEST(BotAoSaves, TheLureIsBegunBesideTheEndOfAWalkThatJoinsTwoScreens)
{
    // The walk 7783 -> 8432 sets him down at 8457
    EXPECT_TRUE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8457, 314));
    // The end itself is the plain goal, and cells further in are not it
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8432, 316));
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8507, 314));
    // Another floor
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 7783, 8457, 214));
    // Screens side by side: only the cell itself
    EXPECT_FALSE(LureSligTask::BesideAJoinsEnd(8432, 316, 8407, 8457, 316));
}

TEST(BotAoSaves, TheLuredSligIsDrawnOffOnceItIsSeenOffItsScreenBehindHim)
{
    // He ran left off screen 4 and stands a screen on at 2663,316; the Slig at 3392,317 on screen 3
    EXPECT_TRUE(LureSligTask::CameAfter(true, 4, 3, 3392, 317, 2663, 316));
    // Still on its own screen
    EXPECT_FALSE(LureSligTask::CameAfter(true, 4, 4, 4411, 316, 2663, 316));
    // Another Slig ahead of him, and one on another floor, are not it
    EXPECT_FALSE(LureSligTask::CameAfter(true, 4, 2, 2413, 316, 2663, 316));
    EXPECT_FALSE(LureSligTask::CameAfter(true, 4, 3, 3392, 214, 2663, 316));
    // Run off to the right
    EXPECT_TRUE(LureSligTask::CameAfter(false, 4, 5, 5200, 316, 5600, 316));
    EXPECT_FALSE(LureSligTask::CameAfter(false, 4, 5, 5700, 316, 5600, 316));
}

// S6a: the Scrab is 80 to 220 behind the landing, on its floor, at its scale
TEST(BotAoSaves, ScrabFightTakesTheWayDownTheScrabIsBehind)
{
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6609, 796, 6529, 796, true, 1));
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6609, 796, 6389, 796, true, 1));
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6530, 796, true, 1));
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6388, 796, true, 1));
    // Ahead of it, and on another floor
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6700, 796, true, 1));
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6529, 690, true, 1));
    // Running left, the Scrab to the right of the landing
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6509, 796, 6600, 796, false, 1));
    // Half scale doubles what it is behind
    EXPECT_FALSE(ScrabFightTask::BehindTheWay(6609, 796, 6489, 796, true, 2));
    EXPECT_TRUE(ScrabFightTask::BehindTheWay(6609, 796, 6559, 796, true, 2));
}

// S6b2: the cells of a portal's screen that don't scare its doves: none on a floor all within 75 of it, the floors above and below are in
TEST(BotAoSaves, LedToThePortalsFarSideWhenTheNearSideIsShort)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(518, 213, 774, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph g;
    g.Build(in);
    // The portal's left edge at 576, on the upper floor
    const std::vector<s32> cells = Domain::AoChantCells(g, 576, 588, 213, false);
    ASSERT_FALSE(cells.empty());
    for (const s32 c : cells)
    {
        EXPECT_GE(std::abs(g.Nodes()[static_cast<std::size_t>(c)].mY - 213), 30);
    }
    // A long floor: cells 75 or more off on both sides
    NavInput wide = in;
    wide.mLines.clear();
    wide.mLines.push_back(Line(250, 213, 610, 213, 0));
    NavGraph w;
    w.Build(wide);
    bool left = false;
    for (const s32 c : Domain::AoChantCells(w, 420, 432, 213, false))
    {
        left = left || w.Nodes()[static_cast<std::size_t>(c)].mX <= 345;
        EXPECT_GE(std::abs(w.Nodes()[static_cast<std::size_t>(c)].mX - 420), 75);
    }
    EXPECT_TRUE(left);
}

// T3b: a cell in the open under a background Slig that shoots is no cell to lure from; a cover cell or no such Slig is
TEST(BotAoSaves, LureCellNotInTheOpenToBackgroundSligs)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 213, 610, 213, 0));
    NavGraph g;
    g.Build(in);
    const s32 node = g.NodeAt(400, 213, false);
    ASSERT_GE(node, 0);
    World world;
    EXPECT_TRUE(Domain::LureCellOk(g, world, node));
    SligAt shooter;
    shooter.mX = 500;
    shooter.mY = 250;
    shooter.mZShoot = true;
    shooter.mHalf = true;
    world.mSligs.push_back(shooter);
    EXPECT_FALSE(Domain::LureCellOk(g, world, node));
    // every profile: a spot a background Slig shoots him on is no stand
    EXPECT_FALSE(Domain::LureCellOk(g, world, node));
    // One asleep shoots nobody
    world.mSligs[0].mAsleep = true;
    EXPECT_TRUE(Domain::LureCellOk(g, world, node));
}

// N1: the cell a hello is said from, where its Mudokon is the nearest, is a cell of the graph and can be gone to
TEST(BotAoSaves, TheHelloCellWhereItIsTheNearestIsACellHeCanGoTo)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5002, 400));
    world.mEntities.push_back(AoTalkMud(5019, 450));
    for (Entity& e : world.mEntities)
    {
        e.mLiveY = 200;
    }
    const s32 mudNode = g.NodeAt(400, 200, false);
    ASSERT_GE(mudNode, 0);
    // two cells off on the far side from the other one
    const s32 n = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, -1, 4);
    ASSERT_GE(n, 0);
    EXPECT_LT(g.Nodes()[n].mX, 400);
    EXPECT_GE(g.Nodes()[n].mX, 325);
    std::vector<s32> way;
    EXPECT_TRUE(g.FindPath(mudNode, [n](s32 c) { return c == n; }, [&g](const NavEdge& e) -> s32 { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; }, way));
    // the near side, where 5019 is the nearest: none
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), 0);
}

// The Rupture Farms return's path 7: #3006 at 2338,315 facing left, the hello cell two off it on that side was 2288, 240 into its
// screen, in the gap past the edge: come onto the screen he was past it, and sent back to it he went over the edge, to and fro. A
// hello cell is never one he can't stop in; the other side, on the screen, is.
TEST(BotAoSaves, TheHelloCellIsNeverInTheGapPastTheScreensEdge)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(1024 + 230, 200, 1024 + 450, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5002, 1024 + 290));
    world.mEntities[0].mLiveY = 200;
    const s32 mudNode = g.NodeAt(1024 + 290, 200, false);
    ASSERT_GE(mudNode, 0);
    const s32 gap = g.NodeAt(1024 + 240, 200, false, 3);
    ASSERT_GE(gap, 0);
    EXPECT_TRUE(::Bot::RecruitTask::AoPastScreenEdge(g.Nodes()[gap]));
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(g.Nodes()[mudNode]));
    // the near cell to its left is 240 into the screen: none on that side
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 1024 + 290, 200, 0, -1, 4), 0);
    // the right side, in view
    const s32 n = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 1024 + 290, 200, 0, 1, 4);
    ASSERT_GE(n, 0);
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(g.Nodes()[n]));
    // a screen's last cells in view: 615 is, 640 isn't (and a camera to the left of 0 too)
    NavNode at;
    at.mX = 2048 + 615;
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(at));
    at.mX = 2048 + 640;
    EXPECT_TRUE(::Bot::RecruitTask::AoPastScreenEdge(at));
    at.mX = -1024 + 300;
    EXPECT_FALSE(::Bot::RecruitTask::AoPastScreenEdge(at));
}

// The Rupture Farms return's path 9: the hello to #5000 of 3537 from 3587, the only side where it is the nearest, was 64 from
// the left edge of portal 5003 and scared its doves off each time. A hello cell is never one that scares a portal's doves.
TEST(BotAoSaves, TheHelloCellScaresNoBirdPortalsDoves)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5002, 400));
    world.mEntities[0].mLiveY = 200;
    const s32 mudNode = g.NodeAt(400, 200, false);
    ASSERT_GE(mudNode, 0);
    const s32 n = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4);
    ASSERT_GE(n, 0);
    // a portal whose left edge is within 75 of that cell: not that one
    Entity portal = MakeEntity(EntityKind::eBirdPortal, 5003, g.Nodes()[n].mX + 64, 150, g.Nodes()[n].mX + 88, 200);
    world.mEntities.push_back(portal);
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), 0);
    // (the other side, far from it, is as before)
    EXPECT_GE(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, -1, 4), 0);
    // one gone (its doves are brought back by the trip off its screen and back, which the word would undo) is as near; one of the other
    // scale is nothing to it
    world.mEntities[1].mGone = true;
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), 0);
    world.mEntities[1].mGone = false;
    world.mEntities[1].mHalf = true;
    EXPECT_EQ(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5002, 400, 200, 0, 1, 4), n);
}

// A Slig in the background whose laps are not all as long has no period: how long it can't look his way is told from where it
// is on its beat, its back to him, and the most it was seen to walk a frame
TEST(BotAoSaves, ASligWithNoPeriodIsTimedByItsBackAndItsBeatsEnd)
{
    SligCycle cycle;
    u32 frame = 1;
    s32 x = 1490;
    bool left = true;
    const auto watch = [&cycle, &frame](s32 at, bool facingLeft, bool blind)
    {
        SligCycle::Seen s;
        s.mX = at;
        s.mFacingLeft = facingLeft;
        s.mBlind = blind;
        s.mMotion = blind ? 5 : 2;
        cycle.Observe(frame++, 7, {s});
    };
    // Seen only going one way: nothing known of its beat
    for (s32 k = 0; k < 20; k++)
    {
        x -= 2;
        watch(x, left, false);
    }
    EXPECT_EQ(cycle.AwayFor(1539), 0);
    // Three laps of 1308..1490 at 2 a frame, the wait at each end a frame longer every time
    for (s32 lap = 0; lap < 3; lap++)
    {
        for (; x > 1308; x -= 2)
        {
            watch(x, true, false);
        }
        for (s32 k = 0; k < 10 + lap; k++)
        {
            watch(x, k < 5, k >= 5);
        }
        for (; x < 1490; x += 2)
        {
            watch(x, false, false);
        }
        for (s32 k = 0; k < 10 + lap; k++)
        {
            watch(x, k >= 5, k >= 5);
        }
    }
    EXPECT_FALSE(cycle.Known());
    // Turning at 1490: nothing
    EXPECT_EQ(cycle.AwayFor(1539), 0);
    // On its way left from 1490: 1539 is behind it for as long as it takes to 1308
    for (x = 1490; x > 1450; x -= 2)
    {
        watch(x, true, false);
    }
    EXPECT_EQ(cycle.AwayFor(1539), (1452 - 1308) / 2);
    // and a place it walks towards is looked at now
    EXPECT_EQ(cycle.AwayFor(1320), 0);
    // Not wary, it is taken to stay as it is for good; wary, to look at 1539 from when it can have turned at 1308
    EXPECT_EQ(cycle.SeenBy(1539, 200), 0u);
    cycle.SetWary(true);
    ASSERT_GE(cycle.Watched(), s32{SligCycle::kWaryWatched});
    EXPECT_EQ(cycle.SeenBy(1539, 60), 0u);
    EXPECT_EQ(cycle.SeenBy(1539, 80), 1u);
    EXPECT_EQ(cycle.SeenBy(1320, 5), 1u);
}

// N1: nor is it a cell under a drill, or under a ceiling too low to stand under: he can't stand up and talk there
TEST(BotAoSaves, TheHelloCellIsNotOneUnderADrill)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(250, 200, 610, 200, 0));
    NavGraph g;
    g.Build(in);
    World world;
    world.mEntities.push_back(AoTalkMud(5011, 400));
    world.mEntities.push_back(AoTalkMud(5012, 500));
    for (Entity& e : world.mEntities)
    {
        e.mLiveY = 200;
    }
    const s32 mudNode = g.NodeAt(400, 200, false);
    ASSERT_GE(mudNode, 0);
    // two cells off on the far side from the other one, as before
    const s32 free = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4);
    ASSERT_GE(free, 0);
    // a drill at work over that cell: not from there
    world.mEntities.push_back(MakeEntity(EntityKind::eDrill, 77, g.Nodes()[free].mX - 12, 110, g.Nodes()[free].mX + 12, 190));
    SweepAt drill;
    drill.mId = 77;
    drill.mPhase = 1;
    world.mSweeps.push_back(drill);
    ASSERT_NE(world.SweepOver(g.Nodes()[free].mX, 200, false), nullptr);
    EXPECT_LT(::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 4), 0);
    // a cell and a half off instead, out from under it
    const s32 nearer = ::Bot::RecruitTask::AoHelloCell(g, world, mudNode, 5011, 400, 200, 0, -1, 3);
    if (nearer >= 0)
    {
        EXPECT_EQ(world.SweepOver(g.Nodes()[nearer].mX, 200, false), nullptr);
    }
}

// S3: a Mudokon at its work under a thing that is dropped on a Slig is found, to be called off it before the lure
TEST(BotAoSaves, TheMudokonUnderADropperIsFoundBeforeTheDrop)
{
    World world;
    // RuptureFarms' path 18: #6014 at 7698..7722,315, the barrel of 7731; #6013 at 7483 is clear of it
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6014, 7698, 295, 7722, 315));
    world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 6013, 7471, 295, 7495, 315));
    const std::vector<u32> under = Domain::MudokonsUnderTheDrop(world, 7731, 314, false);
    ASSERT_EQ(under.size(), 1u);
    EXPECT_EQ(under[0], 6014u);
    // Another floor, another scale: none
    EXPECT_TRUE(Domain::MudokonsUnderTheDrop(world, 7731, 214, false).empty());
    EXPECT_TRUE(Domain::MudokonsUnderTheDrop(world, 7731, 314, true).empty());
    // Gone (saved): none
    world.mEntities[0].mGone = true;
    EXPECT_TRUE(Domain::MudokonsUnderTheDrop(world, 7731, 314, false).empty());
    // Called off it: told to wait once it stands two cells from him at the lever of 7508, not while it walks or is under the thing
    EXPECT_TRUE(ClearTheDropTask::ParkedClear(7558, 315, false, 7731, 314));
    EXPECT_FALSE(ClearTheDropTask::ParkedClear(7620, 315, true, 7731, 314));
    EXPECT_FALSE(ClearTheDropTask::ParkedClear(7708, 315, false, 7731, 314));
}

// A Mudokon on a ledge with a Slog asleep on the floor under it: that Slog is what its rescue wants dead first
TEST(BotAoSaves, TheSlogAsleepUnderAMudokonsLedgeIsFoundForItsRescue)
{
    World world;
    world.mAoSlogsAsleep.push_back(MakeEntity(EntityKind::eSlog, 2003, 1393, 295, 1417, 315));
    // under the ledge of 215, a cell or two along: that one
    const std::vector<u32> under = Domain::AoSleepersUnder(world, 1339, 215, false, 1024);
    ASSERT_EQ(under.size(), 1u);
    EXPECT_EQ(under[0], 2003u);
    // on its own floor, not under a ledge: none (the plain rescue's own care)
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1339, 315, false, 1024).empty());
    // two floors up, far along the floor, or on the next screen: none
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1339, 100, false, 1024).empty());
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1700, 215, false, 1024).empty());
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1000, 215, false, 1024).empty());
    // gone: none
    world.mAoSlogsAsleep[0].mGone = true;
    EXPECT_TRUE(Domain::AoSleepersUnder(world, 1339, 215, false, 1024).empty());
}

// With the ring's power a chant by a portal blows the screen's bombs: mines by the Mudokon and its portal make its rescue one without the ring
TEST(BotAoSaves, MinesByAPortalMakeTheRescueOneWithoutTheRing)
{
    World world;
    world.mEntities.push_back(MakeEntity(EntityKind::eMine, 1006, 1490, 306, 1514, 316));
    world.mEntities[0].mSwitch = World::HazardSwitch(1006);
    // the Mudokon of 1443 and the portal of 1315, the mine 59 from the Mudokon
    EXPECT_TRUE(Domain::BombsByTheChant(world, 1443, 319, false, 1315));
    // a mine well past the Mudokon, on another floor or of the other size: none
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1343, 319, false, 1215));
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1443, 215, false, 1315));
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1443, 319, true, 1315));
    // by where the chant is made from, the Mudokon far on the other side: found
    EXPECT_TRUE(Domain::BombsByTheChant(world, 2000, 319, false, 1650));
    // gone: none
    world.mEntities[0].mGone = true;
    EXPECT_FALSE(Domain::BombsByTheChant(world, 1443, 319, false, 1315));
}

// A Slig taken over that has no way on to the one it is to shoot gives that up after a few steps, not after the 3000 frames
TEST(BotAoSaves, ASligWithNoWayOnToTheOneToShootGivesItUpSoon)
{
    EXPECT_FALSE(ClearSligTask::NoWayOnIsTheEnd(2));
    EXPECT_FALSE(ClearSligTask::NoWayOnIsTheEnd(150));
    EXPECT_TRUE(ClearSligTask::NoWayOnIsTheEnd(152));
}

// A Slig taken over is walked off a ledge's end where a hoist goes down only where it comes down on the hoist's floor: it
// lands two cells out, so that floor goes on that far, or a wall stops it
TEST(BotAoSaves, ASligIsNotWalkedOffALedgesEndPastTheFloorBelow)
{
    // the floor below ends under the hoist: it would come down past it
    const NavGraph past = AoLedgeEndHoist(374, 0);
    const s32 a = HoistDownAtAnEnd(past);
    ASSERT_GE(a, 0);
    EXPECT_FALSE(Domain::SligLandsOffLedgeEnd(past, past.Edges()[a]));
    World world;
    EXPECT_LT(Domain::SligWays(past, world, false)(past.Edges()[a]), 0);
    // the floor goes on: it lands on it
    const NavGraph on = AoLedgeEndHoist(500, 0);
    const s32 b = HoistDownAtAnEnd(on);
    ASSERT_GE(b, 0);
    EXPECT_TRUE(Domain::SligLandsOffLedgeEnd(on, on.Edges()[b]));
    EXPECT_GE(Domain::SligWays(on, world, false)(on.Edges()[b]), 0);
    // or a wall a cell out stops it over the floor's end
    const NavGraph walled = AoLedgeEndHoist(374, 395);
    const s32 c = HoistDownAtAnEnd(walled);
    ASSERT_GE(c, 0);
    EXPECT_TRUE(Domain::SligLandsOffLedgeEnd(walled, walled.Edges()[c]));
    // a walk is no such edge
    for (const NavEdge& w : on.Edges())
    {
        if (w.mKind == EdgeKind::eWalk)
        {
            EXPECT_FALSE(Domain::SligLandsOffLedgeEnd(on, w));
        }
    }
}

TEST(BotAoSaves, AFollowerIsCalledOffALedgesEnd)
{
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 floor = g.NodeAt(300, 317, false);
    ASSERT_GE(floor, 0);
    // the follower stands on the ledge; the floor under it is where it lands
    const s32 edge = Domain::AoStepOffEdge(g, 487, 214, false, g.Nodes()[floor].mLine);
    ASSERT_GE(edge, 0);
    const NavEdge& e = g.Edges()[edge];
    EXPECT_TRUE(Domain::AoFollowerStepsOff(g, e));
    const NavNode& from = g.Nodes()[e.mFrom];
    EXPECT_EQ(from.mY, 214);
    // from the ledge's last cell
    EXPECT_LT(g.NodeAt(from.mX - 25, 214, false, 8), 0);
    // called from the floor below, two to four cells on past where it lands, away from the ledge
    const s32 call = Domain::AoCallDownCell(g, e);
    ASSERT_GE(call, 0);
    EXPECT_EQ(g.Nodes()[call].mY, 317);
    EXPECT_LE(g.Nodes()[call].mX, from.mX - 25 - 2 * 25 + 8);
    EXPECT_GE(g.Nodes()[call].mX, from.mX - 25 - 4 * 25 - 8);
    // no walk between the two floors is such an edge
    for (const NavEdge& w : g.Edges())
    {
        if (w.mKind == EdgeKind::eWalk || w.mKind == EdgeKind::eHoistUp)
        {
            EXPECT_FALSE(Domain::AoFollowerStepsOff(g, w));
            EXPECT_LT(Domain::AoCallDownCell(g, w), 0);
        }
    }
}

TEST(BotAoSaves, AFollowerIsCalledDownFromACellHeWalksToFromWhereItLands)
{
    // the ledge of 450..610 over the floor of 250..610, walled at 380 between the cells it is called from
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(450, 214, 610, 214, 0));
    in.mLines.push_back(Line(250, 317, 610, 317, 0));
    in.mLines.push_back(Line(380, 217, 380, 317, 1));
    NavGraph g;
    g.Build(in);
    const s32 floor = g.NodeAt(500, 317, false);
    ASSERT_GE(floor, 0);
    const s32 edge = Domain::AoStepOffEdge(g, 487, 214, false, g.Nodes()[floor].mLine);
    ASSERT_GE(edge, 0);
    const s32 call = Domain::AoCallDownCell(g, g.Edges()[edge]);
    ASSERT_GE(call, 0);
    EXPECT_GT(g.Nodes()[call].mX, 380);
}

// The ledge of 300..476,214 over the floor of 200..501,317, whose trap door of 501..525 (shut) leads on to the floor of 525..900: the
// follower at the ledge's end is called down from past the trap door, a floor it walks onto from where it lands. RuptureFarms'
// path 15, Secret A: #15016 at the end of the ledge of 1151..1476,1174 over the trap door of 1501..1525,1278; he waited at 1614 for
// it to come down by itself, "the Mudokon keeps wandering off".
TEST(BotAoSaves, AFollowerIsCalledDownFromPastAShutTrapDoorBesideWhereItLands)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 214, 476, 214, 0));
    in.mLines.push_back(Line(200, 317, 501, 317, 0));
    in.mLines.push_back(Line(525, 317, 900, 317, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 501, 317, 525, 337);
    trap.mSwitch = 11;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    // (the hoist at the ledge's end, as there: the fall off it lands on the trap door)
    in.mFeatures.push_back(Feature(FeatureKind::eHoist, 452, 215, 478, 322));
    NavGraph g;
    g.Build(in);
    const s32 his = g.NodeAt(614, 317, false, 8);
    ASSERT_GE(his, 0);
    ASSERT_NE(g.Nodes()[his].mLine, g.Nodes()[g.NodeAt(464, 317, false, 8)].mLine);
    // him on the floor past the trap door: it steps off the ledge's end, and he calls it from his floor
    const s32 edge = Domain::AoStepOffEdge(g, 464, 214, false, g.Nodes()[his].mLine);
    ASSERT_GE(edge, 0);
    EXPECT_EQ(g.Nodes()[g.Edges()[edge].mFrom].mY, 214);
    const s32 call = Domain::AoCallDownCell(g, g.Edges()[edge]);
    ASSERT_GE(call, 0);
    EXPECT_EQ(g.Nodes()[call].mY, 317);
    EXPECT_GT(g.Nodes()[call].mX, 525);
    EXPECT_LT(g.Nodes()[call].mTrapDoor, 0);
    // (a floor it can't walk onto from where it lands is still none: him up on the ledge with it)
    EXPECT_LT(Domain::AoStepOffEdge(g, 464, 214, false, g.Nodes()[g.NodeAt(364, 214, false, 8)].mLine), 0);
}

// Back on a bird portal's screen at 439,214 from bringing its doves back, the Mudokon chanted for from 489,317: his way down there is the
// fall off the ledge's end onto the trap door of 501..525, 65 off the portal of 579, which scares its doves off again: chanted for
// from where he is. RuptureFarms' path 15, Secret A: #15016, 20 chants from 1489,1278 opened nothing.
TEST(BotAoSaves, ChantedForFromWhereHeIsBackWhenTheWayOnScaresTheDoves)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(300, 214, 476, 214, 0));
    in.mLines.push_back(Line(200, 317, 501, 317, 0));
    in.mLines.push_back(Line(525, 317, 900, 317, 0));
    NavFeature trap = Feature(FeatureKind::eTrapDoor, 501, 317, 525, 337);
    trap.mSwitch = 11;
    trap.mStartClosed = true;
    in.mFeatures.push_back(trap);
    NavGraph g;
    g.Build(in);
    const NavGraph::EdgeCost cost = [](const NavEdge& e) -> s32
    { return e.mCost > 0 ? e.mCost : 1; };
    const s32 back = g.NodeAt(439, 214, false, 8);
    const s32 chant = g.NodeAt(489, 317, false, 8);
    ASSERT_GE(back, 0);
    ASSERT_GE(chant, 0);
    std::vector<s32> way;
    ASSERT_TRUE(g.FindPath(back, chant, cost, way));
    EXPECT_TRUE(RescueTask::ChantFromWhereBack(g, cost, back, chant, 579, 317, false));
    // (a portal further off: its doves stay, on to the cell as before)
    EXPECT_FALSE(RescueTask::ChantFromWhereBack(g, cost, back, chant, 700, 317, false));
    // (nor from a cell in their reach itself, nor to one)
    EXPECT_FALSE(RescueTask::ChantFromWhereBack(g, cost, g.NodeAt(539, 317, false, 8), chant, 579, 317, false));
    EXPECT_FALSE(RescueTask::ChantFromWhereBack(g, cost, back, g.NodeAt(539, 317, false, 8), 579, 317, false));
}

TEST(BotAoSaves, AFollowerIsNotCalledOffADropOf180)
{
    // 180 down it does not live through (AO Mudokon's fall)
    const NavGraph g = AoLedgeOver(137, 317);
    const s32 floor = g.NodeAt(300, 317, false);
    ASSERT_GE(floor, 0);
    EXPECT_LT(Domain::AoStepOffEdge(g, 487, 137, false, g.Nodes()[floor].mLine), 0);
    for (const NavEdge& e : g.Edges())
    {
        EXPECT_FALSE(Domain::AoFollowerStepsOff(g, e));
    }
}

TEST(BotAoSaves, AFollowerIsNotCalledOffWhereItsFloorGoesOn)
{
    // one on the floor below has no edge down; nor is there one onto a floor that is not under the ledge's end
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 ledge = g.NodeAt(500, 214, false);
    ASSERT_GE(ledge, 0);
    EXPECT_LT(Domain::AoStepOffEdge(g, 300, 317, false, g.Nodes()[ledge].mLine), 0);
    EXPECT_LT(Domain::AoStepOffEdge(g, 487, 214, false, g.Nodes()[ledge].mLine), 0);
}

TEST(BotAoSaves, AFollowerLivesALongFallWithTheGames240Forgiven)
{
    // AO Mudokon's Motion_51_Fall: 240 of a longer fall forgiven once, dead from 180 (scaled) of what is left
    EXPECT_TRUE(Domain::AoMudLivesDrop(179, false));
    EXPECT_FALSE(Domain::AoMudLivesDrop(180, false));
    EXPECT_FALSE(Domain::AoMudLivesDrop(240, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(241, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(379, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(419, false));
    EXPECT_FALSE(Domain::AoMudLivesDrop(420, false));
    EXPECT_TRUE(Domain::AoMudLivesDrop(89, true));
    EXPECT_FALSE(Domain::AoMudLivesDrop(90, true));
    EXPECT_TRUE(Domain::AoMudLivesDrop(329, true));
    EXPECT_FALSE(Domain::AoMudLivesDrop(330, true));
}

TEST(BotAoSaves, AFollowerIsCalledOffADropOntoTheNextScreenFromItsOwnScreen)
{
    const NavGraph g = AoLedgeOverTheNextScreen();
    const s32 mud = g.NodeAt(300, 400, false, 12);
    const s32 portal = g.NodeAt(587, 779, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(portal, 0);
    // its way: off the ledge's right end and down onto the next screen, where it would never hear him
    const s32 edge = Domain::AoScreenDropEdge(g, mud, portal);
    ASSERT_GE(edge, 0);
    const NavEdge& e = g.Edges()[edge];
    const NavNode& end = g.Nodes()[e.mFrom];
    const NavNode& land = g.Nodes()[e.mTo];
    EXPECT_EQ(end.mLine, g.Nodes()[mud].mLine);
    EXPECT_EQ(land.mY, 779);
    EXPECT_GE(end.mX, 375);
    EXPECT_TRUE(Domain::AoFollowerStepsOff(g, e));
    EXPECT_NE(g.CameraOf(end.mX, end.mY - 5), g.CameraOf(land.mX, land.mY - 5));
    // called from the ledge's own screen, past its end the way it steps off: the floor across the gap, not the one below
    const s32 call = Domain::AoScreenDropCallCell(g, e, nullptr);
    ASSERT_GE(call, 0);
    EXPECT_EQ(g.Nodes()[call].mY, 400);
    EXPECT_GE(g.Nodes()[call].mX, 460);
    EXPECT_GE(g.Nodes()[call].mX - end.mX, 25);
    // the nearest he can get to; none if he can get to none of them (the floor below is on the other screen)
    const s32 further = Domain::AoScreenDropCallCell(g, e, [&g, call](s32 n) { return n != call; });
    ASSERT_GE(further, 0);
    EXPECT_GT(g.Nodes()[further].mX, g.Nodes()[call].mX);
    EXPECT_LT(Domain::AoScreenDropCallCell(g, e, [&g](s32 n) { return g.Nodes()[n].mY > 700; }), 0);
    // one already on the floor below has no such edge
    EXPECT_LT(Domain::AoScreenDropEdge(g, g.NodeAt(300, 779, false, 12), portal), 0);
}

// A ledge at 400 ending at 400 with nothing past it on its screen, a floor 379 down on the next screen
TEST(BotAoSaves, AFollowerIsCalledOffADropOntoTheNextScreenFromTheEndFacedBack)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mFallForgive = 240;
    in.mLines.push_back(Line(250, 400, 400, 400, 0));
    in.mLines.push_back(Line(250, 779, 610, 779, 0));
    NavGraph g;
    g.Build(in);
    const s32 mud = g.NodeAt(300, 400, false, 12);
    const s32 portal = g.NodeAt(587, 779, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(portal, 0);
    const s32 edge = Domain::AoScreenDropEdge(g, mud, portal);
    ASSERT_GE(edge, 0);
    // "hang from the ledge, climb back up and say follow me": from the end itself (he faces back at it there)
    EXPECT_EQ(Domain::AoScreenDropCallCell(g, g.Edges()[edge], nullptr), g.Edges()[edge].mFrom);
    // not if he can't get to it
    EXPECT_LT(Domain::AoScreenDropCallCell(g, g.Edges()[edge], [](s32) { return false; }), 0);
}

TEST(BotAoSaves, ADropOnItsOwnScreenIsNoScreenDrop)
{
    // over a floor on the same screen it is called down from below as before (GoToTask): no screen drop
    const NavGraph g = AoLedgeOver(214, 317);
    const s32 mud = g.NodeAt(550, 214, false, 12);
    const s32 floor = g.NodeAt(300, 317, false, 12);
    ASSERT_GE(mud, 0);
    ASSERT_GE(floor, 0);
    EXPECT_LT(Domain::AoScreenDropEdge(g, mud, floor), 0);
}

TEST(BotAoSaves, AoFollowerStopsAtTheLinesEnd)
{
    const NavGraph g = AoShortPortalFloor();
    const s32 mud = g.NodeAt(600, 213, false, 12);
    ASSERT_GE(mud, 0);
    // him across the gap at 390: it walks toward his x to the end of its floor, and no further
    const s32 stop = Domain::AoFollowerStop(g, mud, 390);
    ASSERT_GE(stop, 0);
    EXPECT_EQ(g.Nodes()[stop].mLine, g.Nodes()[mud].mLine);
    EXPECT_LE(g.Nodes()[stop].mX, 545);
    EXPECT_LT(g.NodeAt(g.Nodes()[stop].mX - 25, 213, false, 8), 0);
    // him on the floor below, wherever: his floor is nothing to it
    EXPECT_EQ(Domain::AoFollowerStop(g, mud, 300), stop);
}

TEST(BotAoSaves, AoFollowerStopsTwoCellsFromHim)
{
    const NavGraph g = AoShortPortalFloor();
    const s32 mud = g.NodeAt(300, 320, false, 12);
    ASSERT_GE(mud, 0);
    // two cells off already: it stays
    EXPECT_EQ(Domain::AoFollowerStop(g, mud, g.Nodes()[mud].mX + 50), mud);
    // further: up to two cells from his x
    const s32 stop = Domain::AoFollowerStop(g, mud, g.Nodes()[mud].mX + 200);
    EXPECT_EQ(g.Nodes()[stop].mX, g.Nodes()[mud].mX + 150);
}

TEST(BotAoSaves, LedAlongItsFloorAndChantedForFromAcrossTheGapOrTheFloorBelow)
{
    const NavGraph g = AoShortPortalFloor();
    const s32 mud = g.NodeAt(600, 213, false, 12);
    ASSERT_GE(mud, 0);
    // the portal's left edge at 576: every cell of its floor is within 75 of it
    const s32 level = Domain::AoLeadByX(g, mud, 576, 588, 213, false, nullptr);
    ASSERT_GE(level, 0);
    // level with the portal first: the ledge across the gap
    EXPECT_EQ(g.Nodes()[level].mY, 213);
    EXPECT_LE(g.Nodes()[level].mX, 400);
    EXPECT_FALSE(Domain::AoDovesScared(g.Nodes()[level].mX, g.Nodes()[level].mY, 576, 213, false));
    // with no way of his onto the ledge: from the floor below
    const s32 below = Domain::AoLeadByX(g, mud, 576, 588, 213, false, [&g](s32 n) { return g.Nodes()[n].mY > 300; });
    ASSERT_GE(below, 0);
    EXPECT_EQ(g.Nodes()[below].mY, 320);
    // with no way of his to any: none
    EXPECT_LT(Domain::AoLeadByX(g, mud, 576, 588, 213, false, [](s32) { return false; }), 0);
    // nor for one whose floor is not the portal's: it never comes onto it
    const s32 other = g.NodeAt(300, 320, false, 12);
    ASSERT_GE(other, 0);
    EXPECT_LT(Domain::AoLeadByX(g, other, 576, 588, 213, false, nullptr), 0);
}

// The lead's chant cell is out of every flying mine's reach too (the chant is long): the Scrabanian Temple's path 6, #10002 chanted for from
// 390,317 under the mines' lap and hit
TEST(BotAoSaves, ALeadsChantCellIsOutOfEveryFlyingMinesReach)
{
    NavInput in;
    in.mSaves = true;
    in.mCamW = 1024;
    in.mCamH = 480;
    in.mLines.push_back(Line(518, 213, 610, 213, 0));
    in.mLines.push_back(Line(150, 213, 398, 213, 0));
    in.mLines.push_back(Line(250, 320, 610, 320, 0));
    NavGraph plain;
    plain.Build(in);
    // a mine's track over the ledge's right part
    in.mLines.push_back(Line(300, 190, 398, 190, 8));
    in.mLines.push_back(Line(398, 190, 398, 195, 8));
    in.mLines.push_back(Line(398, 195, 300, 195, 8));
    in.mLines.push_back(Line(300, 195, 300, 190, 8));
    NavFeature mine = Feature(FeatureKind::eFlyingMine, 288, 166, 312, 190);
    mine.mA = 35;
    mine.mB = 1024;
    mine.mC = 2048;
    in.mFeatures.push_back(mine);
    NavGraph mined;
    mined.Build(in);
    const s32 mud = plain.NodeAt(600, 213, false, 12);
    ASSERT_GE(mud, 0);
    const s32 free = Domain::AoLeadByX(plain, mud, 576, 588, 213, false, nullptr);
    ASSERT_GE(free, 0);
    EXPECT_GT(plain.Nodes()[free].mX, 340);
    const s32 safe = Domain::AoLeadByX(mined, mud, 576, 588, 213, false, nullptr);
    ASSERT_GE(safe, 0);
    EXPECT_EQ(mined.Nodes()[safe].mY, 213);
    EXPECT_LT(mined.Nodes()[safe].mX, 275);
}

// AO save_all: a Mudokon on a ledge he can never get onto, its portal along that ledge on the next screen: told from a cell of
// its own screen he can get to and brought along its ledge by his x (RescueTask's lead by x), so the rescue is had from his
// region, not the Mudokon's. Not from a cell under a low ceiling (he can't speak crouched). The shape of the Paramonian
// Temple's path 2, Secret A. With a Paramite pack on the level he chants from: only in a path with meat, and the rescue
// spends a piece (thrown down on the screen he tells it from, RescueTask::PackMeatStep). Not with another Mudokon of its
// screen as near to the cell he tells it from (that one answers the hello).
TEST(BotAoSaves, AMudokonOnALedgeHeCantGetOntoIsToldFromItsScreenAndLedByX)
{
    const auto rescue = [](bool paramites, bool meat, s32& pre, s32& abeRegion, s32& mudRegion, s32& spend, bool other = false)
    {
        NavInput in;
        in.mSaves = true;
        in.mCamW = 1024;
        in.mCamH = 480;
        // the screen of the portal: its ledge, walled on the left, and his floor under it, low at its right end
        in.mLines.push_back(Line(7642, 213, 7963, 213, 0));
        in.mLines.push_back(Line(7647, 58, 7647, 245, 1));
        in.mLines.push_back(Line(7325, 313, 8025, 313, 0));
        in.mLines.push_back(Line(7446, 102, 7446, 416, 1));
        in.mLines.push_back(Line(7746, 226, 7746, 290, 2));
        in.mLines.push_back(Line(7750, 288, 7955, 288, 3));
        // the Mudokon's screen: its ledge, walled on the right, and his floor under it, low under the ledge
        in.mLines.push_back(Line(8311, 210, 8604, 210, 0));
        in.mLines.push_back(Line(8596, 62, 8596, 288, 1));
        in.mLines.push_back(Line(8596, 70, 8596, 227, 2));
        in.mLines.push_back(Line(8275, 285, 8600, 285, 3));
        in.mLines.push_back(Line(8293, 315, 8960, 315, 0));
        in.mLines.push_back(Line(8796, 4, 8796, 445, 2));
        NavGraph g;
        g.Build(in);
        World world;
        world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8000, 8497, 189, 8521, 213));
        if (other)
        {
            // another on the ledge, nearer the cell he would tell it from
            world.mEntities.push_back(MakeEntity(EntityKind::eMudokon, 8001, 8558, 189, 8582, 213));
        }
        Entity portal = MakeEntity(EntityKind::eBirdPortal, 9000, 7672, 207, 7696, 231);
        portal.mRescuePortal = true;
        world.mEntities.push_back(portal);
        if (paramites)
        {
            // a pack on his floor of the portal's screen, where he would chant from
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9100, 7839, 299, 7863, 323));
            world.mEntities.push_back(MakeEntity(EntityKind::eParamite, 9101, 7595, 299, 7619, 323));
        }
        if (meat)
        {
            Entity sack = MakeEntity(EntityKind::eRockSack, 9200, 8734, 140, 8758, 164);
            sack.mInputs[1] = 1;
            world.mEntities.push_back(sack);
        }
        const s32 abe = g.NodeAt(8657, 315, false, 30);
        const s32 mud = g.NodeAt(8507, 210, false, 30);
        ASSERT_GE(abe, 0);
        ASSERT_GE(mud, 0);
        const Domain d = Domain::Build(g, world, abe, nullptr, false, true);
        abeRegion = d.mRegions[abe] + 1;
        mudRegion = d.mRegions[mud] + 1;
        pre = -1;
        spend = 0;
        for (const Goap::Action& a : d.mActions)
        {
            if (a.mName == "Rescue Mudokon#8000 via BirdPortal#9000" && a.mPre[0].mKey == Key::kRegion)
            {
                pre = a.mPre[0].mValue;
                spend = a.mSpend.mKey == Key::kMeat ? a.mSpend.mValue : 0;
            }
        }
    };
    s32 pre = 0;
    s32 abeRegion = 0;
    s32 mudRegion = 0;
    s32 spend = 0;
    rescue(false, false, pre, abeRegion, mudRegion, spend);
    ASSERT_NE(abeRegion, mudRegion);
    EXPECT_EQ(pre, abeRegion);
    EXPECT_EQ(spend, 0);
    // Paramites that team up on the level he would chant from, and no meat in the path: not from his region
    rescue(true, false, pre, abeRegion, mudRegion, spend);
    EXPECT_NE(pre, abeRegion);
    // with meat in the path: from his region, a piece spent on them
    rescue(true, true, pre, abeRegion, mudRegion, spend);
    EXPECT_EQ(pre, abeRegion);
    EXPECT_EQ(spend, 1);
    // another Mudokon nearer the cell he would tell it from: not from his region
    rescue(false, false, pre, abeRegion, mudRegion, spend, true);
    EXPECT_NE(pre, abeRegion);
}

// AO save_all: the cell he leads a Mudokon by from where he tells it (above) is had from there off the floors a Scrab gets at
// (Domain::ClearOfScrabs): not when every way is past one; when no way of the graph goes there it is left to the plan
TEST(BotAoSaves, TheLeadCellIsHadFromTheTellCellOffAScrabsFloor)
{
    NavInput in = AoInput();
    in.mLines.push_back(Line(2288, 1240, 2663, 1240, 0));
    in.mLines.push_back(Line(2288, 1000, 2663, 1000, 0));
    NavGraph g;
    g.Build(in);
    // the cells at the ends of the first floor, and one of the floor above it, too high to get onto
    s32 up = -1;
    s32 far = -1;
    s32 apart = -1;
    for (s32 i = 0; i < static_cast<s32>(g.Nodes().size()); i++)
    {
        const NavNode& n = g.Nodes()[static_cast<std::size_t>(i)];
        if (n.mY > 1100 && (up < 0 || n.mX < g.Nodes()[static_cast<std::size_t>(up)].mX))
        {
            up = i;
        }
        if (n.mY > 1100 && (far < 0 || n.mX > g.Nodes()[static_cast<std::size_t>(far)].mX))
        {
            far = i;
        }
        if (n.mY < 1100)
        {
            apart = i;
        }
    }
    ASSERT_GE(up, 0);
    ASSERT_GE(far, 0);
    ASSERT_GE(apart, 0);
    ASSERT_LT(g.Nodes()[static_cast<std::size_t>(up)].mX, 2450);
    ASSERT_GT(g.Nodes()[static_cast<std::size_t>(far)].mX, 2500);
    World world;
    ASSERT_TRUE(Domain::Walks(g, world, up, far, false));
    EXPECT_TRUE(Domain::ClearOfScrabs(g, world, up, far));
    Entity scrab;
    scrab.mKind = EntityKind::eScrab;
    scrab.mId = 1;
    scrab.mX1 = 2463;
    scrab.mX2 = 2487;
    scrab.mY1 = 1220;
    scrab.mY2 = 1244;
    world.mEntities.push_back(scrab);
    // along its floor: past the Scrab
    EXPECT_FALSE(Domain::ClearOfScrabs(g, world, up, far));
    // a floor no way of the graph goes to: left to the plan
    EXPECT_TRUE(Domain::ClearOfScrabs(g, world, up, apart));
}

// AO, saving them: a portal is made anew each time its screen is loaded (BirdPortal's destructor calls TLV_Reset), so a trip off its screen
// brings its doves back every time it is asked: no count of trips. What is refused is the ask again with no trip made between (the Stock
// Yards' path 2, frame 5657: one task after another, each failed at once), and what is let again is one after he was off its screen or
// after the game put the world back (a death on the way: seed 7 died on three of four trips across a Slig's beat, the fourth was refused).
TEST(BotAoSaves, ATripOffThePortalsScreenIsAskedAgainAfterATripOrADeathAndNotWithNoneBetween)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 949, 100, 0));
    ::Bot::Bot bot;
    BotTestAccess::Set(bot, in, true, 100, 100);
    EXPECT_TRUE(bot.AskDovesOff(3661));
    EXPECT_FALSE(bot.AskDovesOff(3661));
    EXPECT_TRUE(bot.AskDovesOff(2000));
    // off its screen and back
    bot.ForgetDovesOff(3661);
    EXPECT_TRUE(bot.AskDovesOff(3661));
    EXPECT_FALSE(bot.AskDovesOff(3661));
    // killed on the way: the game puts the world back
    bot.DovesOffPutBack();
    EXPECT_TRUE(bot.AskDovesOff(3661));
    EXPECT_TRUE(bot.AskDovesOff(2000));
}

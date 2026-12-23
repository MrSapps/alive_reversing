// The old tasks, kept only while their twins are proven (deleted with the old classes)
#include "TestWorld.hpp"
#include "../../Bot/Actions/TaskHelpers.hpp"
#include "../../Bot/Actions/Moves/Table.hpp"

namespace Bot {

class OldRunOffTask final : public Task
{
public:
    explicit OldRunOffTask(bool left)
        : mLeft(left)
    {
    }
    std::string Name() const override
    {
        return std::string("run off the floor to the ") + (mLeft ? "left" : "right");
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    bool mLeft;
    s32 mFromY = -1;
    s32 mFrames = 0;
    bool mOff = false;
};

// AO: at a run from where he stands to the take-off of the running jump mEdge, off it and up onto its ledge, pulled up, with no
// stop (Domain's ZoneSlogRunIns): the Slog the run wakes comes after him all the way, and is no reason to turn off it
class OldRunJumpUpTask final : public Task
{
public:
    explicit OldRunJumpUpTask(s32 edge)
        : mEdge(edge)
    {
    }
    std::string Name() const override
    {
        return "Run to the ledge and up";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mEdge;
    // 0 the run and the jump, 1 up from hanging
    s32 mPhase = 0;
};


class OldRunThroughTask final : public Task
{
public:
    // stopAtIt: the run is let go of in time to be walking at x (a door gone into), Domain::EasesRunForDoor
    OldRunThroughTask(bool left, s32 x, s32 y, bool stopAtIt = false)
        : mLeft(left)
        , mX(x)
        , mY(y)
        , mStopAtIt(stopAtIt)
    {
    }
    std::string Name() const override
    {
        return std::string("at a run to the ") + (mLeft ? "left" : "right") + " to " + std::to_string(mX) + "," + std::to_string(mY);
    }
    TaskStep Next(Bot& bot, const std::string& /*lastFailed*/) override
    {
        const AbeState& abe = bot.Abe();
        if (!mThere && abe.mOnGround && std::abs(abe.mY - mY) <= 20 && (mLeft ? abe.mX <= mX + 12 : abe.mX >= mX - 12))
        {
            mThere = true;
        }
        if (mThere)
        {
            return abe.Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
        if ((mFrames += 2) > 400)
        {
            return TaskStep::Failed("never got there at a run");
        }
        // (a run only slides to a stop on its two frames of a step, so far on: let go of it early enough, the direction held)
        const bool ease = mStopAtIt && Domain::EasesRunForDoor(mLeft ? abe.mX - mX : mX - abe.mX);
        return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | (ease ? 0u : static_cast<u32>(Btn::eRun))));
    }

private:
    bool mLeft;
    s32 mX;
    s32 mY;
    bool mStopAtIt;
    bool mThere = false;
    s32 mFrames = 0;
};

TaskStep OldRunOffTask::Next(Bot& bot, const std::string&)
{
    const AbeState& abe = bot.Abe();
    if (mFromY < 0)
    {
        mFromY = abe.mY;
    }
    mOff = mOff || !abe.mOnGround || std::abs(abe.mY - mFromY) > 20;
    if (mOff)
    {
        return abe.Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
    }
    if ((mFrames += 2) > 90)
    {
        return TaskStep::Failed("never got off the floor");
    }
    return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
}

TaskStep OldRunJumpUpTask::Next(Bot& bot, const std::string&)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mEdge < 0 || mEdge >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("no such running jump");
    }
    const NavEdge& e = nav.Edges()[static_cast<std::size_t>(mEdge)];
    if (mPhase == 0)
    {
        mPhase = 1;
        // (the Slog's flight reflex held off for the run: Bot::MakeSlogFlee, while the running jump's Prim is on. 300 frames: the
        // run is a screen or three)
        bot.SlogRun(abe.mFrame + 300);
        bot.Log("off at a run to " + std::to_string(e.mX) + " and up to " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + ", the Slog behind him");
        return TaskStep::Do(Prim::RunJump(e.mX, e.mLeft));
    }
    bot.SlogRun(0);
    if (bot.AbeNode() == e.mTo && abe.Settled() && abe.mMove == Move::eIdle)
    {
        return TaskStep::Done();
    }
    if (abe.mMove == Move::eHang)
    {
        return TaskStep::Do(Prim::Wait(6, Btn::eUp));
    }
    if (!abe.mOnGround || !abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return TaskStep::Failed("the running jump did not take him up onto the ledge");
}


} // namespace Bot

// A floor that ends at 400 (Abe is dropped 40 lower after the fifth input); a ledge to run and jump up to, off a floor from 0 to 100
static void FloorToRunOff(TestWorld& world)
{
    world.Floor(0, 400).Abe(300).DropsAfter(5, 40);
}

TEST(RunOffTwin, SameButtonsAsTheOldTask)
{
    TestWorld old;
    FloorToRunOff(old);
    OldRunOffTask oldTask(false);
    EXPECT_TRUE(old.PlayTask(oldTask));

    TestWorld now;
    FloorToRunOff(now);
    std::unique_ptr<Task> action = MakeRunOffTask(false);
    EXPECT_TRUE(now.PlayTask(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_GE(now.Played(), 5);
}

TEST(RunOffTwin, SameButtonsAsTheOldTaskWhereTheFloorNeverEnds)
{
    TestWorld old;
    old.Floor(0, 400).Abe(300);
    OldRunOffTask oldTask(true);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    now.Floor(0, 400).Abe(300);
    std::unique_ptr<Task> action = MakeRunOffTask(true);
    EXPECT_FALSE(now.PlayTask(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_EQ(now.Played(), 45);
}

TEST(RunThroughTwin, SameButtonsAsTheOldTask)
{
    for (const bool easesIntoADoor : {false, true})
    {
        TestWorld old;
        old.Floor(0, 400).Abe(12);
        OldRunThroughTask oldTask(false, 250, 100, easesIntoADoor);
        EXPECT_TRUE(old.PlayTask(oldTask));

        TestWorld now;
        now.Floor(0, 400).Abe(12);
        std::unique_ptr<Task> action = MakeRunThroughTask(false, 250, 100, easesIntoADoor);
        EXPECT_TRUE(now.PlayTask(*action));
        EXPECT_TRUE(TestWorld::SameButtons(old, now));
        EXPECT_GT(now.Played(), 3);
    }
}

TEST(RunThroughTwin, SameButtonsAsTheOldTaskWhereItNeverGetsThere)
{
    TestWorld old;
    old.Floor(0, 400).Abe(300);
    OldRunThroughTask oldTask(true, 100, 200, false);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    now.Floor(0, 400).Abe(300);
    std::unique_ptr<Task> action = MakeRunThroughTask(true, 100, 200, false);
    EXPECT_FALSE(now.PlayTask(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

static void FloorWithALedgeToJumpUpTo(TestWorld& world)
{
    world.Map().mLines.push_back(Line(0, 100, 100, 100, 0));
    world.Map().mLines.push_back(Line(140, 40, 300, 40, 0));
    NavFeature ledge = Feature(FeatureKind::eEdge, 147, 40, 171, 64);
    ledge.mDir = 1;
    world.Map().mFeatures.push_back(ledge);
    world.Abe(62);
}

static s32 TheRunningJump(const NavGraph& map)
{
    for (s32 i = 0; i < static_cast<s32>(map.Edges().size()); i++)
    {
        if (map.Edges()[i].mKind == EdgeKind::eRunJump)
        {
            return i;
        }
    }
    return -1;
}

TEST(RunJumpUpTwin, DISABLED_SameButtonsAsTheOldTask)
{
    TestWorld old;
    FloorWithALedgeToJumpUpTo(old);
    const s32 jump = TheRunningJump(old.Bot().Nav());
    ASSERT_GE(jump, 0);
    OldRunJumpUpTask oldTask(jump);
    const bool oldDone = old.PlayTask(oldTask);

    TestWorld now;
    FloorWithALedgeToJumpUpTo(now);
    std::unique_ptr<Task> action = MakeRunJumpUpTask(jump);
    EXPECT_EQ(now.PlayTask(*action), oldDone);
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_GT(now.Played(), 0);
}

TEST(RunJumpUpTwin, SameButtonsAsTheOldTaskWithNoSuchJump)
{
    TestWorld old;
    FloorWithALedgeToJumpUpTo(old);
    OldRunJumpUpTask oldTask(-1);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    FloorWithALedgeToJumpUpTo(now);
    std::unique_ptr<Task> action = MakeRunJumpUpTask(-1);
    EXPECT_FALSE(now.PlayTask(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

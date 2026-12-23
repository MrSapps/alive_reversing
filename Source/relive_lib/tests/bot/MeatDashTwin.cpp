// The old MeatDashTask, kept only while its twin is proven (deleted with the old class)
#include "TestWorld.hpp"
#include "../../Bot/Actions/TaskHelpers.hpp"
#include "../../Bot/Moves/Throw.hpp"
#include "../../Bot/Moves/GoTo.hpp"
#include "../../Bot/Domain.hpp"
#include "../../Bot/ThrowArc.hpp"
#include "../../Bot/Bot.hpp"
#include "../../Bot/Actions/Paramites/Table.hpp"

namespace Bot {


// AO: from the cell at, meat thrown over the screen's edge onto the floor of the Paramites by the hoist up of edge up, and
// at a run past them as they eat to that hoist, and up it (Domain: eMeatDash)
class OldMeatDashTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    OldMeatDashTask(s32 at, s32 up, u32 throwKind)
        : mAt(at)
        , mUp(up)
        , mThrow(throwKind)
    {
    }
    ~OldMeatDashTask() override;
    std::string Name() const override
    {
        return "Meat over to the Paramites and up the hoist";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mAt;
    s32 mUp;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell, 1 the throw, 2 till it is gone, 3 the run and up
    s32 mPhase = 0;
    s32 mWaits = 0;
};



OldMeatDashTask::~OldMeatDashTask() = default;

TaskStep OldMeatDashTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mUp < 0 || mUp >= static_cast<s32>(nav.Edges().size()) || mAt < 0 || mAt >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cells");
    }
    const NavEdge& up = nav.Edges()[mUp];
    const NavNode& foot = nav.Nodes()[up.mFrom];
    const NavNode& top = nav.Nodes()[up.mTo];
    const ThrowSpot::Kind kind = static_cast<ThrowSpot::Kind>(mThrow / 2);
    const bool faceLeft = (mThrow & 1) != 0;
    if (mPhase == 0)
    {
        if (world.mRocks <= 0)
        {
            return TaskStep::Failed("no meat");
        }
        if (bot.AbeNode() != mAt)
        {
            if (!mGo)
            {
                mGo = GoToNode(mAt);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != mAt)
            {
                return TaskStep::Failed("not at the cell the meat is thrown from");
            }
        }
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        // (stood up: thrown crouched, it goes a cell or two. Measured, from 2488,1760 in the Paramonian Temple's path 4.)
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // (it comes to hand over a few frames, and goes when a direction is held as well, as MeatCornerTask's)
        mPhase = 1;
        bot.Log("meat over to the Paramites by " + std::to_string(foot.mX) + " from " + std::to_string(abe.mX) + ", throw " + std::to_string(static_cast<s32>(kind)));
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(kind, abe.mFacingLeft)));
    }
    if (mPhase == 2)
    {
        // (the throw played out)
        if (abe.mMove != Move::eIdle && ++mWaits < 60)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // At a run to the hoist's foot, let go to slide to a stop there, and up held as he stands (Pilot's slide, as
        // RollBallTask's)
        mPhase = 3;
        mWaits = 0;
        bot.Log("at a run to " + std::to_string(foot.mX) + " and up the hoist as they eat");
        Prim run = Prim::MoveTo(foot.mX, Gait::eRun);
        run.mSlide = true;
        run.mAfter = Btn::eUp;
        return TaskStep::Do(run);
    }
    if (abe.mY <= top.mY + 5 && abe.Settled() && abe.mMove != Move::eHang)
    {
        return TaskStep::Done();
    }
    if (abe.mMove == Move::eHang)
    {
        // (hung from the ledge: up again to climb onto it)
        return TaskStep::Do(Prim::Press(Btn::eUp, 12));
    }
    if (abe.mY > foot.mY - 5 && abe.Settled() && ++mWaits > 4)
    {
        // (stood at its foot without going up: up again)
        mWaits = 0;
        return TaskStep::Do(Prim::Press(Btn::eUp, 12));
    }
    if (++mWaits > 200)
    {
        return TaskStep::Failed("not up the hoist");
    }
    return TaskStep::Do(Prim::Wait(1));
}


} // namespace Bot

// A floor with a hoist up to a ledge, meat in hand
static void MeatRoom(TestWorld& world, s32 meat, s32 abeAt = 12)
{
    world.Floor(0, 400).Abe(abeAt);
    world.Map().mLines.push_back(Line(250, 0, 400, 0, 0));
    world.Map().mFeatures.push_back(Feature(FeatureKind::eHoist, 300, 0, 324, 95));
    world.HoistUp(300, 0);
    BotTestAccess::TheWorld(world.Bot()).mRocks = meat;
}

static s32 TheHoistUp(TestWorld& world)
{
    const NavGraph& map = world.Bot().Nav();
    s32 hoist = -1;
    for (s32 i = 0; i < static_cast<s32>(map.Edges().size()); i++)
    {
        hoist = map.Edges()[i].mKind == EdgeKind::eHoistUp ? i : hoist;
    }
    return hoist;
}

TEST(MeatDashTwin, DISABLED_SameButtonsAsTheOldTask)
{
    TestWorld old;
    MeatRoom(old, 2, 137);
    OldMeatDashTask oldTask(NodeNear(old.Bot().Nav(), 137, 100), TheHoistUp(old), static_cast<u32>(ThrowSpot::eForward) * 2);
    const bool oldEnded = old.PlayTask(oldTask); // (the test world's slide runs past the hoist: both play on to the same end)

    TestWorld now;
    MeatRoom(now, 2, 137);
    std::unique_ptr<Action> action = MakeMeatDash(NodeNear(now.Bot().Nav(), 137, 100), TheHoistUp(now), static_cast<u32>(ThrowSpot::eForward) * 2);
    EXPECT_EQ(now.Play(*action), oldEnded);
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_GT(now.Played(), 6); // (the throw, the run to the hoist, up it)
}

TEST(MeatDashTwin, SameButtonsAsTheOldTaskWhereThereIsNoMeat)
{
    TestWorld old;
    MeatRoom(old, 0);
    OldMeatDashTask oldTask(NodeNear(old.Bot().Nav(), 187, 100), TheHoistUp(old), 0);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    MeatRoom(now, 0);
    std::unique_ptr<Action> action = MakeMeatDash(NodeNear(now.Bot().Nav(), 187, 100), TheHoistUp(now), 0);
    EXPECT_FALSE(now.Play(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

TEST(MeatDashTwin, SameButtonsAsTheOldTaskWhereTheHoistIsNotThere)
{
    TestWorld old;
    MeatRoom(old, 2);
    OldMeatDashTask oldTask(NodeNear(old.Bot().Nav(), 187, 100), 9999, 0);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    MeatRoom(now, 2);
    std::unique_ptr<Action> action = MakeMeatDash(NodeNear(now.Bot().Nav(), 187, 100), 9999, 0);
    EXPECT_FALSE(now.Play(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

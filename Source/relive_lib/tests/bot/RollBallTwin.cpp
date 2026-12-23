// The old task, kept only while its twin is proven (deleted with the old class's removal)
#include "TestWorld.hpp"
#include "../../Bot/Actions/TaskHelpers.hpp"

namespace Bot {

class OldRollBallTask final : public Task
{
public:
    OldRollBallTask(u32 ball, s32 up, s32 before)
        : mBall(ball)
        , mUp(up)
        , mBefore(before)
    {
    }
    ~OldRollBallTask() override;
    std::string Name() const override
    {
        return "Set off RollingBall#" + std::to_string(mBall);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mBall;
    s32 mUp;
    s32 mBefore;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell before the plate, 1 onto the plate, 2 away, 3 up
    s32 mPhase = 0;
    s32 mWaits = 0;
};


OldRollBallTask::~OldRollBallTask() = default;

TaskStep OldRollBallTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* ball = world.Find(mBall);
    if (!ball || mUp < 0 || mUp >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("no such entity");
    }
    const NavEdge& up = nav.Edges()[mUp];
    const NavNode& foot = nav.Nodes()[up.mFrom];
    const NavNode& top = nav.Nodes()[up.mTo];
    const NavNode& before = nav.Nodes()[mBefore];
    const s32 dir = ball->mInputs[0];
    const s32 plateX = before.mX - dir * NavGraph::GridStep(before.mHalf);
    if (mPhase == 0)
    {
        if (world.Switch(ball->mSwitch, true) != 0)
        {
            return TaskStep::Failed("the ball is gone already");
        }
        if (bot.AbeNode() != mBefore)
        {
            if (!mGo)
            {
                mGo = GoToNode(mBefore);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != mBefore)
            {
                return TaskStep::Failed("not at the cell before the plate");
            }
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 1;
        bot.Log("onto the plate at " + std::to_string(plateX) + " for the rolling ball at " + std::to_string(ball->CentreX()));
        return TaskStep::Do(Prim::MoveTo(plateX, Gait::eWalk));
    }
    if (mPhase == 1)
    {
        // At a run to the hoist's foot, let go to slide to a stop there, and up held as he stands (Pilot's slide)
        mPhase = 2;
        bot.Log("at a run from the ball to " + std::to_string(foot.mX) + " and up the hoist");
        Prim run = Prim::MoveTo(foot.mX, Gait::eRun);
        run.mSlide = true;
        run.mAfter = Btn::eUp;
        return TaskStep::Do(run);
    }
    if (mPhase == 2)
    {
        if (abe.mY <= top.mY + 5 && abe.Settled())
        {
            return TaskStep::Done();
        }
        if (abe.mY > foot.mY - 5 && abe.Settled() && ++mWaits > 4)
        {
            // (stood at its foot without going up: up again)
            mWaits = 0;
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        if (++mWaits > 200)
        {
            return TaskStep::Failed("not up out of the ball's way");
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    return TaskStep::Failed("lost its place");
}


} // namespace Bot



void RollingBallRoom(TestWorld& world);

TEST(RollBallTwin, DISABLED_SameButtonsAsTheOldTask)
{
    TestWorld now;
    RollingBallRoom(now);
    PossibleAction offer = now.FirstOffer(FindRollBall);
    EXPECT_TRUE(now.Play(*offer.mMake()));

    TestWorld old;
    RollingBallRoom(old);
    old.Offered(FindRollBall); // (builds the world)
    const NavGraph& map = old.Bot().Nav();
    s32 hoist = -1;
    for (s32 i = 0; i < static_cast<s32>(map.Edges().size()); i++)
    {
        hoist = map.Edges()[i].mKind == EdgeKind::eHoistUp ? i : hoist;
    }
    OldRollBallTask task(1500, hoist, offer.mNeeds.front().mA);
    EXPECT_TRUE(old.PlayTask(task));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_GT(now.Played(), 4);
}

// The old KnockSackTask, kept only while its twin is proven (deleted with the old class)
#include "TestWorld.hpp"
#include "../../Bot/Actions/TaskHelpers.hpp"
#include "../../Bot/Moves/Throw.hpp"
#include "../../Bot/Moves/GoTo.hpp"
#include "../../Bot/Domain.hpp"
#include "../../Bot/ThrowArc.hpp"
#include "../../Bot/Bot.hpp"
#include "../../Bot/Actions/Items/Table.hpp"

namespace Bot {


// AO: a rock thrown from a cell at a honey sack hung over honey the beast eats, and off that screen at a run from the bees
// that come out of it: they set upon the beast on their way, and it gives the honey up (Domain: eKnockSack). Paramonia's
// path 2: "Toss a rock into the bee hive then run to the right".
class OldKnockSackTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    OldKnockSackTask(u32 sack, s32 at, s32 throwKind)
        : mSack(sack)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~OldKnockSackTask() override;
    std::string Name() const override
    {
        return "Knock down HoneySack#" + std::to_string(mSack);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSack;
    s32 mAt;
    s32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting there, 1 the rock in hand, 2 thrown, 3 off at a run, 4 waiting the bees out
    s32 mPhase = 0;
    s32 mWaits = 0;
};



OldKnockSackTask::~OldKnockSackTask() = default;

TaskStep OldKnockSackTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* sack = world.Find(mSack);
    if (!sack)
    {
        return TaskStep::Failed("no such entity");
    }
    const ThrowSpot::Kind kind = static_cast<ThrowSpot::Kind>(mThrow / 2);
    const bool faceLeft = (mThrow & 1) != 0;
    if (mPhase == 0)
    {
        if (sack->mGone)
        {
            return TaskStep::Done();
        }
        if (world.mRocks <= 0)
        {
            return TaskStep::Failed("out of rocks");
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
                return TaskStep::Failed("not at the cell the sack is hit from");
            }
        }
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // (the rock comes to hand over a few frames, and goes when a direction is held as well, as BlowMineTask's)
        mPhase = 1;
        bot.Log("throwing a rock at the honey sack at " + std::to_string(sack->mX1) + "," + std::to_string(sack->mY1) + ", throw " + std::to_string(static_cast<s32>(kind)));
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWaits = 0;
        mGo.reset();
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(kind, abe.mFacingLeft)));
    }
    if (mPhase == 2)
    {
        // (it falls some 70 frames after the hit, HoneySack's eSetFallAnimation_1: off at once, the bees come out of it at
        // him when it lands. Measured: stood still at 1539,322 he was stung to death; off at a run to the next screen
        // he was not, and the beast was set upon and gave the honey up.)
        // (to any cell of another screen at his height, by the way there: the floor he throws from may end on the sack's
        // screen, Paramonia's path 2, thrown from 1439,322 left of the lift with the way off over its platform)
        if (!mGo)
        {
            const s32 cam = nav.CameraOf(sack->mX1, sack->mY1);
            const s32 fromY = abe.mY;
            const NavGraph* graph = &nav;
            mGo = std::make_unique<GoToTask>("off the honey sack's screen", [graph, cam, fromY](s32 n)
                                             {
                                                 const NavNode& c = graph->Nodes()[n];
                                                 // (not a cell by a screen's edge, where a stop slides him over and back: Paramonia's path 2,
                                                 // "run to 2288 (over) ... move timed out" for 4,000 frames)
                                                 return !c.mRide && !c.mHazard && std::abs(c.mY - fromY) <= 30 && graph->CameraOf(c.mX, c.mY - 5) != cam &&
                                                        !graph->AtScreenEdge(n);
                                             });
            mGo->SetHurry(true);
            bot.Log("off the honey sack's screen at a run from the bees");
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("nowhere off the sack's screen to run to");
        }
        mPhase = 3;
        mWaits = 0;
    }
    // Waited out where he is: until no bees are after him and the sack is down (seen fallen, or the beast off the honey:
    // off its screen he no longer sees the sack)
    const bool down = sack->mGone || (world.mMount.mLive && !world.mMount.mEating);
    if (++mWaits > 900 || (mWaits > 120 && world.mBeesAfter.empty()))
    {
        return down ? TaskStep::Done() : TaskStep::Failed("the rock missed the honey sack");
    }
    return TaskStep::Do(Prim::Wait(2));
}


} // namespace Bot

// Two screens of floor, a honey sack hung over it at 300, two rocks in hand
static void SackRoom(TestWorld& world, bool withRocks)
{
    world.Floor(0, 2000).Abe(12);
    world.Add(MakeEntity(EntityKind::eHoneySack, 1500, 300, 40, 340, 80));
    BotTestAccess::TheWorld(world.Bot()).mRocks = withRocks ? 2 : 0;
}

static s32 ThrowFromHere(TestWorld& world)
{
    return NodeNear(world.Bot().Nav(), 187, 100);
}

TEST(KnockSackTwin, DISABLED_SameButtonsAsTheOldTask)
{
    TestWorld old;
    SackRoom(old, true);
    OldKnockSackTask oldTask(1500, ThrowFromHere(old), static_cast<s32>(ThrowSpot::eForward) * 2);
    const bool oldEnded = old.PlayTask(oldTask);

    TestWorld now;
    SackRoom(now, true);
    std::unique_ptr<Action> action = MakeKnockSack(1500, ThrowFromHere(now), static_cast<s32>(ThrowSpot::eForward) * 2);
    EXPECT_EQ(now.Play(*action), oldEnded);
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_GT(now.Played(), 5); // (the walk to the cell, the throw, the run off the screen)
}

TEST(KnockSackTwin, SameButtonsAsTheOldTaskWhereNoRockIsLeft)
{
    TestWorld old;
    SackRoom(old, false);
    OldKnockSackTask oldTask(1500, ThrowFromHere(old), 0);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    SackRoom(now, false);
    std::unique_ptr<Action> action = MakeKnockSack(1500, ThrowFromHere(now), 0);
    EXPECT_FALSE(now.Play(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

TEST(KnockSackTwin, SameButtonsAsTheOldTaskWhereTheSackIsNotThere)
{
    TestWorld old;
    SackRoom(old, true);
    OldKnockSackTask oldTask(9999, ThrowFromHere(old), 0);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    SackRoom(now, true);
    std::unique_ptr<Action> action = MakeKnockSack(9999, ThrowFromHere(now), 0);
    EXPECT_FALSE(now.Play(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

// The old ZoneSlogTask, kept only while its twin is proven (deleted with the old class)
#include "TestWorld.hpp"
#include "../../Bot/Actions/TaskHelpers.hpp"
#include "../../Bot/Actions/Items/BlowMine.hpp"
#include "../../Bot/Moves/GoTo.hpp"
#include "../../Bot/Domain.hpp"
#include "../../Bot/ThrowArc.hpp"
#include "../../Bot/Bot.hpp"
#include "../../Bot/Actions/Slogs/Table.hpp"

namespace Bot {


// AO: from the cell mFrom, crouched facing the Slog asleep mSlog (World::mAoSlogsAsleep), a grenade held mCook frames and rolled
// at it, then a roll away the other way, and until it is dead (Domain's ZoneSlogs)
class OldZoneSlogTask final : public Task
{
public:
    OldZoneSlogTask(u32 slog, s32 from, s32 cook)
        : mSlog(slog)
        , mFrom(from)
        , mCook(cook)
    {
    }
    ~OldZoneSlogTask() override;
    std::string Name() const override
    {
        return "Roll a grenade at Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlog;
    s32 mFrom;
    s32 mCook;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell and down, 1 held, 2 thrown, 3 rolled away
    s32 mPhase = 0;
    s32 mWait = 0;
};



OldZoneSlogTask::~OldZoneSlogTask() = default;

TaskStep OldZoneSlogTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* slog = nullptr;
    for (const Entity& e : world.mAoSlogsAsleep)
    {
        slog = e.mId == mSlog ? &e : slog;
    }
    if (!slog || mFrom < 0 || mFrom >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such Slog");
    }
    if (slog->mGone)
    {
        bot.Log("the grenade got Slog#" + std::to_string(mSlog));
        return TaskStep::Done();
    }
    const bool left = slog->CentreX() < nav.Nodes()[mFrom].mX;
    if (mPhase == 0)
    {
        if (world.mRocks <= 0)
        {
            return TaskStep::Failed("no grenade");
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        if (bot.AbeNode() != mFrom)
        {
            if (abe.mMove == Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            mGo = GoToNode(mFrom);
            return Next(bot, "");
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mFacingLeft != left)
        {
            return TaskStep::Do(abe.mMove == Move::eCrouch ? Prim::Press(Btn::eUp) : Prim::Face(left));
        }
        if (abe.mMove != Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        mPhase = 1;
        bot.Log("a grenade for Slog#" + std::to_string(mSlog) + " asleep at " + std::to_string(slog->CentreX()) + ": held " + std::to_string(mCook) + " frames from " +
                std::to_string(abe.mX) + ", rolled at it, and a roll away");
        return TaskStep::Do(Prim::Wait(mCook, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow | (left ? Btn::eLeft : Btn::eRight)));
    }
    if (mPhase == 2)
    {
        // (from his knees: the way away held turns him and rolls him, measured 40 frames to 150 off)
        mPhase = 3;
        return TaskStep::Do(Prim::Wait(40, left ? Btn::eRight : Btn::eLeft));
    }
    if (++mWait < 30)
    {
        return TaskStep::Do(Prim::Wait(4));
    }
    bot.Log("the grenade did not get Slog#" + std::to_string(mSlog));
    return TaskStep::Failed("the grenade missed the Slog");
}


} // namespace Bot

// A floor, a Slog asleep on it at 300, a grenade in hand
static void SlogRoom(TestWorld& world, s32 grenades, bool slogIsGone)
{
    world.Floor(0, 600).Abe(12);
    Entity slog = MakeEntity(EntityKind::eSlog, 1700, 300, 40, 340, 100);
    slog.mGone = slogIsGone;
    BotTestAccess::TheWorld(world.Bot()).mAoSlogsAsleep.push_back(slog);
    BotTestAccess::TheWorld(world.Bot()).mRocks = grenades;
}

TEST(ZoneSlogTwin, DISABLED_SameButtonsAsTheOldTask)
{
    TestWorld old;
    SlogRoom(old, 2, false);
    OldZoneSlogTask oldTask(1700, NodeNear(old.Bot().Nav(), 187, 100), 30);
    const bool oldEnded = old.PlayTask(oldTask);

    TestWorld now;
    SlogRoom(now, 2, false);
    std::unique_ptr<Action> action = MakeZoneSlog(1700, NodeNear(now.Bot().Nav(), 187, 100), 30);
    EXPECT_EQ(now.Play(*action), oldEnded);
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
    EXPECT_GT(now.Played(), 12); // (the walk, down, the grenade, the roll, the roll away, the waits)
}

TEST(ZoneSlogTwin, SameButtonsAsTheOldTaskWhereNoGrenadeIsLeft)
{
    TestWorld old;
    SlogRoom(old, 0, false);
    OldZoneSlogTask oldTask(1700, NodeNear(old.Bot().Nav(), 187, 100), 30);
    EXPECT_FALSE(old.PlayTask(oldTask));

    TestWorld now;
    SlogRoom(now, 0, false);
    std::unique_ptr<Action> action = MakeZoneSlog(1700, NodeNear(now.Bot().Nav(), 187, 100), 30);
    EXPECT_FALSE(now.Play(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

TEST(ZoneSlogTwin, SameButtonsAsTheOldTaskWhereTheSlogIsDeadAlready)
{
    TestWorld old;
    SlogRoom(old, 2, true);
    OldZoneSlogTask oldTask(1700, NodeNear(old.Bot().Nav(), 187, 100), 30);
    EXPECT_TRUE(old.PlayTask(oldTask));

    TestWorld now;
    SlogRoom(now, 2, true);
    std::unique_ptr<Action> action = MakeZoneSlog(1700, NodeNear(now.Bot().Nav(), 187, 100), 30);
    EXPECT_TRUE(now.Play(*action));
    EXPECT_TRUE(TestWorld::SameButtons(old, now));
}

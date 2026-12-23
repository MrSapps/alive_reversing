#include "Table.hpp"
#include "../../Moves/Say.hpp"
#include <cstdlib>

namespace BotAe {

// Have a Mudokon pull a lever: from its screen, hello and work, said when it hears them, and it pulls the lever a cell to either
// side of it (Mudokon.cpp, Brain_4_ListeningToAbe: on work). Done when the lever's switch has changed.
class MudLever final : public Action
{
public:
    static constexpr s32 kMostFrames = 1200;
    static constexpr s32 kFramesBetweenWords = 90;
    static constexpr s32 kFramesBetweenHellosAtScrubbing = 40; // it hears him only in the short break between scrubs
    static constexpr s32 kFramesBetweenHellos = 120;

    MudLever(u32 mud, u32 lever, LeverPlace place)
        : mMud(mud)
        , mLever(lever)
        , mPlace(place)
    {
    }

    std::string Name() const override
    {
        return "Have Mudokon#" + std::to_string(mMud) + " work Lever#" + std::to_string(mLever);
    }
    u32 Subject() const
    {
        return mMud;
    }
    Facts Preconditions(const WorldView&) const
    {
        return {};
    }
    Facts ExpectedResult(const WorldView& world) const
    {
        const Entity* lever = world.Find(mLever);
        return {SwitchIs(lever ? lever->mSwitch : 0, 1)};
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* mud = world.Find(mMud);
        const Entity* lever = world.Find(mLever);
        if (!mud || !lever || mud->mGone)
        {
            return Step::Failed(FailWhy::eOther, "no such Mudokon or lever");
        }
        if (mSwitchAtStart < 0)
        {
            mSwitchAtStart = world.Switch(lever->mSwitch);
        }
        if (world.Switch(lever->mSwitch) != mSwitchAtStart)
        {
            context.Log("Mudokon#" + std::to_string(mMud) + " has pulled Lever#" + std::to_string(mLever));
            return Step::Done();
        }
        const Step near = GetWithinHearing(context, *mud);
        if (!near.IsDone())
        {
            return near;
        }
        if (++mFrames > kMostFrames)
        {
            return Step::Failed(FailWhy::eOther, "the Mudokon would not work the lever");
        }
        const AbeState& abe = world.Abe();
        if (!abe.Settled() || abe.mMove != Move::eIdle)
        {
            return Step::Play(AbeInput::Wait(1));
        }
        // Facing it
        const s32 mudX = mud->mLive ? mud->mLiveX : mud->CentreX();
        if (abe.mFacingLeft != (mudX < abe.mX))
        {
            return Step::Play(AbeInput::Face(mudX < abe.mX));
        }
        return Speak(context, *mud, mudX);
    }

private:
    // What the Mudokon is doing, from its state: the hundreds say what, the rest where in it
    static constexpr s32 kChiselling = 1;
    static constexpr s32 kScrubbing = 2;
    static constexpr s32 kListening = 4;
    static constexpr s32 kListeningToFollow = 4; // the rest of its listening state while it follows him

    static s32 Doing(const Entity& mud)
    {
        return mud.mState / 100;
    }

    // Within two cells of it, listening: it does what it is told only with him that near. In a cage, four; from the floor under its
    // ledge, as far down as that.
    Step GetWithinHearing(ActionContext& context, const Entity& mud)
    {
        const AbeState& abe = context.World().Abe();
        const s32 across = (mPlace == LeverPlace::eInACage ? 4 : 2) * WorldView::CellWidthAt(mud);
        const s32 down = mPlace == LeverPlace::eUnderItsLedge ? 110 : 70;
        const s32 x = mud.CentreX();
        const s32 y = mud.mY2;
        if (std::abs(abe.mX - x) <= across && std::abs(abe.mY - y) <= down)
        {
            return Step::Done();
        }
        const NavGraph* map = &context.World().Map();
        return context.WalkToAnyCell(
            mWalk, [map, x, y, across, down](Cell cell)
            { return WorldView::CellIsNear(*map, cell, x, y, across, down); },
            "to the Mudokon at the lever");
    }

    // Listening: work. Else hello, now and then, and at its work only between strokes (Brain_1_Chisle).
    Step Speak(ActionContext& context, const Entity& mud, s32 mudX)
    {
        const AbeState& abe = context.World().Abe();
        const std::string who = "Mudokon#" + std::to_string(mMud);
        // Caged and further off than it hears work from: follow me, and it comes up to the bars. Stood following him
        // (Brain_4_ListeningToAbe's FollowingIdle_4) it takes work from any way off: the lever beside it is all it looks for.
        if (mPlace == LeverPlace::eInACage && Doing(mud) == kListening && mud.mState % 100 != kListeningToFollow && std::abs(abe.mX - mudX) > 2 * WorldView::CellWidthAt(mud))
        {
            if (mFrames - mFollowedAt > kFramesBetweenWords)
            {
                mFollowedAt = mFrames;
                context.Log("follow me, said to " + who + " in its cage, to come up to the bars by Lever#" + std::to_string(mLever));
                return Step::Play(Say::FollowMe());
            }
            return Step::Play(AbeInput::Wait(1));
        }
        if (Doing(mud) == kListening)
        {
            if (mWordsOfWork++ % kFramesBetweenWords == 0)
            {
                context.Log("work, said to " + who + " by Lever#" + std::to_string(mLever));
                return Step::Play(Say::Work());
            }
            return Step::Play(AbeInput::Wait(1));
        }
        return SpeakToOneAtItsWork(context, mud, who);
    }

    Step SpeakToOneAtItsWork(ActionContext& context, const Entity& mud, const std::string& who)
    {
        if (Doing(mud) == kChiselling && mud.mState % 100 > 2)
        {
            return Step::Play(AbeInput::Wait(1));
        }
        // One scrubbing on its knees hears it only in the short break between scrubs (Brain_2_CrouchScrub's SmallBreak_1)
        if (Doing(mud) == kScrubbing)
        {
            if (mud.mState % 100 == 1 && mFrames - mHelloedAt > kFramesBetweenHellosAtScrubbing)
            {
                mHelloedAt = mFrames;
                context.Log("hello, said to " + who + " in a break from scrubbing");
                return Step::Play(Say::Hello());
            }
            return Step::Play(AbeInput::Wait(1));
        }
        if (mFrames % kFramesBetweenHellos == 1 || mFrames < 3)
        {
            context.Log("hello, said to " + who + " state " + std::to_string(mud.mState));
            return Step::Play(Say::Hello());
        }
        return Step::Play(AbeInput::Wait(1));
    }

    u32 mMud;
    u32 mLever;
    LeverPlace mPlace;
    Walk mWalk;
    s32 mSwitchAtStart = -1;
    s32 mFrames = 0;
    s32 mWordsOfWork = 0;
    s32 mHelloedAt = -1000;
    s32 mFollowedAt = -1000;
};

// Every Mudokon with a lever a cell to its side
void FindMudLever(const WorldView& world, PossibleActions& actions)
{
    for (const Entity* mud : world.Things(EntityKind::eMudokon))
    {
        for (const Entity* lever : world.LeversBeside(*mud))
        {
            actions.Add<MudLever>(mud->mId, lever->mId, LeverPlace::eOnTheFloor);
        }
    }
}

std::unique_ptr<Action> MakeMudLever(u32 mud, u32 lever, LeverPlace place)
{
    return std::make_unique<MudLever>(mud, lever, place);
}

} // namespace BotAe

#include "Table.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Moves/Say.hpp"
#include <cstdlib>
#include <optional>

namespace BotAe {

static constexpr s32 kMostAsks = 1500;
static constexpr s32 kMostHellos = 4;
static constexpr s32 kFramesBetweenHellos = 60;
static constexpr s32 kFramesAfterTheCodeToGiveUp = 90;
static constexpr s32 kWordFrames = 19;              // a word keeps him where he is that long
static constexpr s32 kWordMargin = 60;              // and once begun the Mudokon hears no more than this between two words
static constexpr s32 kExchangeFrames = 50 + 4 * 19 + 30; // the hello, its song back and his code, with time over
static constexpr s32 kClearOfAMineFor = 45;

// Talk to a Mudokon that listens for a code (a ring Mudokon): a hello, then its code said back word by word. Done once it has taken it.
// With a mine going round, it hears him anywhere on its screen, so he talks from where he is and keeps out of the mine's way, begun only
// where the mine leaves time for all of the code (Mudokon::Brain_3_SingSequenceSing, Brain_4_SingSequencePassword).
class RingMud final : public Action
{
public:
    RingMud(u32 mud, Cell standAt)
        : mMud(mud)
        , mAt(standAt)
    {
    }

    std::string Name() const override
    {
        return "Give the code to RingMud #" + std::to_string(mMud);
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const AbeState& abe = world.Abe();
        const Entity* mud = world.Find(mMud);
        const bool dodging = IsDodging(world, mud);
        const std::optional<Step> notReady = GetReadyToTalk(context, mud, dodging);
        if (notReady)
        {
            return *notReady;
        }
        const World::ListenerAt* live = world.LiveListener(*mud);
        // Facing it: some want that, Mudokon's field_198_abe_must_face_mud, which is facing the other way from it
        const bool faceLeft = live ? !live->mFacingLeft : mud->CentreX() < abe.mX;
        if (abe.mFacingLeft != faceLeft)
        {
            return Step::Play(AbeInput::Face(faceLeft));
        }
        // It gave up on what he said, or he got out of the mine's way before it was all said: from its hello again, the code from the start
        if (live && live->mWantsHello)
        {
            mCode = Code();
            mMines.mClearRun = 0;
        }
        if (!mCode.mWords.empty())
        {
            return SayTheCode(context, world, dodging, world.AbeCell());
        }
        if (++mAsks > kMostAsks)
        {
            return Step::Failed(FailWhy::eOther, "the Mudokon didn't take the code");
        }
        if (live && live->mWantsHello && mHellos < kMostHellos && mAsks - mHelloAt > kFramesBetweenHellos)
        {
            return SayHello(context, dodging, world.AbeCell());
        }
        if (live && live->mListens && !mCode.mSaid)
        {
            context.Log("the Mudokon listens: its code, " + std::to_string(live->mSay.size()) + " words");
            mCode.mWords = live->mSay;
            mCode.mSaid = true;
            mCode.mSaying = false;
            mMines.mClearRun = 0;
            return Next(context);
        }
        return AfterTheCode(world, *mud, live);
    }

private:
    // The mine's track fills the room where he talks to it, and he is on its screen
    bool IsDodging(const WorldView& world, const Entity* mud) const
    {
        const NavGraph& nav = world.Map();
        const Cell here = world.AbeCell();
        return mud && world.Bombs().Any() && here >= 0 && nav.Nodes()[here].mHalf == nav.Nodes()[mAt].mHalf &&
               nav.CameraOf(nav.Nodes()[here].mX, nav.Nodes()[here].mY - 5) == nav.CameraOf(mud->CentreX(), mud->mY2 - 5);
    }

    // What it takes before he can talk: nothing left to do, the Mudokon gone, a mine to keep out of the way of, the cell, standing still. Nothing
    // (no step) once he can.
    std::optional<Step> GetReadyToTalk(ActionContext& context, const Entity* mud, bool dodging)
    {
        const WorldView& world = context.World();
        // (the lift kind walks off once it has brought the lift down: its code said, that is done)
        if ((!mud || mud->mGone) && mCode.mSaid)
        {
            return Step::Done();
        }
        if (!mud || mud->mGone)
        {
            return Step::Failed(FailWhy::eOther, "the Mudokon isn't there");
        }
        // Done once he has the ring, or it has taken the code and gone back to waiting: its lever is pulled
        if (mud->mInputs[0] == 1 && world.HasPower(Power::eRing))
        {
            return Step::Done();
        }
        if (dodging)
        {
            const Step away = KeepOutOfTheMinesWay(context, world.AbeCell());
            if (away.IsPlay())
            {
                return away;
            }
        }
        else
        {
            const Step there = context.WalkToCell(mWalk, mAt, "not at the cell beside the Mudokon");
            if (!there.IsDone())
            {
                return there;
            }
        }
        return world.Abe().Settled() ? std::nullopt : std::optional<Step>(Step::Play(AbeInput::Wait(1)));
    }

    // Off to a cell where the mines leave him `frames` frames, if there is one: that is what is played; else Done
    Step RunToRefuge(ActionContext& context, Cell here, s32 frames, const std::string& before, const std::string& after)
    {
        const WorldView& world = context.World();
        const NavGraph& nav = world.Map();
        s32 clear = 0;
        bool rolled = false;
        const s32 refuge = GoToTask::MineRefuge(nav, world.Bombs(), here, frames, &clear, &rolled);
        if (refuge < 0)
        {
            return Step::Done();
        }
        const NavNode& node = nav.Nodes()[refuge];
        context.Log(before + std::to_string(node.mX) + "," + std::to_string(node.mY) + (rolled ? " at a roll" : "") + after + std::to_string(clear) + " frames there");
        mMines.mRefuge = refuge;
        mMines.mRolled = rolled;
        return Step::Play(AbeInput::MoveTo(node.mX, rolled ? Gait::eRoll : Gait::eRun));
    }

    // A mine going round where he talks: to where it is longest in coming, as it comes
    Step KeepOutOfTheMinesWay(ActionContext& context, Cell here)
    {
        const WorldView& world = context.World();
        const NavGraph& nav = world.Map();
        if (mMines.mRefuge >= 0 && here != mMines.mRefuge)
        {
            return Step::Play(AbeInput::MoveTo(nav.Nodes()[mMines.mRefuge].mX, mMines.mRolled ? Gait::eRoll : Gait::eRun));
        }
        mMines.mRefuge = -1;
        if (!world.Abe().Settled())
        {
            return Step::Play(AbeInput::Wait(1));
        }
        const s32 clearHere = GoToTask::MinesClearFor(nav, world.Bombs(), here, 0, kClearOfAMineFor);
        return clearHere <= kClearOfAMineFor ? RunToRefuge(context, here, clearHere + 1, "a mine comes: off to ", ", clear for ") : Step::Done();
    }

    // The code is said all at once, begun only where the mine leaves time for all of it and for getting out of its way after
    Step SayTheCode(ActionContext& context, const WorldView& world, bool dodging, Cell here)
    {
        const s32 need = static_cast<s32>(mCode.mWords.size()) * kWordFrames + kWordMargin;
        if (dodging && !mCode.mSaying)
        {
            const s32 clear = GoToTask::MinesClearFor(world.Map(), world.Bombs(), here, 0, need);
            // (enough time here, not yet for kSteadyCalls running: waited for where he is)
            if (!GoToTask::IsClearSteadily(mMines.mClearRun, clear, need) && clear > need)
            {
                return Step::Play(AbeInput::Wait(1));
            }
            if (clear <= need)
            {
                const Step away = RunToRefuge(context, here, need + 1, "off to ", " to say the code, clear of the mine for ");
                return away.IsPlay() ? away : Step::Play(AbeInput::Wait(1));
            }
        }
        mCode.mSaying = true;
        const u32 word = mCode.mWords.front();
        mCode.mWords.erase(mCode.mWords.begin());
        return Step::Play(Say::CodeWord(word));
    }

    // With a mine going round: from where it is clear long enough for all of it, at once there if there is such a place
    Step SayHello(ActionContext& context, bool dodging, Cell here)
    {
        const WorldView& world = context.World();
        if (dodging && GoToTask::MinesClearFor(world.Map(), world.Bombs(), here, 0, kExchangeFrames) <= kExchangeFrames)
        {
            const Step away = RunToRefuge(context, here, kExchangeFrames + 1, "off to ", " to talk to the Mudokon, clear of the mine for ");
            return away.IsPlay() ? away : Step::Play(AbeInput::Wait(1));
        }
        mHellos++;
        mHelloAt = mAsks;
        return Step::Play(Say::QuickHello());
    }

    // Its code taken, it goes and pulls its lever: done as soon as the switch is on, for what it sets going may be on its way to him
    Step AfterTheCode(const WorldView& world, const Entity& mud, const World::ListenerAt* live)
    {
        const s32 lever = mud.mInputs[0] == 0 ? world.LeverOfRingMud(mud) : 0;
        if (mCode.mSaid && lever > 1 && world.RealSwitch(lever) != 0)
        {
            return Step::Done();
        }
        if (mCode.mSaid && live && !live->mListens && mud.mInputs[0] != 1 && ++mAfter > kFramesAfterTheCodeToGiveUp)
        {
            return Step::Done();
        }
        return Step::Play(AbeInput::Wait(2));
    }

    // Where he keeps out of the way of a mine that comes by (-1: none), whether it is rolled to, and the calls in a row that the code could begin
    struct Mines
    {
        Cell mRefuge = -1;
        bool mRolled = false;
        s32 mClearRun = 0;
    };
    // The code of the Mudokon, as the buttons that say it: what is left to say, whether it was taken, whether the first word was said
    // (the rest go on at once)
    struct Code
    {
        std::vector<u32> mWords;
        bool mSaid = false;
        bool mSaying = false;
    };

    u32 mMud;
    Cell mAt;
    Walk mWalk;
    s32 mAsks = 0;
    s32 mHellos = 0;
    s32 mHelloAt = -1000;
    s32 mAfter = 0;
    Mines mMines;
    Code mCode;
};

std::unique_ptr<Action> MakeRingMud(u32 mud, Cell standAt)
{
    return std::make_unique<RingMud>(mud, standAt);
}

} // namespace BotAe

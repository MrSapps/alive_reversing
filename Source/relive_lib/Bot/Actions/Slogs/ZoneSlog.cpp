#include "Table.hpp"
#include "../ActionTask.hpp"
#include "../../NavGraph.hpp"

namespace Bot {

// AO: a grenade held a while and rolled along the floor at a Slog the map has asleep (one that an invisible switch wakes), from a cell,
// crouched facing it, then a roll away the other way, until it is dead. Each part waits on the game, so it asks for itself.
class ZoneSlog final : public Action
{
public:
    // cookFrames: how long the grenade is held before it is rolled
    ZoneSlog(u32 slog, Cell rollFrom, s32 cookFrames)
        : mSlog(slog)
        , mRollFrom(rollFrom)
        , mCookFrames(cookFrames)
    {
    }

    std::string Name() const override
    {
        return "Roll a grenade at Slog#" + std::to_string(mSlog);
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* slog = world.SlogAsleep(mSlog);
        if (!slog || mRollFrom < 0 || mRollFrom >= static_cast<s32>(world.Map().Nodes().size()))
        {
            return Step::Failed(FailWhy::eOther, "no such Slog");
        }
        if (slog->mGone)
        {
            context.Log("the grenade got Slog#" + std::to_string(mSlog));
            return Step::Done();
        }
        const bool isSlogToTheLeft = slog->CentreX() < world.Map().Nodes()[mRollFrom].mX;
        switch (mPart)
        {
            case Part::eGetInPlace:
                return GetInPlace(context, *slog, isSlogToTheLeft);
            case Part::eGrenadeInHand:
                mPart = Part::eRolled;
                return Step::Play(AbeInput::Wait(8, Btn::eThrow | (isSlogToTheLeft ? Btn::eLeft : Btn::eRight)));
            case Part::eRolled:
                // From his knees the way away held turns him and rolls him: measured 40 frames, to 150 pixels off
                mPart = Part::eRolledAway;
                return Step::Play(AbeInput::Wait(40, isSlogToTheLeft ? Btn::eRight : Btn::eLeft));
            case Part::eRolledAway:
                break;
        }
        if (++mAsksSinceTheRollAway < 30)
        {
            return Step::Play(AbeInput::Wait(4));
        }
        context.Log("the grenade did not get Slog#" + std::to_string(mSlog));
        return Step::Failed(FailWhy::eOther, "the grenade missed the Slog");
    }

private:
    enum class Part : u8
    {
        eGetInPlace,
        eGrenadeInHand,
        eRolled,
        eRolledAway,
    };

    // To the cell, down on his knees facing the Slog and still, then the grenade is held
    Step GetInPlace(ActionContext& context, const Entity& slog, bool isSlogToTheLeft)
    {
        const WorldView& world = context.World();
        const AbeState& abe = world.Abe();
        if (world.Rocks() <= 0)
        {
            return Step::Failed(FailWhy::eOther, "no grenade");
        }
        const Cell goal = mRollFrom;
        const auto isTheCell = [goal](Cell cell)
        { return cell == goal; };
        if (mWalk.UnderWay())
        {
            const Step walked = context.WalkToAnyCell(mWalk, isTheCell);
            if (!walked.IsDone())
            {
                return walked;
            }
        }
        if (!mWalk.HasArrivedAt(world, mRollFrom))
        {
            if (abe.mMove == Move::eCrouch)
            {
                return Step::Play(AbeInput::Press(Btn::eUp));
            }
            const Step walked = context.WalkToAnyCell(mWalk, isTheCell);
            return walked.IsDone() ? Step::Failed(FailWhy::eOther, "not at the cell the grenade is rolled from") : walked;
        }
        if (!abe.Settled())
        {
            return Step::Play(AbeInput::Wait(1));
        }
        if (abe.mFacingLeft != isSlogToTheLeft)
        {
            return Step::Play(abe.mMove == Move::eCrouch ? AbeInput::Press(Btn::eUp) : AbeInput::Face(isSlogToTheLeft));
        }
        if (abe.mMove != Move::eCrouch)
        {
            return Step::Play(AbeInput::Press(Btn::eDown));
        }
        mPart = Part::eGrenadeInHand;
        context.Log("a grenade for Slog#" + std::to_string(mSlog) + " asleep at " + std::to_string(slog.CentreX()) + ": held " + std::to_string(mCookFrames) + " frames from " + std::to_string(abe.mX) + ", rolled at it, and a roll away");
        return Step::Play(AbeInput::Wait(mCookFrames, Btn::eThrow));
    }

    u32 mSlog;
    Cell mRollFrom;
    s32 mCookFrames;
    Part mPart = Part::eGetInPlace;
    s32 mAsksSinceTheRollAway = 0;
    Walk mWalk;
};

std::unique_ptr<Action> MakeZoneSlog(u32 slog, Cell rollFrom, s32 cookFrames)
{
    return std::make_unique<ZoneSlog>(slog, rollFrom, cookFrames);
}

bool IsRollingAGrenadeAtASlog(const Task* task)
{
    return ActionTask::Runs<ZoneSlog>(task);
}

} // namespace Bot

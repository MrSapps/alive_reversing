#include "Table.hpp"
#include "../../Moves/Throw.hpp"

namespace Bot {

// AO: meat thrown to draw a Paramite off the corner of its floor (or to keep it busy), and wait until it goes for it. He throws from
// a cell where the meat lands in the corner; the planner knows the corner's reach, so it says the cell, the way he faces and how.
class MeatCorner final : public Action
{
public:
    static constexpr s32 kMostAsks = 120; // he waits that long for the Paramite to go for the meat

    MeatCorner(u32 paramite, Cell standAt, bool faceLeft, s32 throwKind, s32 side)
        : mParamite(paramite)
        , mStandAt(standAt)
        , mFaceLeft(faceLeft)
        , mThrowKind(throwKind)
        , mCornerSwitch(World::ParamiteCornerSwitch(paramite, side))
    {
    }

    std::string Name() const override
    {
        return "Meat to draw Paramite#" + std::to_string(mParamite) + " off its corner";
    }
    u32 Subject() const
    {
        return mParamite;
    }
    Facts Preconditions(const WorldView&) const
    {
        return {AbeStandsAt({mStandAt, mFaceLeft}), Carries(Item::eThrowable, 1)};
    }
    Facts ExpectedResult(const WorldView&) const
    {
        return {SwitchIs(mCornerSwitch, 1)};
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        switch (mPhase)
        {
            case Phase::eGettingReady:
                return GetReady(context);
            case Phase::eMeatInHand:
                mPhase = Phase::eThrown;
                mAsks = 0;
                return Step::Play(Throw::LetGo(mThrowKind, world.Abe().mFacingLeft));
            case Phase::eThrown:
                break;
        }
        // Until it is after the meat (or the corner is no more to be feared)
        if (world.Switch(mCornerSwitch) != 0)
        {
            context.Log("Paramite #" + std::to_string(mParamite) + " is off its corner");
            return Step::Done();
        }
        if (++mAsks > kMostAsks)
        {
            return Step::Failed(FailWhy::eOther, "the Paramite did not go for the meat");
        }
        return Step::Play(AbeInput::Wait(1));
    }

private:
    enum class Phase : u8
    {
        eGettingReady, // getting there, turned the right way
        eMeatInHand,
        eThrown,
    };

    // To the cell, turned the way the throw goes, still: then the meat comes to his hand
    Step GetReady(ActionContext& context)
    {
        const WorldView& world = context.World();
        const AbeState& abe = world.Abe();
        if (world.Switch(mCornerSwitch) != 0)
        {
            return Step::Done();
        }
        if (world.Rocks() <= 0)
        {
            return Step::Failed(FailWhy::eOther, "no meat");
        }
        if (!mWalk.HasArrivedAt(world, mStandAt))
        {
            const Step walked = context.WalkTo(mWalk, {AbeIsAt(mStandAt)}, 0);
            if (walked.IsPlay())
            {
                return walked;
            }
            if (!walked.IsDone() || !mWalk.HasArrivedAt(world, mStandAt))
            {
                return Step::Failed(FailWhy::eOther, "not at the cell the meat is thrown from");
            }
        }
        if (abe.mFacingLeft != mFaceLeft)
        {
            return Step::Play(AbeInput::Face(mFaceLeft));
        }
        if (!abe.Settled())
        {
            return Step::Play(AbeInput::Wait(2));
        }
        mPhase = Phase::eMeatInHand;
        context.Log("meat for Paramite #" + std::to_string(mParamite) + " from " + std::to_string(abe.mX) + ", throw " + std::to_string(mThrowKind));
        return Step::Play(Throw::TakeInHand());
    }

    u32 mParamite;
    Cell mStandAt;
    bool mFaceLeft;
    s32 mThrowKind;
    s32 mCornerSwitch;
    Walk mWalk;
    Phase mPhase = Phase::eGettingReady;
    s32 mAsks = 0;
};

std::unique_ptr<Action> MakeMeatCorner(u32 paramite, Cell standAt, bool faceLeft, s32 throwKind, s32 side)
{
    return std::make_unique<MeatCorner>(paramite, standAt, faceLeft, throwKind, side);
}

} // namespace Bot

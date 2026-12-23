#include "Table.hpp"
#include "../ActionTask.hpp"
#include "../../Moves/Throw.hpp"

namespace Bot {

static constexpr s32 kMostAsksOffTheMap = 60;
static constexpr s32 kMostAsksForTheMovingBomb = 900;

// Hold a grenade and throw it late, so that it goes off in the air by a security orb (or a moving bomb): to the cell it is thrown from, the
// press that takes it in hand (held a while for the timing), the let go, and a wait to see whether it got the orb. Each part waits on the
// game, so it asks for itself.
class GrenadeOrb final : public Action
{
public:
    // planFrom: a cell of the stretch of floor the plan throws from
    GrenadeOrb(u32 orb, Cell planFrom)
        : mOrb(orb)
        , mPlanFrom(planFrom)
    {
    }

    std::string Name() const override
    {
        return "Burst a grenade by SecurityOrb#" + std::to_string(mOrb);
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        const Entity* orb = world.Find(mOrb);
        if (!orb)
        {
            return Step::Failed(FailWhy::eOther, "no such entity");
        }
        if (orb->mGone)
        {
            return LetTheBlastDieDown(context);
        }
        if (mPart == Part::eThrown)
        {
            return WaitToSeeItGetTheOrb(context);
        }
        if (world.Rocks() <= 0 && mPart == Part::eGetInPlace)
        {
            return Step::Failed(FailWhy::eOther, "no grenade");
        }
        if (mPart == Part::eInHand)
        {
            mPart = Part::eThrown;
            mWait = 0;
            return Step::Play(Throw::LetGo(mKind, world.Abe().mFacingLeft));
        }
        if (mWalk.UnderWay())
        {
            const Step walked = context.WalkToAnyCell(mWalk, [](Cell) { return false; });
            if (walked.IsPlay())
            {
                return walked;
            }
            if (!walked.IsDone() && mWalkingTo >= 0)
            {
                mCellsWithNoWay.push_back(mWalkingTo);
            }
        }
        return GetInPlaceAndTakeItInHand(context, *orb);
    }

private:
    enum class Part : u8
    {
        eGetInPlace,
        eInHand,
        eThrown,
    };

    // Let the blast die down, and up off his knees
    Step LetTheBlastDieDown(ActionContext& context)
    {
        if (mSettle++ < 4)
        {
            return Step::Play(AbeInput::Wait(10));
        }
        if (context.World().Abe().mMove == Move::eCrouch)
        {
            return Step::Play(AbeInput::Press(Btn::eUp));
        }
        context.Log("the grenade got SecurityOrb#" + std::to_string(mOrb));
        return Step::Done();
    }

    // Down off the end of a ledge he would hang in sight, so not there (a Slig shot him on his way down it)
    Step WaitToSeeItGetTheOrb(ActionContext& context)
    {
        const WorldView& world = context.World();
        mWait += 5;
        if (world.Abe().mMove == Move::eIdle && !world.StandsAtTheTopOfAHoistDown())
        {
            return Step::Play(AbeInput::Press(Btn::eDown));
        }
        if (mWait < 130)
        {
            return Step::Play(AbeInput::Wait(5));
        }
        context.Log("the grenade did not get SecurityOrb#" + std::to_string(mOrb));
        return Step::Failed(FailWhy::eOther, "the grenade missed");
    }

    Step GetInPlaceAndTakeItInHand(ActionContext& context, const Entity& orb)
    {
        const WorldView& world = context.World();
        const AbeState& abe = world.Abe();
        if (world.AbeCell() < 0 || abe.mMove == Move::eHang)
        {
            return ++mLost > kMostAsksOffTheMap ? Step::Failed(FailWhy::eOther, "off the nav graph") : Step::Play(abe.mMove == Move::eHang ? AbeInput::Press(Btn::eUp) : AbeInput::Wait(4));
        }
        mLost = 0;
        const WorldView::GrenadeShot shot = world.BestShotAtTheOrb(mOrb, mPlanFrom, mCellsWithNoWay);
        if (!shot.mFound)
        {
            return Step::Failed(FailWhy::eOther, "nowhere to throw a grenade at the orb from");
        }
        if (!mWalk.HasArrivedAt(world, shot.mCell))
        {
            const Cell goal = shot.mCell;
            mWalkingTo = goal;
            const Step walked = context.WalkToAnyCell(mWalk, [goal](Cell cell)
                                                      { return cell == goal; });
            if (walked.IsPlay())
            {
                return walked;
            }
            if (!walked.IsDone())
            {
                mCellsWithNoWay.push_back(goal);
            }
            return Next(context);
        }
        if (!abe.Settled())
        {
            return Step::Play(AbeInput::Wait(2));
        }
        if (abe.mMove == Move::eCrouch)
        {
            return Step::Play(AbeInput::Press(Btn::eUp));
        }
        if (abe.mFacingLeft != shot.mFacesLeft)
        {
            return Step::Play(AbeInput::Face(shot.mFacesLeft));
        }
        // A moving bomb is waited for at its stopper: there, still, it waits 30 frames at least, and the grenade's flight is timed to that
        if (shot.mIsForAMovingBomb && !world.MovingBombIsInTimeForTheGrenade(shot))
        {
            if (++mBombWaits > kMostAsksForTheMovingBomb)
            {
                return Step::Failed(FailWhy::eOther, "the moving bomb never came to its stopper with time for the grenade");
            }
            return Step::Play(AbeInput::Wait(1));
        }
        mPart = Part::eInHand;
        mKind = shot.mKind;
        context.Log(std::string(shot.mIsForAMovingBomb ? "a grenade for the moving bomb #" : "a grenade for SecurityOrb#") + std::to_string(mOrb) + " (at " + std::to_string(orb.mX1) + "," + std::to_string(orb.mY1) + "): from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", throw " + std::to_string(mKind) + " held " + std::to_string(shot.mHold) + " frames, to go off at " + std::to_string(shot.mAtX) + "," + std::to_string(shot.mAtY));
        return Step::Play(AbeInput::Wait(8 + shot.mHold, Btn::eThrow));
    }

    u32 mOrb;
    Cell mPlanFrom;
    Part mPart = Part::eGetInPlace;
    Walk mWalk;
    Cell mWalkingTo = -1;
    std::vector<Cell> mCellsWithNoWay;
    s32 mWait = 0;
    s32 mSettle = 0;
    s32 mLost = 0;
    s32 mKind = 0;
    // The asks waited for a moving bomb
    s32 mBombWaits = 0;
};

std::unique_ptr<Action> MakeGrenadeOrb(u32 orb, Cell planFrom)
{
    return std::make_unique<GrenadeOrb>(orb, planFrom);
}

bool IsThrowingAGrenadeByAnOrb(const Task* task)
{
    return ActionTask::Runs<GrenadeOrb>(task);
}

} // namespace Bot

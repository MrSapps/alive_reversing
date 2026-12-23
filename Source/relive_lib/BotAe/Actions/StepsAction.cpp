#include "StepsAction.hpp"

namespace BotAe {

StepsAction::StepsAction(const std::string& name, u32 subject)
    : mName(name)
    , mSubject(subject)
{
}

std::string StepsAction::Name() const
{
    return mName;
}

u32 StepsAction::Subject() const
{
    return mSubject;
}

Facts StepsAction::Preconditions(const WorldView&) const
{
    return {};
}

Facts StepsAction::ExpectedResult(const WorldView&) const
{
    return {};
}

bool StepsAction::IsStill(const WorldView& world)
{
    return world.Abe().Settled();
}

ActionStep StepsAction::GoTo(Cell cell, const std::string& failure) const
{
    ActionStep step;
    step.mKind = ActionStep::Kind::eGoTo;
    step.mCell = cell;
    step.mFailure = failure;
    return step;
}

// One ask: the steps from the first that is not over, until one has something to play, fails, or they are all over
Step StepsAction::Next(ActionContext& context)
{
    if (!mMade)
    {
        mSteps = StepsToTake(context.World());
        mMade = true;
    }
    while (mAt < mSteps.size())
    {
        ActionStep& step = mSteps[mAt];
        const Asked asked = Ask(step, context);
        if (!asked.mOver)
        {
            return asked.mAnswer;
        }
        if (!step.mLine.empty())
        {
            context.Log(step.mLine);
        }
        if (step.mLineOf)
        {
            context.Log(step.mLineOf(context.World()));
        }
        mAt++;
        mAsks = 0;
        if (asked.mAnswer.IsPlay())
        {
            return asked.mAnswer; // (a Do plays its input as it is over)
        }
    }
    return Step::Done();
}

StepsAction::Asked StepsAction::Ask(ActionStep& step, ActionContext& context)
{
    switch (step.mKind)
    {
        case ActionStep::Kind::eGoTo:
            return AskWalk(step, context);
        case ActionStep::Kind::eWaitUntil:
            return AskWait(step, context.World());
        case ActionStep::Kind::eDo:
            break;
    }
    return {true, Step::Play(step.mInput(context.World()))};
}

// Where he is on the cell the step is over; elsewhere he walks there, and a walk that ends short of it fails
StepsAction::Asked StepsAction::AskWalk(ActionStep& step, ActionContext& context)
{
    if (!mWalk.UnderWay() && context.World().AbeCell() == step.mCell)
    {
        return {true, Step::Done()};
    }
    const Cell cell = step.mCell;
    const Step walked = context.WalkToAnyCell(mWalk, [cell](Cell at)
                                              { return at == cell; });
    if (walked.IsPlay())
    {
        return {false, walked};
    }
    if (walked.mKind == Step::Kind::eFailed || context.World().AbeCell() != cell)
    {
        return {false, Step::Failed(FailWhy::eOther, step.mFailure)};
    }
    return {true, Step::Done()};
}

StepsAction::Asked StepsAction::AskWait(ActionStep& step, const WorldView& world)
{
    if (step.mIsSo(world))
    {
        return {true, Step::Done()};
    }
    if (++mAsks >= step.mGivingUpAfter && step.mGivingUpAfter > 0)
    {
        return {false, Step::Failed(FailWhy::eOther, step.mFailure)};
    }
    return {false, step.mWaiting(world)};
}

} // namespace BotAe

#pragma once

#include "Action.hpp"
#include <functional>
#include <string>
#include <type_traits>
#include <vector>

// An action that is a recipe: a fixed list of steps, played one after the other. The action writes the list once, in StepsToTake; what
// each step asks of the world or plays is a small private method of the action, named for what it is:
//
//     std::vector<ActionStep> StepsToTake(const WorldView& world) override
//     {
//         return {
//             GoTo(mCellBeforeThePlate, "not at the cell before the plate"),
//             Do(&RollBall::StepOntoThePlate),
//             WaitUntil(&RollBall::IsUpOnTheLedge, &RollBall::WaitForTheClimb).GivingUpAfter(200, "not up out of the way"),
//         };
//     }
namespace BotAe {

// One step of a recipe. Made by the functions of StepsAction below.
class ActionStep final
{
public:
    // The n-th time it is asked in vain, the action fails with the text
    ActionStep GivingUpAfter(s32 asks, const std::string& failure) const;
    // A line for the log as the step ends (for a Do: as it plays)
    ActionStep Saying(const std::string& line) const;

private:
    friend class StepsAction;
    enum class Kind : u8
    {
        eGoTo,
        eDo,
        eWaitUntil,
    };
    Kind mKind = Kind::eDo;
    Cell mCell = -1;
    std::function<AbeInput(const WorldView&)> mInput;
    std::function<bool(const WorldView&)> mIsSo;
    std::function<Step(const WorldView&)> mWaiting;
    s32 mGivingUpAfter = 0;
    std::string mFailure;
    std::string mLine;
    std::function<std::string(const WorldView&)> mLineOf;
};

class StepsAction : public Action
{
public:
    // What must be true for the planner to offer it, and what it changes (the planner chooses by them; the steps do the work)
    // (none where the planner is told the cell and does not look for the action)
    virtual Facts Preconditions(const WorldView& world) const;
    virtual Facts ExpectedResult(const WorldView& world) const;

    std::string Name() const final;
    Step Next(ActionContext& context) override;
    // What it is done to: the id of the thing, or the cell
    u32 Subject() const;

protected:
    StepsAction(const std::string& name, u32 subject);
    // The list, made when the action is first asked (so from the world as it is then)
    virtual std::vector<ActionStep> StepsToTake(const WorldView& world) = 0;

    // Walk to the cell; where he is on it, nothing is done. A walk that ends elsewhere fails with the text.
    ActionStep GoTo(Cell cell, const std::string& failure) const;
    // Play the input (an AbeInput, or a method of the action that gives one), then on to the next step
    template <class Input>
    ActionStep Do(Input input)
    {
        ActionStep step;
        step.mKind = ActionStep::Kind::eDo;
        step.mInput = AsInput(input);
        return step;
    }
    // The same, with the line for the log made as it plays (a method of the action that gives the text)
    template <class Input, class Line>
    ActionStep Do(Input input, Line line)
    {
        ActionStep step = Do(input);
        step.mLineOf = Bind<std::string>(line);
        return step;
    }
    // Ask again until the condition (a method of the action, or a plain function) is so; each ask plays what the second says: an
    // AbeInput, or a method of the action that gives a Step (a play, or a failure)
    template <class Condition, class Waiting>
    ActionStep WaitUntil(Condition isSo, Waiting whileWaiting)
    {
        ActionStep step;
        step.mKind = ActionStep::Kind::eWaitUntil;
        step.mIsSo = Bind<bool>(isSo);
        step.mWaiting = AsWaiting(whileWaiting);
        return step;
    }
    // He is still: not in a move, not turning
    static bool IsStill(const WorldView& world);

private:
    template <class Method>
    struct OwnerOf;
    template <class Owner, class Result, class... Arguments>
    struct OwnerOf<Result (Owner::*)(Arguments...)>
    {
        using type = Owner;
    };
    template <class Owner, class Result, class... Arguments>
    struct OwnerOf<Result (Owner::*)(Arguments...) const>
    {
        using type = Owner;
    };

    // A method of the action, or a plain function, as something that is asked of the world
    template <class Result, class Callable>
    std::function<Result(const WorldView&)> Bind(Callable callable)
    {
        if constexpr (std::is_member_function_pointer_v<Callable>)
        {
            using Owner = typename OwnerOf<Callable>::type;
            Owner* owner = static_cast<Owner*>(this);
            return [owner, callable](const WorldView& world)
            { return (owner->*callable)(world); };
        }
        else
        {
            return callable;
        }
    }
    template <class Input>
    std::function<AbeInput(const WorldView&)> AsInput(Input input)
    {
        if constexpr (std::is_same_v<Input, AbeInput>)
        {
            return [input](const WorldView&)
            { return input; };
        }
        else
        {
            return Bind<AbeInput>(input);
        }
    }
    template <class Waiting>
    std::function<Step(const WorldView&)> AsWaiting(Waiting waiting)
    {
        if constexpr (std::is_same_v<Waiting, AbeInput>)
        {
            return [waiting](const WorldView&)
            { return Step::Play(waiting); };
        }
        else
        {
            return Bind<Step>(waiting);
        }
    }

    // What came of asking one step: it is over (go on to the next), or this is what to answer
    struct Asked final
    {
        bool mOver = false;
        Step mAnswer;
    };
    Asked Ask(ActionStep& step, ActionContext& context);
    Asked AskWalk(ActionStep& step, ActionContext& context);
    Asked AskWait(ActionStep& step, const WorldView& world);

    std::string mName;
    u32 mSubject;
    std::vector<ActionStep> mSteps;
    bool mMade = false;
    std::size_t mAt = 0;
    s32 mAsks = 0;
    Walk mWalk;
};

} // namespace BotAe

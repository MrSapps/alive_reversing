#include "../Task.hpp"
#include "Action.hpp"
#include "../Bot.hpp"

namespace Bot {

Step Step::Play(const AbeInput& move)
{
    Step step;
    step.mKind = Kind::ePlay;
    step.mMove = move;
    return step;
}

Step Step::Done()
{
    return {};
}

Step Step::Failed(FailWhy why, const std::string& text, u32 flags)
{
    Step step;
    step.mKind = Kind::eFailed;
    step.mWhy = why;
    step.mText = text;
    step.mFlags = flags;
    return step;
}

bool Step::IsPlay() const
{
    return mKind == Kind::ePlay;
}

bool Step::IsDone() const
{
    return mKind == Kind::eDone;
}

Walk::Walk() = default;

Walk::Walk(const Walk&)
{
}

Walk::~Walk() = default;

bool Walk::UnderWay() const
{
    return mGo != nullptr;
}

bool Walk::HasArrivedAt(const WorldView& world, Cell cell) const
{
    return !UnderWay() && world.AbeCell() == cell; // the one place that asks it
}

void Walk::Forget()
{
    mGo.reset();
}

UseInProgress::UseInProgress() = default;

UseInProgress::UseInProgress(const UseInProgress&)
{
}

UseInProgress::~UseInProgress() = default;

void UseInProgress::Forget()
{
    mUse.reset();
}

ActionContext::ActionContext(Bot& bot, const std::string& lastFailed)
    : mBot(bot)
    , mWorld(bot)
    , mLastFailed(lastFailed)
{
}

const WorldView& ActionContext::World() const
{
    return mWorld;
}

Step ActionContext::WalkTo(Walk& walk, const Facts& needs, s32 standFrames, bool beginsClean)
{
    Cell at = -1;
    for (const Fact& fact : needs)
    {
        at = fact.mKind == Fact::Kind::eAbeIsAt ? fact.mA : at;
    }
    const bool begins = !walk.mGo;
    if (begins)
    {
        walk.mGo = std::make_unique<GoToTask>("GoTo node", [at](s32 n)
                                              { return n == at; });
        if (standFrames > 0)
        {
            walk.mGo->SetStand(standFrames);
        }
    }
    const TaskStep step = walk.mGo->Next(mBot, begins && beginsClean ? std::string() : mLastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return Step::Play(step.mPrim);
    }
    walk.mGo.reset();
    return step.mKind == TaskStep::Kind::eFailed ? Step::Failed(step.mFail, step.mWhy, step.mFlags) : Step::Done();
}

Step ActionContext::WalkToCell(Walk& walk, Cell cell, const std::string& notThere)
{
    if (walk.HasArrivedAt(mWorld, cell))
    {
        return Step::Done();
    }
    const Step walked = WalkTo(walk, {AbeIsAt(cell)}, 0);
    if (!walked.IsDone())
    {
        return walked;
    }
    return walk.HasArrivedAt(mWorld, cell) ? walked : Step::Failed(FailWhy::eOther, notThere);
}

void ActionContext::SetGoalStandFrames(s32 frames)
{
    mBot.SetGoalStandFrames(frames);
}

Window ActionContext::WhenSafe(const AbeInput& move, const Facts& /*changes*/, WhenRule carried, AskDoor* door)
{
    if (carried)
    {
        return carried(mWorld);
    }
    if (door)
    {
        switch (door->Poll(mBot, move))
        {
            case AskDoor::Reply::eGo:
                return Window::eNow;
            case AskDoor::Reply::eWait:
                return Window::eAsking;
            case AskDoor::Reply::eNoWay:
                return Window::eNever;
            case AskDoor::Reply::eCannot:
                break;
        }
    }
    // (no carried rule: go. What could get at him is the planner's question, asked when the action is offered, as the old task decided
    // it once, at plan time. Only a carried rule or the game's own answer holds an input back.)
    return Window::eNow;
}

Step ActionContext::WalkToAnyCell(Walk& walk, const std::function<bool(Cell)>& isGoal, const std::string& name)
{
    if (!walk.mGo)
    {
        walk.mGo = std::make_unique<GoToTask>(name, isGoal);
    }
    const TaskStep step = walk.mGo->Next(mBot, mLastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return Step::Play(step.mPrim);
    }
    walk.mGo.reset();
    return step.mKind == TaskStep::Kind::eFailed ? Step::Failed(step.mFail, step.mWhy, step.mFlags) : Step::Done();
}

Step ActionContext::HurryToAnyCell(Walk& walk, const std::function<bool(Cell)>& isGoal)
{
    if (!walk.mGo)
    {
        walk.mGo = std::make_unique<GoToTask>("GoTo node", isGoal);
        walk.mGo->SetHurry(true);
    }
    return WalkToAnyCell(walk, isGoal);
}

Step ActionContext::Use(UseInProgress& use, u32 thing, s32 want)
{
    if (!use.mUse)
    {
        use.mUse = std::make_unique<UseTask>(thing, want);
    }
    const TaskStep step = use.mUse->Next(mBot, mLastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return Step::Play(step.mPrim);
    }
    use.mUse.reset();
    return step.mKind == TaskStep::Kind::eFailed ? Step::Failed(step.mFail, step.mWhy, step.mFlags) : Step::Done();
}

void ActionContext::Log(const std::string& text)
{
    mBot.Log(text);
}

void ActionContext::HoldOffSlogFlight(u32 frames)
{
    mBot.SlogRun(frames == 0 ? 0 : mBot.Abe().mFrame + frames);
}

PossibleActions::PossibleActions(const WorldView& world)
    : mWorld(world)
{
}

void PossibleActions::Add(u32 subject, const Facts& needs, const Facts& changes, std::function<std::unique_ptr<Action>()> make)
{
    mList.push_back({subject, needs, changes, std::move(make)});
}

const std::vector<PossibleAction>& PossibleActions::All() const
{
    return mList;
}

} // namespace Bot

#include "../Task.hpp"
#include "Action.hpp"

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

Step ActionContext::WalkTo(Walk& walk, const Facts& needs, s32 standFrames)
{
    Cell at = -1;
    for (const Fact& fact : needs)
    {
        at = fact.mKind == Fact::Kind::eAbeIsAt ? fact.mA : at;
    }
    if (!walk.mGo)
    {
        walk.mGo = std::make_unique<GoToTask>("GoTo node", [at](s32 n)
                                              { return n == at; });
        if (standFrames > 0)
        {
            walk.mGo->SetStand(standFrames);
        }
    }
    const TaskStep step = walk.mGo->Next(mBot, mLastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return Step::Play(step.mPrim);
    }
    walk.mGo.reset();
    return step.mKind == TaskStep::Kind::eFailed ? Step::Failed(step.mFail, step.mWhy, step.mFlags) : Step::Done();
}

Window ActionContext::WhenSafe(const AbeInput& /*move*/, const Facts& /*changes*/, WhenRule carried)
{
    if (carried)
    {
        return carried(mWorld);
    }
    return mWorld.ThreatsAt(mWorld.AbeCell()).Any() ? Window::eNever : Window::eNow;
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

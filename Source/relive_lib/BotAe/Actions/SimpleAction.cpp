#include "Action.hpp"
#include "Bridge.hpp"

namespace BotAe {

SimpleAction::SimpleAction(const std::string& name, u32 subject, s32 standFrames)
    : mName(name)
    , mSubject(subject)
    , mStandFrames(standFrames)
{
}

std::string SimpleAction::Name() const
{
    return Bridge::TaskName(mName, mSubject);
}

Facts SimpleAction::Preconditions(const WorldView&) const
{
    return {};
}

Facts SimpleAction::ExpectedResult(const WorldView&) const
{
    return {};
}

WhenRule SimpleAction::CarriedRule() const
{
    return nullptr;
}

bool SimpleAction::AsksTheGame() const
{
    return false;
}

u32 SimpleAction::Subject() const
{
    return mSubject;
}

s32 SimpleAction::Tries() const
{
    return mTries;
}

// "On his feet, facing there" are the one fact of a spot, said as the three it is
static Facts Expanded(const Facts& needs)
{
    Facts out;
    for (const Fact& need : needs)
    {
        if (need.mKind == Fact::Kind::eAbeStandsAt)
        {
            out.insert(out.end(), {AbeIsAt(need.mA), AbeOnFeet(), AbeFaces(need.mB != 0)});
        }
        else
        {
            out.push_back(need);
        }
    }
    return out;
}

// What turns him to what a fact says he is
static AbeInput Fix(const Fact& need, const AbeState& abe)
{
    if (need.mKind == Fact::Kind::eAbeFaces)
    {
        return AbeInput::Face(need.mA != 0);
    }
    return AbeInput::Press(abe.mMove == Move::eHang ? Btn::eDown : Btn::eUp); // (on his feet)
}

Step SimpleAction::Meet(ActionContext& context, const Facts& needs, const Facts& changes)
{
    const WorldView& world = context.World();
    for (const Fact& need : needs)
    {
        const bool walk = need.mKind == Fact::Kind::eAbeIsAt;
        // The walk is asked for once even where he already is: the walk settles him there (about 17 frames) before the input.
        if (world.IsTrue(need) && (mWalked || !walk))
        {
            continue;
        }
        if (!walk)
        {
            mTries++;
            return Step::Play(Fix(need, world.Abe()));
        }
        const Step walked = context.WalkTo(mWalk, needs, mStandFrames);
        if (!walked.IsDone())
        {
            return walked;
        }
        mWalked = true;
        if (!world.IsTrue(need))
        {
            return Step::Failed(FailWhy::eOther, Bridge::NoWay(changes));
        }
    }
    return Step::Done();
}

// One step of a simple action: get ready, see whether it is safe, do it, look whether it worked.
Step SimpleAction::Next(ActionContext& context)
{
    const WorldView& world = context.World();
    const Facts changes = ExpectedResult(world);
    if (world.AreTrue(changes))
    {
        return Step::Done(); // seen in the game, not assumed
    }
    const Step ready = Meet(context, Expanded(Preconditions(world)), changes);
    if (!ready.IsDone())
    {
        return ready;
    }
    if (mTries >= kMaxTries)
    {
        return Step::Failed(FailWhy::eOther, Bridge::NoEffect(changes));
    }
    const AbeInput move = InputToPerform(world);
    switch (context.WhenSafe(move, changes, CarriedRule(), AsksTheGame() ? &mDoor : nullptr))
    {
        case Window::eAsking:
            return Step::Play(AbeInput::Wait(1));
        case Window::eNever:
            return Step::Failed(FailWhy::eOther, "no moment when it is safe: " + mName);
        case Window::eNow:
            break;
    }
    mTries += move.mKind == AbeInput::Kind::eWait && move.mBits == 0 ? 0 : 1; // (a wait with no button is for him to be ready: no try)
    return Step::Play(move);
}

} // namespace BotAe

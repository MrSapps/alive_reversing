#include "Runner.hpp"
#include <algorithm>

// What was done to change a creature or a thing in the way, and changed nothing of it: of no use from where he did it, for as long as that is what it would be done for.
namespace BotCore {

// What it changes for all to see is wanted by nothing: not by the goal, nor by a later step of the plan (a lever is pulled for the lift it calls, not for its switch)
bool Runner::OnlyForWhatItMoves(const Facts& seen) const
{
    const auto wants = [&seen](const Facts& facts) { return std::any_of(facts.begin(), facts.end(), [&seen](const Fact& fact) { return std::find(seen.begin(), seen.end(), fact) != seen.end(); }); };
    bool wanted = wants(mGoal);
    for (std::size_t at = mAt + 1; at < mPlan.mSteps.size(); at++)
    {
        wanted = wanted || wants(mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[at])]->Needs());
    }
    return !wanted;
}

// It was done to change what stands in the way of another action, and that is as it was (a Scrab drawn from its place and back in it): from here it is of no use. Where
// it did change something else it is so the second time: a lift it calls may have been on its way still
void Runner::NoteOfNoUse(const Action& done, const View& view)
{
    const Facts changes = done.Changes();
    const auto changesIt = [&changes](const Never::Stopper& stopper) { return std::find(changes.begin(), changes.end(), Changed(NumberOfGuid(stopper.mTlv))) != changes.end(); };
    std::vector<Never::Stopper> wanted;
    bool changed = false;
    for (const Never& never : mNevers)
    {
        for (const Never::Stopper& stopper : never.mStoppers)
        {
            changesIt(stopper) ? wanted.push_back(stopper) : void();
            changed = changed || (changesIt(stopper) && HasChanged(stopper, view));
        }
    }
    const Facts seen = Observable(changes);
    if (!wanted.empty() && !changed && (seen.empty() || (OnlyForWhatItMoves(seen) && mDoneForNothing[done.Text()]++ > 0)))
    {
        // (nor from where it began: from the next cell it would bring him back here, and so on without end)
        mNoLine.insert({done.Text(), view.CellOf(Who::Abe())});
        mNoLine.insert({done.Text(), mAtCell});
        mNoUse[done.Text()] = wanted;
        mAsk.Log("[core] " + done.Text() + " was done and changed nothing: of no use from here, nor from cell " + std::to_string(mAtCell));
    }
}

// One of those it was to change is gone for good: what it is done for from now on is another matter (a lever that would not turn the Fleeches away shut a gate as well; they are
// dead, and the gate has to be opened)
void Runner::LiftNoUse()
{
    for (auto it = mNoUse.begin(); it != mNoUse.end();)
    {
        const bool other = std::any_of(it->second.begin(), it->second.end(), [this](const Never::Stopper& stopper) { return IsGone(stopper); });
        if (other)
        {
            mAsk.Log("[core] " + it->first + " may be of use again: one of those it was done for is gone");
            mNoLine.erase(it->first);
            mDoneForNothing.erase(it->first);
        }
        it = other ? mNoUse.erase(it) : std::next(it);
    }
}

// He ran a Scrab to the far side, or shut a gate on it, and it is on the same screen in the same mood: by its key nothing has changed, and what it stood in the way of would never be
// asked again (Mudanchee's fourth vault: the gate was shut on it, and he had "no plan"). Only what it was done for, a later step of the plan, and once from each place: what else it
// stood in the way of (a lure that failed three times) is as it was, and when that step fails again its never is one like any other
void Runner::AskAgainPastWhoWasMoved(const Action& done, const View& view)
{
    if (!done.MovesItOff() || !mMovedOff.insert({done.Text(), view.CellOf(Who::Abe())}).second)
    {
        return;
    }
    const Facts changes = done.Changes();
    const auto wanted = [this](const std::string& action) {
        return std::any_of(mPlan.mSteps.begin() + static_cast<std::ptrdiff_t>(mAt), mPlan.mSteps.end(), [&](s32 step) { return mOffers.All()[static_cast<std::size_t>(step)]->Text() == action; });
    };
    mNevers.erase(std::remove_if(mNevers.begin(), mNevers.end(), [&](const Never& never) {
        const bool over = wanted(never.mAction) && std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [&changes](const Never::Stopper& stopper) { return std::find(changes.begin(), changes.end(), Changed(NumberOfGuid(stopper.mTlv))) != changes.end(); });
        over ? mAsk.Log("[core] the never of " + never.mAction + " is over: who stood in its way was moved off") : void();
        return over;
    }), mNevers.end());
}

} // namespace BotCore

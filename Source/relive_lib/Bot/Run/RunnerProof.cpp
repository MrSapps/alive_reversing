#include "Runner.hpp"
#include "WayOn.hpp"
#include <algorithm>

// What is only done to have a creature elsewhere (a Scrab drawn off, walked off, let in or out by a lever) does not last. It is played together with what it is done for: that
// is asked from the end of its line, and where the game says no there nothing is played.
namespace BotCore {

static bool IsACreature(ReliveTypes type)
{
    return type == ReliveTypes::eScrab || type == ReliveTypes::eSlog || type == ReliveTypes::eParamite || type == ReliveTypes::eFleech || type == ReliveTypes::eFlyingSlig || type == ReliveTypes::eSlig;
}

// He goes to where the next step is done, and a Slig stopped that one at every start from there: how long it looks away was over before he came, or began too late. When he comes is what
// there is to choose (Barracks, path 7: the button of a machine in the light, and a Slig on the ledge that turns round)
bool Runner::ComesInTime(const Action& action, const Action& next) const
{
    Place place;
    const Facts needs = next.Preconditions();
    return action.WhoDoes() == Who::Abe() && next.WhoDoes() == Who::Abe() && mMattersWhen.count(next.Text()) != 0 && action.Destination(place) && std::find(needs.begin(), needs.end(), In(Who::Abe(), place)) != needs.end();
}

// The next step of the plan, when a creature stopped it that this one has elsewhere, and nothing else of this one is wanted (null: it is done for more than that, or it ends the
// creature, or nothing else is left to do and it is done unproven)
const Action* Runner::WhatItIsDoneFor(const Action& action) const
{
    if (mAsk.OnlyLooks() || mAt + 1 >= mPlan.mSteps.size() || mUnproven == action.Text())
    {
        return nullptr;
    }
    const Action& next = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])];
    const bool inTime = ComesInTime(action, next) && !Observable(next.ExpectedResult()).empty();
    if (inTime || mNothingToChange.count(action.Text()) != 0)
    {
        return inTime ? &next : nullptr;
    }
    const Facts changes = action.ExpectedResult();
    const auto movesIt = [&changes](const Never::Stopper& stopper) {
        return stopper.mSwitch < 0 && IsACreature(stopper.mType) && std::find(changes.begin(), changes.end(), Changed(NumberOfGuid(stopper.mTlv))) != changes.end();
    };
    const bool refused = std::any_of(mNevers.begin(), mNevers.end(), [&](const Never& never) { return never.mAction == next.Text() && std::any_of(never.mStoppers.begin(), never.mStoppers.end(), movesIt); });
    const bool ends = std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eDead; });
    return refused && !ends && !Observable(next.ExpectedResult()).empty() && OnlyForWhatItMoves(Observable(changes)) ? &next : nullptr;
}

// Every try was stopped, and by creatures that are not of those: he came past those
static bool StoppedByOthers(const Bot::Answer& answer, const Facts& those)
{
    return !answer.mStops.empty() && std::all_of(answer.mStops.begin(), answer.mStops.end(), [&those](const Bot::Answer::Stop& stop) {
        return IsACreature(stop.mBy) && std::find(those.begin(), those.end(), Changed(NumberOfGuid(stop.mByTlv))) == those.end();
    });
}

// That step asked from the end of the line, all its ways at the first widths. It is played on with the line: a turn later the creature is elsewhere again
std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> Runner::WhetherItHelps(const Action& action, const Action& next)
{
    mProofAsked = mPastIt = false;
    return [this, name = next.Text(), wanted = Observable(next.ExpectedResult())[0], moves = action.ExpectedResult()](const Bot::Answer* answer) {
        mProofAsked = mProofAsked || answer;
        mPastIt = mPastIt || (answer && StoppedByOthers(*answer, moves));
        if (!answer)
        {
            mWayOn = std::make_unique<WayOn>(mAsk, std::vector<Wanted>{{wanted, mFind}}, *this, std::vector<std::string>(), true);
            mWayOn->SetOnly(name);
        }
        return mWayOn->Next(answer);
    };
}

// What it was to be done for fails from its end all the same: another way of it, else it is of no use now. Early: it is let go when that leaves no plan. That is no answer where
// the game was not asked (the next step cannot begin there), nor where he came past the creature and another one stopped him on (a way through a whole level): then it is done
void Runner::DoesNotHelp(const Action& action, const Bot::Answer& then, const WorldView& view)
{
    if (!mProofAsked || mPastIt)
    {
        mAsk.Log("[core] after " + action.Text() + (mPastIt ? " he comes past it, and others stop " : " the game has no question of ") + mDoneFor->Text() + ": it is done");
        mUnproven = action.Text();
        return;
    }
    mAsk.Log("[core] the line of " + action.Text() + " passed, but " + mDoneFor->Text() + ", which it is done for, fails from its end; nothing was played");
    mLineRefused = true; // (it has a line, so whenever its never is said it is one that can be let go: SayNever)
    if (NextVariant(mVariant + 1, mLines.Of(action, view).size()))
    {
        return;
    }
    NoteStoppers(mWayOn->Ended(then), view);
    SayNever(action, then, true);
}

// A creature stops the action, and what kills that creature needs the very switch the action turns: the search goes round in a circle (Mudanchee's vault, path 4: the lever of the
// gate between a Scrab and the Fleeches that sleep at that lever). The other switches the kill waits for come first then, the Scrab's own pen: with those on it is asked again
Facts Runner::WhatElseTheKillNeeds(const Action& refused, const Never& never) const
{
    Facts others;
    const Facts makes = refused.ExpectedResult();
    const auto isSwitch = [](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch; };
    for (const auto& kill : mOffers.All())
    {
        const Facts needs = kill->Preconditions();
        const Facts ends = kill->ExpectedResult();
        const bool waitsForIt = std::any_of(needs.begin(), needs.end(), [&](const Fact& need) { return isSwitch(need) && std::find(makes.begin(), makes.end(), need) != makes.end(); });
        const bool kills = std::any_of(ends.begin(), ends.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eDead && fact.mValue != 0; });
        const bool ofAStopper = std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [&ends](const Never::Stopper& s) { return IsACreature(s.mType) && std::find(ends.begin(), ends.end(), Changed(NumberOfGuid(s.mTlv))) != ends.end(); });
        if (waitsForIt && kills && ofAStopper)
        {
            std::copy_if(needs.begin(), needs.end(), std::back_inserter(others), [&](const Fact& need) {
                return isSwitch(need) && std::find(makes.begin(), makes.end(), need) == makes.end() && mAsk.SwitchValue(static_cast<s32>(IdOf(need))) != need.mValue;
            });
        }
    }
    return others;
}

} // namespace BotCore

#include <algorithm>
#include "Runner.hpp"
#include "Widen.hpp"

// What the Runner learns from a step that was played: a fact it needed that is gone after it and that the action did not say it changes.
namespace BotCore {

static const s32 kBarsBeforeTheNever = 3; // search: cells of a place that failed alike before the action's never is said

// What the offered actions need that is true as a step begins
void Runner::NoteStepStart(const View& view)
{
    mStartNeeds.clear();
    for (const auto& offer : mOffers.All())
    {
        for (const Fact& need : Observable(offer->Needs()))
        {
            const bool known = std::any_of(mStartNeeds.begin(), mStartNeeds.end(), [&need](const Fact& f) { return f.mKey == need.mKey; });
            if (KindOf(need) != FactKind::eIn && !known && view.AreTrue({need}))
            {
                mStartNeeds.push_back(need);
            }
        }
    }
}

// The step is played: a need that was true at its start, is false now and is not among what the action changes is lost by it. Where it was lost the
// tries have told (LearnFromStops); a loss they did not see (a fact no wish kept) is noted at the cell he stands in now.
void Runner::LearnLosses(const Action& done, const View& view)
{
    // The cells barred for this action are free again: it is done
    mBarred.erase(std::remove_if(mBarred.begin(), mBarred.end(), [&done](const Bar& bar) { return bar.mAction == done.Text(); }), mBarred.end());
    const Facts changes = done.Changes();
    for (const Fact& need : mStartNeeds)
    {
        const bool said = std::any_of(changes.begin(), changes.end(), [&need](const Fact& c) { return c.mKey == need.mKey; });
        const Cell here = view.CellOf(Who::Abe());
        if (said || view.AreTrue({need}) || mZones.Knows(need.mKey) || here < 0)
        {
            continue;
        }
        mZones.Note(need.mKey, here);
        mZones.Build(view.Map());
        mAsk.Log("[core] learned: " + done.Text() + " lost " + FactText(need) + ", seen at cell " + std::to_string(here));
    }
}

// What the Runner has learned goes into the view each turn: the zones of what was lost, the cells that were no use
void Runner::GiveWhatIsLearned(const View& view) const
{
    view.SetZones(mZones);
    std::vector<std::pair<Place, Cell>> bars;
    for (const Bar& bar : mBarred)
    {
        bars.push_back({bar.mPlace, bar.mCell});
    }
    view.SetBars(bars);
    view.SetNearer(mNearer);
}

// The line passed: its Changes are true in the game, then the next step of the plan begins; false (and the turn's result) when they are not
bool Runner::VerifyPassedLine(const View& view, Turn& turn)
{
    mVerify = false;
    const Action& done = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    if (!view.AreTrue(Observable(done.Changes())))
    {
        turn = VerifyFailed(view, done);
        return false;
    }
    mCount.mSteps++;
    LearnLosses(done, view);
    mAt++;
    BeginStep();
    NoteStepStart(view);
    return true;
}

// Every stop of the answer is either one no creature named (a wait ran out, the goal was not reached) or his death in the first step of the line: that is
// what this cell does to him, not what a saw or a Slig does from every cell
bool Runner::StopsAreOfThisCell(const Bot::Answer& answer)
{
    return std::all_of(answer.mStops.begin(), answer.mStops.end(), [](const Bot::Answer::Stop& stop) {
        const bool diedStanding = (stop.mKind == Bot::StopKind::eAbeDead || stop.mKind == Bot::StopKind::eAbeHurt) && stop.mPrim <= 0;
        return stop.mBy == ReliveTypes::eNone || diedStanding;
    });
}

// A never is said FROM WHERE HE STANDS: the action needs a place, he stands in one of its cells, the game said no from there and other cells of the place
// are left: that cell is barred (out of the place for the search until the action is done) and the plan goes to another cell first. When the cells are
// used up the never holds for the place.
bool Runner::BarThisCell(const Action& action, const View& view)
{
    return BarCell(action, view, view.CellOf(action.WhoDoes()));
}

// A cell of the action's place that the game said no from: out of the place until the action is done, the plan goes to another cell
bool Runner::BarCell(const Action& action, const View& view, Cell here)
{
    // (three cells that failed alike are enough: then it is the action's never, not thirty more cells)
    if (std::count_if(mBarred.begin(), mBarred.end(), [&action](const Bar& bar) { return bar.mAction == action.Text(); }) >= kBarsBeforeTheNever)
    {
        return false;
    }
    for (const Fact& need : action.Needs())
    {
        Who who;
        Place place;
        if (!AsIn(need, who, place) || !(who == action.WhoDoes()))
        {
            continue;
        }
        const std::vector<Cell> cells = view.CellsOf(place);
        if (here < 0 || cells.size() < 2 || std::find(cells.begin(), cells.end(), here) == cells.end())
        {
            continue;
        }
        mBarred.push_back({action.Text(), place, here});
        mAsk.Log("[core] never from cell " + std::to_string(here) + ": " + action.Text() + " fails from there; the place has " + std::to_string(cells.size() - 1) + " cells left, the next one is tried");
        mHavePlan = false;
        return true;
    }
    return false;
}

// A try that broke a kept fact says where: the cell Abe stood in when it was false (not before the line began). The fact is lost there, whoever
// the action was: the cells grow with each observation, from a try as from a played step.
void Runner::TakeLearnedFrom(const Runner& from)
{
    mNevers = from.mNevers;
    mZones = from.mZones;
}

void Runner::LearnFromStops(const Bot::Answer& answer, const View& view)
{
    bool learned = false;
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (stop.mKind != Bot::StopKind::eKeepBroken || stop.mPrim < 0 || stop.mKeep < 0 || static_cast<std::size_t>(stop.mKeep) >= mKeepFacts.size())
        {
            continue;
        }
        const Fact& broken = mKeepFacts[static_cast<std::size_t>(stop.mKeep)];
        mCalmBroke = mCalmBroke || KindOf(broken) == FactKind::eCalm;
        mNeedBroke = mNeedBroke || KindOf(broken) != FactKind::eCalm;
        const Cell cell = view.Map().NodeAt(stop.mX, stop.mY, stop.mHalf);
        if (cell >= 0 && mZones.Note(broken.mKey, cell))
        {
            learned = true;
            mAsk.Log("[core] learned: " + FactText(broken) + " is lost at cell " + std::to_string(cell) + " (x " + std::to_string(stop.mX) + " y " + std::to_string(stop.mY) + "), a try broke it there");
        }
    }
    if (learned)
    {
        mZones.Build(view.Map());
    }
}

// Every stop of this step of the plan so far was a kept fact that broke
bool Runner::OnlyKeepsStopped() const
{
    s32 all = 0;
    for (const auto& kind : mKinds)
    {
        all += kind.second;
    }
    const auto keeps = mKinds.find(Bot::StopKind::eKeepBroken);
    return keeps != mKinds.end() && keeps->second == all;
}

// The answer's starts all failed alike and nothing in the game did it: the action's own fault. A kept fact broken by the game (the birds scared, the
// Mudokon lost, a Slig that noticed him) is the game's doing, whatever the starts.
// The answer's starts all failed alike and nothing in the game did it: the action's own fault. A kept fact broken (the birds scared, the Mudokon
// lost, a Slig that noticed him) is the game's doing, whatever the starts.
bool Runner::AnswerIsFault(const Bot::Answer& answer) const
{
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (stop.mKind == Bot::StopKind::eKeepBroken)
        {
            return false;
        }
    }
    return Widen::IsFault(answer);
}

std::string Runner::PlansText() const
{
    std::string out;
    for (const std::string& plan : mPlans)
    {
        out += (out.empty() ? "" : " | ") + plan;
    }
    return out;
}

// The View is whole when its build set no fact twice with another value (a fact read two ways): else the Runner is stuck with a FAULT naming the keys
bool Runner::ViewIsWhole(const View& view)
{
    if (!mFault && view.KilledCount() > mKilledAtBegin)
    {
        mFault = true;
        mWhy = "KILLED in the played game: a Mudokon died (kills " + std::to_string(mKilledAtBegin) + " at the start of the goal, " + std::to_string(view.KilledCount()) + " now); the last plans: " + PlansText();
        mAsk.Log("[core] " + mWhy);
    }
    if (!mFault && !view.Conflict().empty())
    {
        mFault = true;
        mWhy = "FAULT: the View set a fact twice with another value (a fact read two ways):" + view.Conflict();
        mAsk.Log("[core] " + mWhy);
    }
    return !mFault;
}

// What the line was to change and the View does not have, with the game's own reading of it (the two must be one)
std::string Runner::WhatIsNotDone(const View& view, const Facts& changes)
{
    std::string out;
    for (const Fact& change : changes)
    {
        out += " " + FactText(change) + (view.IsTrue(change) ? " true here" : std::string(" false here, the game's reading ") + (LiveOf(view, change)() ? "true" : "false"));
    }
    return out;
}

// A line passed and left a Changes fact false in the game: the world is what it is, so the search is made again from here, once; the same step twice is stuck
Turn Runner::VerifyFailed(const View& view, const Action& done)
{
    mWhy = "the line of " + done.Text() + " passed and did not do what it says:" + WhatIsNotDone(view, Observable(done.Changes()));
    mAsk.Log("[core] " + mWhy);
    if (std::find(mNotDone.begin(), mNotDone.end(), done.Text()) != mNotDone.end())
    {
        return Turn::eStuck;
    }
    mNotDone.push_back(done.Text());
    mHavePlan = false;
    return Turn::eAsking;
}

} // namespace BotCore

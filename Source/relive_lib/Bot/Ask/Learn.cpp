#include <algorithm>
#include "../Run/Runner.hpp"
#include "../Run/WayOn.hpp"
#include "../Run/Widen.hpp"

// What the Runner learns from the answers and from a step that was played.
namespace BotCore {

static const s32 kBarsBeforeTheNever = 3; // search: cells of a place that failed alike before the action's never is said

// It is done: the cells barred for this action are free again, and he is past what he was to come nearer to first
void Runner::FreeTheBarsOf(const Action& done)
{
    mNevers.erase(std::remove_if(mNevers.begin(), mNevers.end(), [&done](const Never& never) { return never.mNearer >= 0 && never.mAction == done.Text(); }), mNevers.end());
    mBarred.erase(std::remove_if(mBarred.begin(), mBarred.end(), [&done](const Bar& bar) { return bar.mAction == done.Text(); }), mBarred.end());
}

// A place he was to stay in while he goes into another, and no way does it: the plan no longer counts him as in it after (WorldView::PlacesApartFrom)
void Runner::NoteApart(const Action& action, const Facts& wishes)
{
    Place into;
    for (const Fact& wish : action.Destination(into) ? wishes : Facts())
    {
        Who who;
        Place place;
        if (AsIn(wish, who, place) && who.mKind == Who::Kind::eAbe)
        {
            mApart.push_back({into, place});
        }
    }
}

// What the Runner has learned goes into the view each turn: the cells that were no use, the places nearer to a thing
void Runner::GiveWhatIsLearned(const WorldView& view) const
{
    std::vector<std::pair<Place, Cell>> bars(mBarred.size());
    std::transform(mBarred.begin(), mBarred.end(), bars.begin(), [](const Bar& bar) { return std::make_pair(bar.mPlace, bar.mCell); });
    view.SetBars(bars);
    view.SetApart(mApart);
    view.SetNearer(mNearer);
    view.SetDearEdges(DearEdges());
}

// The next action that was seen to pass from the end of the line that is played. One found by the look at large counts after a switch alone: a plan made anew may turn that
// back. After a walk there may be a better one from where he is then
void Runner::NoteWhatWasProven(const Bot::Answer& answer)
{
    const bool atLarge = !mFromStop.mAction && !mChainAction && mWayOn && (mDoneFor || TurnsASwitch(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]));
    mProven = !answer.mThenAnswer ? "" : mFromStop.mAction ? mFromStop.mAction->Text() : mChainAction ? mChainAction->Text() : atLarge ? mWayOn->ItsAction() : "";
    mDoneFor = answer.mThenAnswer ? mDoneFor : nullptr;
    mProvenWay = mFromStop.mAction ? mFromStop.mVariant : atLarge ? mWayOn->ItsWay() : 0;
    mProvenAt = answer.mThenAnswer ? answer.mThenAnswer->mStart : 0;
}

static const s32 kFramesOff = 16; // search: he is a few frames later there than the look-ahead was

// The line passed: its Changes are true in the game, then the next step of the plan begins; false (and the turn's result) when they are not
bool Runner::VerifyPassedLine(const WorldView& view, Turn& turn)
{
    mVerify = false;
    const Action& done = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    // (where all of the chain was played with it he is past what it was for: what is to do is planned from here)
    if (mPlaysAll)
    {
        mProven.clear();
    }
    else if (!view.AreTrue(Observable(done.ExpectedResult())))
    {
        turn = VerifyFailed(view, done);
        return false;
    }
    mCount.mSteps++;
    if (const u32 away = done.TurnsAway())
    {
        const s32 times = ++mTurnedAway[away];
        mAsk.Log("[core] " + done.Text() + ": turned away " + std::to_string(times) + " times on this path" + (times >= kTurnedAwayMost ? ", and no more: only what ends it is planned now" : ""));
    }
    mReplans = 0; // (he gets on: the plans are counted from the last step that was played, the steps by themselves)
    mDoneFor ? void() : NoteOfNoUse(done, view); // (what it was done for was seen to pass after it)
    KeepWhatHeCameFor(mNevers, StillToCome(), view.CellOf(Who::Abe()));
    // (a guess about a way, made from the first widths on another screen, was about that moment: back there it is asked anew)
    const std::vector<Never> holding = HoldingFrom(view, mNevers);
    mNevers.erase(std::remove_if(mNevers.begin(), mNevers.end(), [&](const Never& never) {
                      return never.mEarly && std::none_of(holding.begin(), holding.end(), [&never](const Never& h) { return h.mAction == never.mAction && h.mWayFrom == never.mWayFrom; });
                  }), mNevers.end());
    mNothingToChange.clear();
    mUnproven.clear();
    mLastResorts.clear();
    mBehindTheOthers.clear();
    mOneWay.clear();
    mNoOtherLevel.clear();
    mNoStopAt.clear();
    mSeenAtStops.clear();
    mStopsMade.clear(); // (where a way could not be cut from the last place it may be from this one, and one that had no way round it there may have one)
    mDearEdges.erase(std::remove_if(mDearEdges.begin(), mDearEdges.end(), [](const DearEdge& dear) { return !dear.mGoneRound.empty(); }), mDearEdges.end());
    FreeTheBarsOf(done);
    // (the rest of the plan was made from where he was before: what it needs, and which way it goes, may be another matter from here; but what was seen to
    // pass from here is done)
    mAt++;
    mHavePlan = !mProven.empty() && mAt < mPlan.mSteps.size() && mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]->Text() == mProven;
    if (mHavePlan)
    {
        mNothingToChange.insert(mProven);
        BeginStep();
        // (and asked again from here with all that comes after it: he is not there at the very frame the look-ahead was, and what is for good is never played unasked)
        mLater = std::max(0, mProvenAt - kFramesOff);
        mVariant = mProvenWay; // (it was seen to pass by that one)
        mSeenAt = mProvenAt + (mFromStop.mAction ? Widen::Stay() : 0); // (from a stop it was asked after the turns he is to stay there, which are not played)
    }
    mProven.clear();
    return true;
}

// Every stop of the answer is either one no creature named (a wait ran out, the goal was not reached) or his death in the first step of the line: that is
// what this cell does to him, not what a saw or a Slig does from every cell. (upFirst: the steps that get him up from a crouch or a ledge before the line begins)
bool Runner::StopsAreOfThisCell(const Bot::Answer& answer, s32 upFirst)
{
    return std::all_of(answer.mStops.begin(), answer.mStops.end(), [upFirst](const Bot::Answer::Stop& stop) {
        const bool diedStanding = (stop.mKind == Bot::StopKind::eAbeDead || stop.mKind == Bot::StopKind::eAbeHurt) && stop.mPrim <= upFirst;
        return ((stop.mBy == ReliveTypes::eNone || stop.mKind == Bot::StopKind::eKeepBroken) && !Widen::TheGameStoppedIt(stop)) || diedStanding;
    });
}

// Those that stopped this step and are not gone for good (a bomb that is off may have ended him all the same)
std::vector<Never::Stopper> Runner::StoppersThere() const
{
    std::vector<Never::Stopper> there;
    std::copy_if(mStoppers.begin(), mStoppers.end(), std::back_inserter(there), [this](const Never::Stopper& s) { return !IsGone(s); });
    return there;
}

// A never is said FROM WHERE HE STANDS: the action needs a place, he stands in one of its cells, the game said no from there and other cells of the place
// are left: that cell is barred (out of the place for the search until the action is done) and the plan goes to another cell first. When the cells are
// used up the never holds for the place.
bool Runner::BarThisCell(const Action& action, const WorldView& view)
{
    return BarCell(action, view, view.CellOf(action.WhoDoes()));
}

// A cell of the action's place that the game said no from: out of the place until the action is done, the plan goes to another cell
bool Runner::BarCell(const Action& action, const WorldView& view, Cell here)
{
    // (three cells that failed alike are enough: then it is the action's never, not thirty more cells)
    if (std::count_if(mBarred.begin(), mBarred.end(), [&action](const Bar& bar) { return bar.mAction == action.Text(); }) >= kBarsBeforeTheNever)
    {
        return false;
    }
    for (const Fact& need : action.Preconditions())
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
        mBarred.push_back({action.Text(), place, here, StoppersThere()});
        mAsk.Log("[core] never from cell " + std::to_string(here) + ": " + action.Text() + " fails from there; the place has " + std::to_string(cells.size() - 1) + " cells left, the next one is tried");
        mHavePlan = false;
        return true;
    }
    return false;
}

// An action that tried the floor he is on (or the one of the cell given) about where he is: the place's cells there are barred, as long as there are others. Not further off
// than it took him, nor on another screen: from there nothing was tried yet, and a throw from there is another one
bool Runner::BarThisFloor(const Action& action, const WorldView& view, Cell from, bool wholeLevel)
{
    const Cell here = from >= 0 ? from : view.CellOf(action.WhoDoes());
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const Fact& need : action.Preconditions())
    {
        Who who;
        Place place;
        // (a floor that is barred already and tried again is no news: then it is the action's never)
        const bool again = from >= 0 && std::any_of(mBarred.begin(), mBarred.end(), [&](const Bar& bar) { return bar.mAction == action.Text() && bar.mCell == here; });
        if (here < 0 || static_cast<std::size_t>(here) >= nodes.size() || again || !AsIn(need, who, place) || !(who == action.WhoDoes()))
        {
            continue;
        }
        const Bot::NavNode& at = nodes[static_cast<std::size_t>(here)];
        const std::vector<Cell> cells = view.CellsOf(place);
        const s32 reach = wholeLevel || from >= 0 ? 0 : ReachOf(view.Map(), mLines.Of(action, view), here);
        const auto elsewhere = [&](Cell cell) {
            const Bot::NavNode& node = nodes[static_cast<std::size_t>(cell)];
            return node.mLine != at.mLine || node.mHalf != at.mHalf || (!wholeLevel && view.ScreenOfCell(cell) != view.ScreenOfCell(here)) || (reach > 0 && std::abs(node.mX - at.mX) > reach);
        };
        if (!std::any_of(cells.begin(), cells.end(), elsewhere))
        {
            continue;
        }
        for (const Cell cell : cells)
        {
            if (!elsewhere(cell))
            {
                mBarred.push_back({action.Text(), place, cell, StoppersThere()});
            }
        }
        mAsk.Log("[core] never from this floor (" + std::to_string(at.mX) + "," + std::to_string(at.mY) + "): " + action.Text() + "; the place has other floors, the next one is tried");
        mHavePlan = false;
        return true;
    }
    return false;
}

// Which kind of wish the tries broke: a Slig that did not know of him, or something the next action needs
void Runner::NoteBrokenWishes(const Bot::Answer& answer)
{
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (stop.mKind == Bot::StopKind::eKeepBroken && stop.mKeep >= 0 && static_cast<std::size_t>(stop.mKeep) < mKeepFacts.size())
        {
            // (a Slig that comes by and notices him while he waits to begin ends that wish too: every later start would be noticed)
            const FactKind kind = KindOf(mKeepFacts[static_cast<std::size_t>(stop.mKeep)]);
            const bool calm = kind == FactKind::eCalm;
            mScaredThere = mScaredThere || (kind == FactKind::eBirdsAt && stop.mBy != ReliveTypes::eNone);
            mCalmBroke = mCalmBroke || calm;
            mNeedBroke = mNeedBroke || (!calm && !stop.mHarm && stop.mPrim >= 0); // (what is harm to lose is no wish)
        }
        if (stop.mKind == Bot::StopKind::eAbeDead && stop.mPrim < 0)
        {
            mWaitEnds = mWaitEnds < 0 ? stop.mFrame : std::min(mWaitEnds, stop.mFrame);
        }
    }
}

// Every stop of this step of the plan so far was a kept fact that broke
bool Runner::OnlyKeepsStopped() const
{
    return mKinds.count(Bot::StopKind::eKeepBroken) != 0 && std::all_of(mKinds.begin(), mKinds.end(), [](const auto& kind) { return kind.second == 0 || kind.first == Bot::StopKind::eKeepBroken; });
}

// The answer's starts all failed alike and nothing in the game did it: the action's own fault. A kept fact broken (the birds scared, the Mudokon
// lost, a Slig that noticed him) is the game's doing, whatever the starts.
bool Runner::AnswerIsFault(const Bot::Answer& answer) const
{
    return std::none_of(answer.mStops.begin(), answer.mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.mKind == Bot::StopKind::eKeepBroken; }) && Widen::IsFault(answer);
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

// The WorldView is whole when its build set no fact twice with another value (a fact read two ways): else the Runner is stuck with a FAULT naming the keys
bool Runner::ViewIsWhole(const WorldView& view)
{
    if (!mFault && mMindsMudokons && view.KilledCount() > mKilledAtBegin)
    {
        mFault = true;
        mWhy = "KILLED in the played game: a Mudokon died (kills " + std::to_string(mKilledAtBegin) + " at the start of the goal, " + std::to_string(view.KilledCount()) + " now); the last plans: " + PlansText();
        mAsk.Log("[core] " + mWhy);
    }
    if (!mFault && !view.Conflict().empty())
    {
        mFault = true;
        mWhy = "FAULT: the WorldView set a fact twice with another value (a fact read two ways):" + view.Conflict();
        mAsk.Log("[core] " + mWhy);
    }
    return !mFault;
}

// What the line was to change and the WorldView does not have, with the game's own reading of it (the two must be one)
std::string Runner::WhatIsNotDone(const WorldView& view, const Facts& changes)
{
    std::string out;
    for (const Fact& change : changes)
    {
        out += " " + FactText(change) + (view.IsTrue(change) ? " true here" : std::string(" false here, the game's reading ") + (LiveOf(view, change)() ? "true" : "false"));
    }
    return out;
}

// A line passed and left a Changes fact false in the game: the world is what it is, so the search is made again from here, once; the same step twice is stuck
Turn Runner::VerifyFailed(const WorldView& view, const Action& done)
{
    mWhy = "the line of " + done.Text() + " passed and did not do what it says:" + WhatIsNotDone(view, Observable(done.ExpectedResult()));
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

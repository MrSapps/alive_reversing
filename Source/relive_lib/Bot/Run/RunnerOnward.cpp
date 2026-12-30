#include "Runner.hpp"
#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>
// What comes after a line is asked before the line is played: the next action of the plan from where the line ends (standing there may be the end of him, or of the
// Slig he holds), and after a switch is turned, which is for good, whether there is any way on at all.
namespace BotCore {

static const s32 kWidthsOfTheNextAsk = 2;  // search: the next action is asked at the first two widths

std::unique_ptr<WorldView> AskPort::Look()
{
    return nullptr;
}

// The look-ahead has come to the end of a line, and a Slig on his screen knows of him there: he may be as good as dead
bool Runner::SomebodyIsAfterHim() const
{
    const std::unique_ptr<WorldView> now = mAsk.Look();
    return now && std::any_of(now->Sligs().begin(), now->Sligs().end(), [&now](const Sligger& slig) {
               const std::vector<u32>& calm = now->CalmSligs();
               return slig.mAlive && slig.mAwake && !slig.mHeld && now->OnScreenOf(slig) && std::find(calm.begin(), calm.end(), now->SligNumberOf(slig.mId)) == calm.end();
           });
}

// What is wanted from here: the rest of the goal in hand, then what comes after it (playedOn: the way that passes is played on with the line before it; whenHunted: if a
// hunter is with him there)
std::unique_ptr<WayOn> Runner::WayOnFromHere(bool playedOn, bool whenHunted)
{
    const std::unique_ptr<WorldView> now = mAsk.Look();
    if (!now)
    {
        return nullptr;
    }
    playedOn = playedOn || (whenHunted && WayOn::AHunterIsWithHim(*now));
    std::vector<Wanted> wanted = mAfterwards ? mAfterwards(*now) : std::vector<Wanted>();
    if (mAt + (mChainAction ? 2 : 1) < mPlan.mSteps.size() && !mGoal.empty())
    {
        wanted.insert(wanted.begin(), {mGoal[0], mFind});
    }
    WantWhoEndsHimDealtWith(*now, wanted);
    OnlyWhileHeld(wanted);
    // (still in the pull he is in no cell: planned from the one he does it in. Not where only a later moment passed: what he does in the pull itself is then no way on)
    const Cell over = !playedOn || (mChainAction && mPlaysAll) ? -1 : mChainAction ? mChainCell : mAtCell;
    mPlaysAll = mPlaysAll || (playedOn && mChainAction);
    const Action* done = mChainAction ? mChainAction : mAt < mPlan.mSteps.size() ? mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])].get() : nullptr;
    const std::string also = done ? done->DoesAlso() : std::string();
    auto on = std::make_unique<WayOn>(mAsk, wanted, *this, also.empty() ? std::vector<std::string>{done ? done->Text() : InHand()} : std::vector<std::string>{done->Text(), also}, playedOn, over, mChainAction ? 2 : 1);
    on->SetOnlyPastExits(!mGoesOnWithoutAStay), on->SetKeen(mLandsRunning);
    return on;
}

// The next action of the plan, when it has one way: asked from the cell the line ends in
std::shared_ptr<Bot::Ask> Runner::NextOfThePlan(const WorldView& view, const Action& action)
{
    const Cell end = action.EndCell(view, mVariant);
    if (end < 0 || mAt + 1 >= mPlan.mSteps.size() || !action.LeadsToTheNext(view, mVariant))
    {
        return nullptr;
    }
    const Action& next = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])];
    WorldView there = view;
    for (const Fact& change : action.ExpectedResult())
    {
        there.SetTrue(change);
    }
    there.PretendAt(action.WhoDoes(), end);
    const Lines lines = mLines.Of(action, view);
    if (mVariant < lines.size() && !lines[mVariant].empty() && lines[mVariant].back().mHangs)
    {
        there.SetHangs();
    }
    if (mSafeEnds.count({next.Text(), end}) != 0 || mLines.Of(next, there).size() != 1)
    {
        return nullptr;
    }
    if (AskLineOf(there, next, 0).empty())
    {
        return nullptr;
    }
    mChainAction = &next;
    mChainCell = end;
    Bot::Ask then = MakeAsk(there, next, 0, 0, true);
    mChainLine = then.mLine;
    then.mStarts.mLast = Widen::StartsOf(kWidthsOfTheNextAsk - 1).mLast;
    then.mStarts.mCoarse = Widen::StartsOf(kWidthsOfTheNextAsk - 1).mCoarse;
    then.mMaxTries = Widen::TriesOf(0) + Widen::TriesOf(kWidthsOfTheNextAsk - 1);
    then.mPlay = false;
    if (IsForGood(next) && next.WhoDoes() == action.WhoDoes() && !mNoWayOnAsked)
    {
        // (a switch is for good, and so is a body that letting go loses: any way on from it is the next link of the chain, asked before he sets out for it)
        then.mThenAtGoal = true;
        // (it is a matter of the moment: what was seen to pass is played to the end of it, two frames later it may not)
        mPlaysAll = mMoments > 0 || mLandsRunning || OpensForAMoment(next, view);
        const bool stays = next.EndCell(there, 0) == end; // (where the line left him: the pull is played on with it, at the moment the way on was seen from)
        then.mPlayOn = mPlaysAll || stays;
        then.mMakeThen = WayOnFromTheEnd(true, mPlaysAll, stays);
        then.mOnlyWithThen = mLandsRunning; // (they have him where he comes down: with nothing to ask from there it is no way on)
        mLandsRunning ? WithoutTheWait(then, next, there) : void();
    }
    return std::make_shared<Bot::Ask>(std::move(then));
}

void Runner::Put(const WorldView& view, const Action& action)
{
    Bot::Ask ask = MakeAsk(view, action, mStage, mVariant, false);
    // (the world at the end of the line is a second base of the Oracle; the next ask is made from it and nothing is played when it fails)
    mPlaysAll = false;
    mChainAction = nullptr;
    mChainCell = -1;
    mChainWho = action.WhoDoes();
    const Never* need = NeedOf(action);
    const bool forGood = IsForGood(action);
    ask.mThen = need || mEndsBeforeTheWait || (forGood && (mNoWayOnAsked || !TurnsASwitch(action))) ? nullptr : NextOfThePlan(view, action); // (a switch whose way on was seen is turned as it was seen; what a body is taken for is looked for at large)
    mWayOn.reset();
    mFromStop = {};
    mDoneFor = ask.mThen || need || mEndsBeforeTheWait ? nullptr : WhatItIsDoneFor(action); // (a next action with one way is asked as it is)
    if (mDoneFor)
    {
        ask.mThenAtGoal = ask.mOnlyWithThen = true;
        ask.mMakeThen = WhetherItHelps(action, *mDoneFor);
        mTicket = mAsk.Put(ask);
        mCount.mAsks++;
        return;
    }
    if (!ask.mThen && !mNoWayOnAsked && !mEndsBeforeTheWait)
    {
        ask.mMakeThen = OnFromTheStop(WaitedFor(need), need ? need->mCellsLeft : -1);
    }
    const bool leaves = Leaves(action); // (what is wanted here ends with it)
    if (!ask.mThen && !mNoWayOnAsked && (forGood || (action.WhoDoes().mKind == Who::Kind::eAbe && !action.WaitsThere() && !leaves)))
    {
        ask.mMakeThen = WayOnFromTheEnd(forGood || OneWayEdge(action, view) >= 0, false, OneWayEdge(action, view) >= 0); // (beyond a drop he can not go back over he is for good as well: with somebody after him there the way on is played as it was seen)
    }
    if (mEndsBeforeTheWait)
    {
        // (the wait at the line's end was the end of him: the line ends before it, and the way on is asked from that very moment and played on with it)
        WithoutTheWait(ask, action, view);
        ask.mThenAtGoal = true;
        ask.mOnlyWithThen = !mNoWayOnAsked;
        ask.mMakeThen = mNoWayOnAsked ? nullptr : WayOnFromTheEnd(true, true);
    }
    mTicket = mAsk.Put(ask);
    mCount.mAsks++;
}

// Every try of the one came to the same end as that of the other: at the same place, the same number of turns after it was begun
static bool SameEnds(const std::vector<Bot::Answer::Stop>& a, const std::vector<Bot::Answer::Stop>& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Bot::Answer::Stop& s, const Bot::Answer::Stop& t) { return s.mKind == t.mKind && s.mStart == t.mStart && s.mFrame == t.mFrame && s.mX == t.mX && s.mY == t.mY; });
}

// Every way on from the switch is the end of him, at no moment another: another way of turning it may leave him elsewhere, and a lever is pulled from its other side
// too, out of the way of what the pull lets loose
bool Runner::DoesItOtherwise(const Action& action, const WorldView& view)
{
    const bool way = !mChainAction && NextVariant(mVariant + 1, mLines.Of(action, view).size());
    if (!way && !BarCell(action, view, mChainAction ? mChainCell : mAtCell))
    {
        return false;
    }
    mLater = mMoments = 0;
    way ? mAsk.Log("[core] " + action.Text() + ": another way of it") : void();
    return true;
}

// First what can be done about who had him there, a piece of meat for one that eats: he brings it along. Once: it is let go when it leaves no plan
bool Runner::FirstWhoHadHim(const Action& action, const Bot::Answer& then, const WorldView& view)
{
    NoteStoppers(then, view);
    const bool any = !NewChangeableStoppers(action).empty();
    if (any)
    {
        NoteTried(action);
        SayNever(action, then, true);
    }
    return any;
}

// The switch is not turned when what comes after harms him at every start of every way; when he only has no plan there, it is
void Runner::WayOnFailed(const Bot::Answer& then, const WorldView& view, s32 start)
{
    const Action& action = mChainAction ? *mChainAction : *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const bool harmed = mWayOn->Harmed() || mEndsBeforeTheWait || mLandsRunning; // (where staying is the end of him, having nowhere to go is too)
    if (BodyHasNoWayOn(action, view, then, harmed))
    {
        return;
    }
    // (who ends him begins with him, whenever that is: another moment is the same. Not one on its own round: that has not begun with him)
    const bool alike = !then.mStops.empty() && SameEnds(then.mStops, mWayOnEnds) && !mWayOn->ByASlig() && !ByOneOnItsOwnRound(view, then);
    mWayOnEnds = then.mStops;
    if (const s32 next = harmed && !alike ? NextMoment(start) : 0)
    {
        // (a Slig has him there: another time it may be elsewhere. Nothing of it is played yet, so no switch is turned, whether it is a link of the chain or the step in hand)
        mLater = next;
        mAsk.Log("[core] after " + action.Text() + " every way on is the end of him: begun later, after " + std::to_string(mLater));
        return;
    }
    if (harmed && mChainAction && (DropsHimRunning(action, view) || FirstWhoHadHim(action, then, view)))
    {
        return;
    }
    const Cell here = view.CellOf(Who::Abe());
    if (harmed && mChainAction && mChainWho == Who::Abe() && !IsPastAWell(view) && (view.WalkFrames(mChainCell, here) >= 0 || !view.ThingsBefore(mChainCell, {here}).empty()))
    {
        // (its clock may begin only as he comes there: he goes, no harm came to him where that line ends and he can come back, if only by the lift that brought
        // him, and every moment is asked from there)
        mLater = 0;
        AnotherTurnsItFirst(action, then, view) ? void() : AskAgainWhereItIsDone(action);
        return;
    }
    if (harmed && (GoesAnotherWayFirst(action, then, view) || AsksFromTheMoment(action, view) || DoesItOtherwise(action, view) || (!TurnsASwitch(action) && !mChainAction && PutsItOff(action))))
    {
        return;
    }
    if (harmed)
    {
        // (at no moment: not before the Slig is another, when an action can do something about it; so for the switch at hand, it is not turned yet)
        NoteStoppers(then, view);
        if (mChainAction || !NewChangeableStoppers(action).empty())
        {
            SayNever(action, then, false);
            return;
        }
    }
    if (!harmed || !TurnsASwitch(action))
    {
        mNoWayOnAsked = true;
        mAsk.Log("[core] after " + action.Text() + " nothing that is wanted has a way yet" + (harmed ? ", at no moment" : ", and nothing harms him") + ": it is done");
        return;
    }
    // (nothing of it was played: it is a never like any other, and whoever wanted it takes another way)
    mAsk.Log("[core] STRANDED: after " + action.Text() + " there is no way on: every one is the end of him; it is not done");
    SayNever(action, then, false);
}

// The line passed but the next action fails from where it ends: nothing was played. A stopper that another action changes is that action's early never;
// else the cell at the end of the line is barred for the next action's place and the plan goes to another cell
void Runner::ChainFailed(const Bot::Answer& then, const WorldView& view, s32 start)
{
    if (mDoneFor)
    {
        mLater = mMattersWhen.count(mDoneFor->Text()) != 0 ? NextMoment(start) : 0; mLater > 0 ? void() : DoesNotHelp(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])], then, view);
        return;
    }
    if (mWayOn)
    {
        mJumped[mChainAction ? mChainAction->Text() : InHand()].insert(mWayOn->Jumped().begin(), mWayOn->Jumped().end());
        WayOnFailed(mWayOn->Ended(then), view, start);
        return;
    }
    if (mFromStop.mAction)
    {
        StopLedNowhere(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])], view, then);
        return;
    }
    const Action& next = *mChainAction;
    if (next.WhoDoes() == mChainWho && !IsPastAWell(view) && DiedInTheLastWait(next, then, mChainLine))
    {
        // (it is asked in hand from there, where it can be asked without that wait; but first the other action that turns it, if there is one)
        AnotherTurnsItFirst(next, then, view) ? void() : void(mSafeEnds.insert({next.Text(), mChainCell}));
        return;
    }
    const auto harm = std::find_if(then.mStops.begin(), then.mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.Harms() || (stop.mKind == Bot::StopKind::eMudokonKilled && stop.mPrim < 0); }); // (a Mudokon dies while he only stands there)
    const bool harmed = harm != then.mStops.end();
    mAsk.Log("[core] the line passed, but " + next.Text() + " fails from its end (cell " + std::to_string(mChainCell) + "): verdict " + std::to_string(static_cast<s32>(then.mVerdict)) + ", " + std::to_string(then.mTried.size()) + " tried" + (harmed && harm->mHarm ? ", which broke " + harm->mFact : "") + "; nothing was played");
    LogKindTraces(then, false); // (what stopped the action that was to follow, seen as it happened)
    // (it is a matter of the moment, and he need not be there yet: he sets out a little later, some times over. Or what the path's data has nothing of ended him: it was made on the way, a swarm out of its hole, and is not there for ever)
    const bool hunted = std::any_of(then.mStops.begin(), then.mStops.end(), [&view](const Bot::Answer::Stop& stop) { return ByAHunter(view, stop) || (stop.mBy != ReliveTypes::eNone && stop.mByTlv == stop.mById); });
    const bool mayPass = (next.IsAMatterOfWhen() || (harmed && hunted)) && next.WhoDoes() == mChainWho;
    mLater = mayPass ? NextMoment(start) : 0;
    if (mLater > 0)
    {
        return;
    }
    if (!harmed && next.WhoDoes() == mChainWho)
    {
        mSafeEnds.insert({next.Text(), mChainCell}); // (he goes, and every width is asked from there)
        return;
    }
    NoteStoppers(then, view);
    const auto changesOne = [this](const Facts& changes) {
        return std::any_of(mStoppers.begin(), mStoppers.end(), [&changes](const Never::Stopper& s) { return std::find(changes.begin(), changes.end(), Changed(NumberOfGuid(s.mTlv))) != changes.end(); });
    };
    if (!changesOne(next.ExpectedResult()) && !NewChangeableStoppers(next).empty())
    {
        NoteTried(next);
        SayNever(next, then, true);
        return;
    }
    // (three cells of one floor failed alike: the place's cells of another floor are another matter, behind a wall or in the background)
    if (!(next.WhoDoes() == mChainWho && (BarCell(next, view, mChainCell) || BarThisFloor(next, view, mChainCell))))
    {
        StrikeOutTheFirst(next, then);
        SayNever(next, then, false);
    }
}

} // namespace BotCore

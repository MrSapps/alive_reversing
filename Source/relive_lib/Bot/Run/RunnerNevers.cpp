#include "Runner.hpp"
#include "../Moves/Hang.hpp"
#include "Widen.hpp"
#include <algorithm>
#include "../../ObjectTypes.hpp"

// What the Runner does with a line that failed: the next gait, the next width, the next way, then a never.
namespace BotCore {

static const s32 kWidthsBeforeTheLever = 2; // search: the first two widths are asked before an action that changes a stopper is planned first

static const s32 kWidthsForAStop = 4; // search: a stop on a way that is no nearer after these is let go
static s32 WidthsOf(const Action& action)
{
    Place stop;
    return action.WaitsThere() && action.Destination(stop) ? kWidthsForAStop : Widen::Stages();
}

static const s32 kWidthsWithTheWishes = 2; // search: the first two widths are asked with the wishes before they are given up

// What the ask keeps true in every turn: the action's own, and what the NEXT action of the plan needs that is true now and this one does not change
// (a Go to the Mudokon must not scare off the birds the rescue after it needs)
Facts Runner::KeepsOf(const WorldView& view, const Action& action) const
{
    Facts keeps = action.Keeps(view);
    for (const Fact& wish : WishesOf(view, action))
    {
        if (KindOf(wish) == FactKind::eCalm ? mCalmWishes : mWishes)
        {
            keeps.push_back(wish);
        }
    }
    // (who is wanted alive later: no grenade of his for another takes it along, whatever else gives way)
    const Facts changes = action.ExpectedResult();
    std::copy_if(mSpared.begin(), mSpared.end(), std::back_inserter(keeps), [&changes](const Fact& alive) { return std::none_of(changes.begin(), changes.end(), [&alive](const Fact& c) { return c.mKey == alive.mKey; }); });
    return keeps;
}

// The part of it that is a wish, not a need of the action: what the next action needs. When no way keeps it, it gives way (GiveUpTheWishes).
Facts Runner::WishesOf(const WorldView& view, const Action& action) const
{
    Facts keeps;
    // (a Slig that does not know of him stays so: noticed by one is the game's answer, and a way that does not is looked for first)
    // (the Slig an action takes over is not: taking it ends its own calm, the game's Brain_Possessed)
    const u32 taken = action.TakesSlig() != 0 ? view.SligNumberOf(action.TakesSlig()) : 0;
    const Never* need = NeedOf(action);
    const auto stops = need ? mSeenAtStops.find(need->mAction) : mSeenAtStops.end();
    const bool seen = stops != mSeenAtStops.end() && stops->second;
    for (const u32 slig : view.CalmSligs())
    {
        if (!action.IsHeard() && !seen && (taken == 0 || slig != taken))
        {
            keeps.push_back(Calm(slig));
        }
    }
    if (mAt + 1 >= mPlan.mSteps.size())
    {
        return keeps;
    }
    const Action& next = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])];
    const Facts changes = action.ExpectedResult();
    Place moves;
    for (const Fact& need : Observable(next.Preconditions()))
    {
        // (where HE is is no wish for an action that moves him, its whole purpose is to leave the place: but for a place that has cells in the one he goes
        // to, which the plan counts him as still in after (Go::Leaves). He stops in a cell of both, or the game says none will do)
        Who who;
        Place place;
        if (action.Destination(moves) && AsIn(need, who, place) && who.mKind == Who::Kind::eAbe && !view.Shares(moves, place))
        {
            continue;
        }
        const bool changed = std::any_of(changes.begin(), changes.end(), [&need](const Fact& c) { return c.mKey == need.mKey; });
        const bool watched = KindOf(need) == FactKind::eIn || ReadingOf(need) != Reading::eNot; // (what nothing reads in a try can not be kept there: which Slig is the first of its screen)
        if (!changed && watched && view.AreTrue({need}))
        {
            keeps.push_back(need);
        }
    }
    return keeps;
}

// The next variant from `from` on that has not dropped out; false when there is none
bool Runner::NextVariant(std::size_t from, std::size_t variants)
{
    while (from < variants && mBadVariants.count(from) != 0)
    {
        from++;
    }
    mVariant = from < variants ? from : mVariant;
    return from < variants;
}

// No variant is left to ask, or none ever was: the wishes go, else a fault of the action (true: the answer is dealt with)
bool Runner::NoWayLeft(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    if (!action.IsAMatterOfWhen() && AnswerIsFault(answer))
    {
        mBadVariants.insert(mVariant);
        mAsk.Log("[core] " + action.Text() + ": variant " + std::to_string(mVariant) + " drops out: every start ended alike (" + KindsText() + ")");
    }
    const std::size_t variants = mLines.Of(action, view).size();
    if (variants == 0)
    {
        // (the view of the answer is not the view of the ask: he is in the air or on no cell, so there are no ways: not a fault of the action)
        mAtCell = view.CellOf(Who::Abe());
        NoLine(action, view);
        return true;
    }
    if (mBadVariants.size() < variants)
    {
        return false;
    }
    // (or the ways themselves were at fault, each start alike: one round the edges they ended in comes before the never)
    // (a Slig he drives that ended the same time after each start: it stops on that thing's screen first, as he does)
    const bool driven = action.WhoDoes().mKind == Who::Kind::eSlig;
    if (GiveUpTheWishes(action, view, false) || GiveUpTheWishes(action, view, true) || AnotherWay(action, view) || (driven && mNoStopAt.count(action.Text()) == 0 && ComeNearer(action, view, answer)))
    {
        return true;
    }
    if (AWallIsOnBeforeIt(action, view))
    {
        return true;
    }
    // (a trap door on the way that is not as the way needs it hurts nobody and stops no line: the map names it)
    Place place;
    if (action.WhoDoes().mKind == Who::Kind::eAbe && action.Destination(place) && ThingsBarIt(action, view, view.ThingsBefore(view.CellOf(Who::Abe()), view.CellsOf(place), true)))
    {
        return true;
    }
    if (std::any_of(mKinds.begin(), mKinds.end(), [](const auto& kind) { return Widen::TheGameSaidNo(kind.first); }))
    {
        // (a throw that misses, a hello nobody answers, a floor that does not lead out): the action works, not from here. Another cell of its place, else its never
        if (!(action.WhatItTries() == Action::Tried::eFloor ? BarThisFloor(action, view) : BarThisCell(action, view)))
        {
            SayNever(action, answer, false);
        }
        return true;
    }
    // (it is the end of this action from here, not of the others; said aloud, and in the reason when there is no other)
    mFaultyAction = "FAULT: every variant of " + action.Text() + " failed alike at every start and nothing in the game stopped it: widening can not help (the action's own fault); ";
    mAsk.Log("[core] " + mFaultyAction);
    mCount.mFaults++;
    mNoLine.erase(action.Text());
    mNoLine.insert({action.Text(), view.CellOf(Who::Abe())});
    mHavePlan = false;
    return true;
}

// The answer for the action in hand: a no way tries the next way and gait, then the next width, of the action, then is a never that becomes a need of the action
void Runner::GiveUpLine(const WorldView& view, const Bot::Answer& answer)
{
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    mOverBudget = mOverBudget || answer.mVerdict == Bot::Verdict::eOverBudget;
    // (he came to a stop and could not stay there: the same way once more, to wait ducked: what flies over his head there may not reach him)
    const std::unique_ptr<Bot::Answer> stood = std::move(mStood);
    if (!stood && answer.mVerdict == Bot::Verdict::eCantStay && action.WaitsThere())
    {
        mStood = std::make_unique<Bot::Answer>(answer);
        return;
    }
    const Bot::Answer& said = stood ? *stood : answer; // (ducked was no better: it is the stand's answer that says what stopped him)
    NoteDyingEdges(action, view, said);
    NoteLandings(action, view, said);
    NoteWhatHeJumps(action, view);
    if (mCloseUp >= 0)
    {
        NoteTheRow(view); // (its never may come now)
    }
    if (AfterACloserLook(action, view, said) || StandsTillItEnds(action, said) || NoWayLeft(action, view, said))
    {
        return;
    }
    if (mStage == 0 && SeenWhereHeStands(said) && GiveUpTheWishes(action, view, true))
    {
        return;
    }
    const std::size_t variants = mLines.Of(action, view).size();
    // A wish is cheap to give up (the plan makes it again): at once where one whole way, all its gaits, is asked at the narrowest width and every try
    // of it broke a keep (the birds' case); else after the widths 0 and 1, all ways and gaits, as below. A Slig that noticed him is not made again by the
    // plan: that wish is given up only when every width of every way has been tried.
    const bool wayDone = (mVariant + 1) % action.GaitsPerWay() == 0;
    if (mStage == 0 && wayDone && OnlyKeepsStopped() && (AnotherWay(action, view) || GiveUpTheWishes(action, view, false)))
    {
        return;
    }
    // Every way and gait at one width (a sneak may pass where a run is heard) before the starts widen
    NoteFailedLine(said);
    bool another = NextVariant(mVariant + 1, variants);
    // (its lines are made once here and handed on: made anew for every variant that is passed over, the work grew with the square of the ways)
    const Lines lines = another ? mLines.Of(action, view) : Lines();
    while (another && BeginsAsAFailedOne(view, action, mVariant, lines))
    {
        another = NextVariant(mVariant + 1, variants);
    }
    if (!another)
    {
        // (the gaits left out begin as one that failed: with them the whole way is done, and one round what breaks the keep comes before the wish is given up)
        if (mStage == 0 && !wayDone && OnlyKeepsStopped() && AnotherWay(action, view))
        {
            return;
        }
        NextVariant(0, variants);
        // (what waits for its moment in the line itself has no other width)
        const bool never = action.FindsItsMoment() && !GiveUpTheWishes(action, view, false) && !GiveUpTheWishes(action, view, true);
        never ? SayNever(action, said, false) : action.FindsItsMoment() ? void() : GiveUpWidth(action, view, said);
    }
}

// He does it standing, and all that ended him there were hunters
static bool HuntersHaveHimWhereHeStands(const Action& action, const WorldView& view, const std::vector<Never::Stopper>& stoppers)
{
    Place place;
    return action.WhoDoes().mKind == Who::Kind::eAbe && !action.Destination(place) && std::all_of(stoppers.begin(), stoppers.end(), [&view](const Never::Stopper& stopper) {
               return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&stopper](const Hunter& hunter) { return hunter.mGuid == stopper.mTlv; });
           });
}

static bool GoesToHisRide(const Action& action)
{
    Place place;
    return action.Destination(place) && place.mKind == PlaceKind::eMount;
}

// An action could change what stopped it, and still something else comes first
bool Runner::BeforeAnotherHelps(const Action& action, const WorldView& view)
{
    if (mNoOtherLevel.count(action.Text()) != 0 || !HuntersHaveHimWhereHeStands(action, view, mStoppers) || !BarThisFloor(action, view, -1, true))
    {
        return false;
    }
    // (they do not follow him to another level: what he does here he does from there, if a cell of the place is on one, before anything is done about them)
    std::for_each(mBarred.begin(), mBarred.end(), [&action](Bar& bar) { bar.mGuess = bar.mGuess || bar.mAction == action.Text(); });
    return true;
}

// Every way and gait failed at one width: a wish goes, another way, a stop on it, another cell, the next width, or it is a never
void Runner::GiveUpWidth(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    ++mStage;
    // (he has to be gone from here before what comes: noticed or not)
    if (NoTimeToWait() && GiveUpTheWishes(action, view, true))
    {
        return;
    }
    mStage = NoTimeToWait() ? std::max(mStage, kWidthsBeforeTheLever) : mStage;
    if ((mStage == 1 || (mStage == 2 && mAlikeLater)) && NewChangeableStoppers(action).empty() && ComeNearer(action, view, answer))
    {
        return;
    }
    if (mStage == kWidthsWithTheWishes && (GiveUpTheWishes(action, view, false) || RoundTheHuntersFloor(action, view, answer)))
    {
        return;
    }
    mStage == kWidthsBeforeTheLever ? NoteWellsThatCanLeadElsewhere(action, view) : void();
    // (a stop on the way comes after what an action could change: at the next width when that was tried and gone back on; but before it on the way to his ride: in it nobody gets at him)
    const bool stops = mStage == kWidthsBeforeTheLever + 1 || (mStage == kWidthsBeforeTheLever && (NewChangeableStoppers(action).empty() || GoesToHisRide(action)));
    // (nor is another way before every moment of this one, where it is a matter of the moment)
    if ((mStage == (action.IsAMatterOfWhen() ? WidthsOf(action) : kWidthsBeforeTheLever) && AnotherWay(action, view)) || (stops && StopOnTheWay(action, view, answer)))
    {
        return;
    }
    if (mStage == kWidthsBeforeTheLever && AWallIsOnBeforeIt(action, view))
    {
        return;
    }
    // The stoppers hang on something an action changes (the lever of a saw): that is cheaper than waiting for a gap in every width; once
    // (not for what is a matter of the moment: every moment is tried before another plan is)
    const bool early = mStage == kWidthsBeforeTheLever && !action.IsAMatterOfWhen() && !NewChangeableStoppers(action).empty();
    if (early && BeforeAnotherHelps(action, view))
    {
        return;
    }
    // Two widths are enough to say no from this cell while other cells of the place are left (the full widths come when they are used up): when what
    // stopped the tries is of this cell (nothing named, or he died standing there) and no action changes it
    if (!early && mStage >= kWidthsBeforeTheLever && BarWhereHeStood(action, view, answer))
    {
        return;
    }
    if (mStage < WidthsOf(action) && !early && !NoTimeToWait())
    {
        return;
    }
    early ? NoteTried(action) : void();
    if (!early && (GiveUpTheWishes(action, view, true) || TheFirstWayLater(action, view, kWidthsBeforeTheLever) || TheWayRoundAfterAll(action, view) || StopOnTheWay(action, view, answer) || StopWhereHeIsSeen(action, view, answer) || LooksCloser()))
    {
        return;
    }
    NoteTheScreenOfItsSlig(action, view);
    if (!early)
    {
        NoteTheRow(view);
        OnlyTheWallCounts(action, view, mStoppers);
    }
    SayNever(action, answer, early);
}

} // namespace BotCore

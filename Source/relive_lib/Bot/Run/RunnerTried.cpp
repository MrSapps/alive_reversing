#include "Runner.hpp"
#include "../Moves/Hang.hpp"
#include "Widen.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kWidthAfterAStop = 3; // search: the width an action goes on at that does without its stop

// The stoppers an early never plans around are noted with their state now: tried for good only once changed since
void Runner::NoteTried(const Action& action)
{
    for (const u32 number : NewChangeableStoppers(action))
    {
        for (const Never::Stopper& stopper : mStoppers)
        {
            if (NumberOfGuid(stopper.mTlv) == number)
            {
                mLeverTried[{action.Text(), number}] = KeyOf(stopper);
            }
        }
    }
}

// The stoppers (by the number of their TLV) that an action other than this one changes (the game says what stopped him; an action says what it changes)
// and that this action has not been planned around yet: a new one, behind the first, is a new early never. What this action acts on itself (the Slig it
// takes over) is none: to change it first is to do without this action
std::vector<u32> Runner::NewChangeableStoppers(const Action& action) const
{
    std::vector<u32> found;
    if (mNothingToChange.count(action.Text()) != 0)
    {
        return found; // (it was looked for from here and there was no plan with it)
    }
    const Facts own = action.ExpectedResult();
    for (const Never::Stopper& stopper : mStoppers)
    {
        const u32 number = NumberOfGuid(stopper.mTlv);
        // (a Scrab or a Slog is drawn away only when every start is used up: he runs off for it and the birds are scared, while to wait for it costs nothing)
        if (stopper.mType == ReliveTypes::eScrab || stopper.mType == ReliveTypes::eSlog)
        {
            continue;
        }
        // (planned around once and changed since, and it still stops him: not again. One not changed yet is the early never again.)
        const auto tried = mLeverTried.find({action.Text(), number});
        // (noted with a key of 0 its screen was not loaded then: that said nothing of it, and to find it there is no change)
        const bool changedSince = tried != mLeverTried.end() && tried->second != 0 && KeyOf(stopper) != tried->second;
        if (changedSince || std::find(own.begin(), own.end(), Changed(number)) != own.end() || std::find(found.begin(), found.end(), number) != found.end())
        {
            continue;
        }
        for (const auto& other : mOffers.All())
        {
            for (const Fact& effect : other->ExpectedResult())
            {
                // (not one that only makes room and is dearer than every other way: this one's own starts are used up before it)
                if (other.get() != &action && !other->OnlyMakesRoom() && effect.mKey == Changed(number).mKey && std::find(found.begin(), found.end(), number) == found.end())
                {
                    found.push_back(number);
                }
            }
        }
    }
    return found;
}

// What the action keeps ends by itself in some frames, whatever he does (a Mudokon that is about to stop following): believed at every width of every way it cost
// thousands of tries. He stands that long, and then the plan is made again
bool Runner::StandsTillItEnds(const Action& action, const Bot::Answer& answer)
{
    const s32 frame = Widen::EndsByItself(answer);
    if (frame <= 0) // (at once: it does not end, it is not so)
    {
        return false;
    }
    mStandsFor = frame + 1;
    mHavePlan = false;
    mAsk.Log("[core] " + action.Text() + ": what it needs ends by itself in " + std::to_string(frame) + " frames, whatever he does: planned again after that");
    return true;
}

static const std::size_t kNearestKept = 4; // search: the tries that came nearest to the end of their line
static const s32 kCloseUp = 7;             // search: the starts to each side of one that are looked at frame by frame: the wide widths try every 8th

// The tries that got furthest: with the fewest steps left, then the ones that lived longest; one for each way and time
void Runner::NoteNearest(const Bot::Answer& answer)
{
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        const Near near{mVariant, stop.mStart, static_cast<s32>(mLastLine.size()) - stop.mPrim, stop.mFrame - stop.mStart};
        const bool known = std::any_of(mNearest.begin(), mNearest.end(), [&near](const Near& n) { return n.mVariant == near.mVariant && std::abs(n.mStart - near.mStart) <= kCloseUp; });
        if (stop.mPrim > 0 && Widen::TheGameStoppedIt(stop) && mCloseUp < 0 && !known)
        {
            mNearest.push_back(near);
        }
    }
    std::sort(mNearest.begin(), mNearest.end(), [](const Near& a, const Near& b) { return a.mStepsLeft != b.mStepsLeft ? a.mStepsLeft < b.mStepsLeft : a.mLived > b.mLived; });
    mNearest.resize(std::min(mNearest.size(), kNearestKept));
}

// Before a never is said: every start around the ones that got furthest. A gap may be open for less than the 8 frames between the starts of the wide widths
bool Runner::LooksCloser()
{
    if (mCloseUp + 1 >= static_cast<s32>(mNearest.size()))
    {
        return false;
    }
    mCloseUp++;
    const Near& near = mNearest[static_cast<std::size_t>(mCloseUp)];
    mVariant = near.mVariant;
    mAsk.Log("[core] a closer look around start " + std::to_string(near.mStart) + " of way " + std::to_string(near.mVariant) + ": " + std::to_string(near.mStepsLeft) + " steps were left");
    return true;
}

// A closer look has failed: the next one, else the never. False: there was none
bool Runner::AfterACloserLook(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    if (mCloseUp < 0)
    {
        return false;
    }
    if (!LooksCloser())
    {
        OnlyTheWallCounts(action, view, mStoppers);
        SayNever(action, answer, false);
    }
    return true;
}

Bot::Starts Runner::CloseStarts() const
{
    Bot::Starts starts;
    const s32 start = mNearest[static_cast<std::size_t>(mCloseUp)].mStart;
    starts.mFirst = std::max(0, start - kCloseUp);
    starts.mLast = start + kCloseUp;
    starts.mCoarse = 1;
    return starts;
}

bool Runner::NoTimeToWait() const
{
    return mWaitEnds >= 0 && Widen::StartsOf(mStage).mFirst > mWaitEnds;
}

// The no is one of the cell he stands in, or of its floor: that is barred, and the plan goes to another
bool Runner::BarWhereHeStood(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    // (what only a Slig that noticed him stopped is no fault of the cell: it is asked again without that wish)
    if (mCalmBroke && OnlyKeepsStopped() && GiveUpTheWishes(action, view, true))
    {
        return true;
    }
    // (nor is what depends on the moment, before every moment was tried. Only waits that ran out, and nobody who did anything: a bone thrown from here falls where none of them eats it,
    // whenever that is)
    const bool onlyWaited = mStoppers.empty() && std::all_of(mKinds.begin(), mKinds.end(), [](const auto& kind) { return kind.second == 0 || kind.first == Bot::StopKind::eFactNotTrue; });
    if (action.IsAMatterOfWhen() && !(onlyWaited && action.WhatItTries() == Action::Tried::eCell) && mStage < Widen::Stages() && !NoTimeToWait())
    {
        return false;
    }
    const s32 upFirst = static_cast<s32>(ToAskLine(action.WhoDoes(), Hang::PullUp(view, action.WhoDoes()), view.Map(), [](const Fact&) { return []() { return false; }; }).size());
    if (action.WhatItTries() == Action::Tried::eFloor)
    {
        return (StopsAreOfThisCell(answer, upFirst) && BarThisCell(action, view)) || BarThisFloor(action, view);
    }
    return (action.WhatItTries() == Action::Tried::eCell || StopsAreOfThisCell(answer, upFirst)) && BarThisCell(action, view);
}

static const u64 kSwitchKeyFactor = 31; // search: a hash mix

// The state of a stopper now: what the game says of the object (its key), and the value of the switch it hangs on, which a lever changes
u64 Runner::KeyOf(AskPort& game, const Never::Stopper& stopper)
{
    // (an object the game has not now is not changed: its screen may not be loaded; the key of its last sight stands. Nor is nobody: a dead thing without an id is not him)
    const u64 now = stopper.IsNobody() ? 0 : game.StopperKey(stopper.mType, stopper.mGuid, stopper.mTlv);
    const u64 key = now != 0 ? now : stopper.mObject;
    return stopper.mSwitch < 0 ? key : key * kSwitchKeyFactor + static_cast<u64>(game.SwitchValue(stopper.mSwitch) + 1);
}

// The action has no line at any width: the never of it, kept under its stoppers
void Runner::SayNever(const Action& action, const Bot::Answer& answer, bool early)
{
    if (DropStop(action, kWidthAfterAStop) || (!early && InHand() == action.Text() && TakesTheLastResort(action)))
    {
        return;
    }
    Never never = MakeNever(action, answer);
    // (a line of it passed and was not played because the next step failed from its end: when nothing else is left it is done all the same, from the first width on)
    never.mEarly = early || mLineRefused;
    never.mEarly || std::none_of(mStoppers.begin(), mStoppers.end(), [](const Never::Stopper& stopper) { return stopper.mType == ReliveTypes::eSlig; }) ? void() : void(mMattersWhen.insert(action.Text()));
    never.mFailedBothWays = FailedTheOtherWay(never, true);
    never.mAtStage = mLineRefused ? 0 : mStage;
    never.mSaidIn = mAtCell;
    never.mOpensTheKill = WhatElseTheKillNeeds(action, never);
    never.mHits = early && !mLineRefused ? mHits : never.mHits;
    mLineRefused = false;
    std::for_each(never.mStoppers.begin(), never.mStoppers.end(), [this](Never::Stopper& stopper) { stopper.mSaid = mAsk.Frame(); });
    // (a wait for a fact, and no creature in it: the never hangs on that fact, not on a stopper nobody named)
    never.mWaited = mStoppers.empty() && std::all_of(mKinds.begin(), mKinds.end(), [](const auto& kind) { return kind.second == 0 || kind.first == Bot::StopKind::eFactNotTrue; }) ? mFirstWait : Fact();
    Place place;
    never.mWayFrom = action.WhoDoes().mKind == Who::Kind::eAbe && ((action.Destination(place) && !BeginsInItsOwnPlace(action)) || action.IsOfHisScreen()) ? mAtCell : -1;
    mAsk.Log("[core] never" + std::string(early ? " (early: an action changes a stopper, the wider starts wait)" : "") + ": " + NeverText(never) + " | stops by kind: " + KindsText() +
             (mOverBudget ? " (NOT PROVEN: an ask of it ran out of tries before every start was looked at)" : ""));
    mNevers.push_back(never);
    mCount.mNevers++;
    mHavePlan = false;
}

// What it does with a Slig ran out of its wait and nobody hurt him: it is about that Slig on the screen it is on now (what breaks a chant off hangs there, or the Slig
// goes off it as he chants). On another screen, where a Lure may draw it, it is another matter
void Runner::NoteTheScreenOfItsSlig(const Action& action, const WorldView& view)
{
    const auto slig = std::find_if(view.Sligs().begin(), view.Sligs().end(), [&action](const Sligger& s) { return s.mId == action.TakesSlig(); });
    if (slig != view.Sligs().end() && mKinds[Bot::StopKind::eAbeDead] + mKinds[Bot::StopKind::eAbeHurt] == 0)
    {
        Never::Stopper stopper;
        stopper.mType = ReliveTypes::eSlig;
        stopper.mGuid = view.SligObject(slig->mId);
        stopper.mTlv = slig->mGuid;
        stopper.mScreen = view.ScreenOfCreature(slig->mGuid);
        mStoppers.push_back(stopper);
    }
}

// Every stop the game names (the object that took his health) is counted for its stopper: over all the asks of this step of the plan
void Runner::NoteStoppers(const Bot::Answer& answer, const WorldView& view)
{
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        mKinds[stop.mKind]++;
        if (stop.mBy == ReliveTypes::eNone)
        {
            continue;
        }
        auto found = std::find_if(mStoppers.begin(), mStoppers.end(), [&stop](const Never::Stopper& s) { return s.mGuid == stop.mById; });
        if (found == mStoppers.end())
        {
            Never::Stopper stopper;
            stopper.mType = stop.mBy;
            stopper.mGuid = stop.mById;
            stopper.mTlv = stop.mByTlv;
            stopper.mSwitch = view.SwitchOfThing(NumberOfGuid(stop.mByTlv));
            stopper.mObject = mAsk.StopperKey(stopper.mType, stopper.mGuid, stopper.mTlv);
            stopper.mKey = KeyOf(stopper);
            mStoppers.push_back(stopper);
            found = mStoppers.end() - 1;
        }
        found->mCount++;
        const bool noticed = stop.mKind == Bot::StopKind::eKeepBroken && stop.mKeep >= 0 && static_cast<std::size_t>(stop.mKeep) < mKeepFacts.size() && KindOf(mKeepFacts[static_cast<std::size_t>(stop.mKeep)]) == FactKind::eCalm;
        found->mHurts += noticed ? 0 : 1;
    }
    // (a Slig that only noticed him is what stands in the way while nothing ends him: where something does, that is the matter)
    if (mKinds[Bot::StopKind::eAbeDead] + mKinds[Bot::StopKind::eAbeHurt] > 0)
    {
        mStoppers.erase(std::remove_if(mStoppers.begin(), mStoppers.end(), [](const Never::Stopper& s) { return s.mHurts == 0; }), mStoppers.end());
    }
}

// The never of an action: all the stoppers of its failed tries, the one that stopped him most first (none named: the last answer's)
Never Runner::MakeNever(const Action& action, const Bot::Answer& answer) const
{
    Never never;
    never.mAction = action.Text();
    never.mStoppers = mStoppers;
    std::stable_sort(never.mStoppers.begin(), never.mStoppers.end(), [](const Never::Stopper& a, const Never::Stopper& b) { return a.mCount > b.mCount; });
    if (never.mStoppers.empty())
    {
        Never::Stopper stopper;
        stopper.mType = answer.mNever.mType;
        stopper.mGuid = answer.mNever.mId;
        stopper.mTlv = answer.mNever.mId;
        stopper.mKey = answer.mNever.mKey;
        stopper.mObject = answer.mNever.mKey;
        never.mStoppers.push_back(stopper);
    }
    const auto jumped = mJumped.find(never.mAction);
    for (const auto& thing : jumped == mJumped.end() ? JumpedThings() : jumped->second)
    {
        never.mJumped.push_back(thing.second);
        never.mJumped.back().mKey = KeyOf(thing.second);
    }
    std::vector<Guid> guids;
    std::transform(never.mStoppers.begin(), never.mStoppers.end(), std::back_inserter(guids), [](const Never::Stopper& stopper) { return stopper.mTlv; });
    never.mStopperId = NumberOfGuids(guids);
    never.mFirstTried = answer.mNever.mFirstTried;
    never.mLastTried = answer.mNever.mLastTried;
    never.mTries = answer.mNever.mTries;
    return never;
}

} // namespace BotCore

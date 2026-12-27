#include "Runner.hpp"
#include <algorithm>
#include "Explain.hpp"
#include <chrono>

// The Runner's search: the plan from the game as it is, the nevers that are over or only guesses, and where the next step of the plan begins.
namespace BotCore {

bool Runner::IsGone(const Never::Stopper& s) const
{
    return !s.IsNobody() && mAsk.StopperKey(s.mType, s.mGuid, s.mTlv) == AskPort::kGoneForGood;
}

bool Runner::HasChanged(const Never::Stopper& stopper, const View& view) const
{
    return stopper.mScreen >= 0 ? view.ScreenOfCreature(stopper.mTlv) != stopper.mScreen : KeyOf(stopper) != stopper.mKey;
}

bool Runner::NeverIsOver(const Never& never, const View& view) const
{
    return (never.mWaited.mKey != 0 && view.IsTrue(never.mWaited)) || std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [&](const Never::Stopper& stopper) { return stopper.mScreen >= 0 ? OwedIsDone(never, stopper, view) : HasChanged(stopper, view); });
}

std::string Runner::InHand() const
{
    return mHavePlan && mAt < mPlan.mSteps.size() ? mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]->Text() : std::string();
}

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
    bool wanted = false;
    bool changed = false;
    for (const Never& never : mNevers)
    {
        for (const Never::Stopper& stopper : never.mStoppers)
        {
            wanted = wanted || changesIt(stopper);
            changed = changed || (changesIt(stopper) && HasChanged(stopper, view));
        }
    }
    const Facts seen = Observable(changes);
    if (wanted && !changed && (seen.empty() || (OnlyForWhatItMoves(seen) && mDoneForNothing[done.Text()]++ > 0)))
    {
        // (nor from where it began: from the next cell it would bring him back here, and so on without end)
        mNoLine.insert({done.Text(), view.CellOf(Who::Abe())});
        mNoLine.insert({done.Text(), mAtCell});
        mAsk.Log("[core] " + done.Text() + " was done and changed nothing: of no use from here, nor from cell " + std::to_string(mAtCell));
    }
}

// A step of the plan from this one on takes the last he has: he has set out for that because nothing else got there. What he could do instead from where he has come to
// may only lead him back to where he could do nothing else
static bool HasSetOutForTheLast(const Bot::Goap::Plan& plan, const Offers& offers, std::size_t from)
{
    return std::any_of(plan.mSteps.begin() + static_cast<std::ptrdiff_t>(std::min(from, plan.mSteps.size())), plan.mSteps.end(), [&offers](s32 step) { return offers.All()[static_cast<std::size_t>(step)]->SpendsTheLast(); });
}

// The goal, from the game as it is: the search; a never whose stopper has changed is let go first
void Runner::Replan(const View& view)
{
    const bool spends = HasSetOutForTheLast(mPlan, mOffers, mAt);
    std::vector<Never> kept;
    for (Never& never : mNevers)
    {
        for (Never::Stopper& stopper : never.mStoppers)
        {
            // (said while the game had no object of it, its screen not loaded, and it has one now: that is no change of it but its state from here on. Not of a
            // never that came of a look at what would follow, from a few cells far off: with it in sight that is looked at again)
            const u64 now = stopper.mObject == 0 && stopper.mScreen < 0 && never.mFirstTried >= 0 ? mAsk.StopperKey(stopper.mType, stopper.mGuid, stopper.mTlv) : 0;
            const u64 unseen = stopper.mSwitch < 0 ? 0 : static_cast<u64>(mAsk.SwitchValue(stopper.mSwitch) + 1);
            if (now > AskPort::kGoneForGood && stopper.mKey == unseen)
            {
                stopper.mObject = now;
                stopper.mKey = KeyOf(stopper);
            }
            if (stopper.mScreen < 0 && KeyOf(stopper) != stopper.mKey)
            {
                mAsk.Log("[core] the never of " + never.mAction + " is over: " + stopper.mTlv.ToString() + " has changed");
                NoteChangedOnce(never, stopper);
            }
        }
        NeverIsOver(never, view) ? NeverSleeps(never) : kept.push_back(never);
    }
    WakeNevers(kept);
    mNevers = kept;
    mBarred.erase(std::remove_if(mBarred.begin(), mBarred.end(), [this](const Bar& bar) { return std::any_of(bar.mStoppers.begin(), bar.mStoppers.end(), [this](const Never::Stopper& s) { return IsGone(s); }); }), mBarred.end());
    GiveWhatIsLearned(view);
    MakePlan(view, spends);
    // An early never is a guess that an action which changes a stopper helps; when it leaves no plan (that action is on the way to the very thing
    // that changes it) it is let go and its action goes on at the next width, not from the start
    const std::vector<Never> guessed = mNevers;
    if (!mPlan.mFound && LiftEarlyNevers())
    {
        GiveWhatIsLearned(view);
        MakePlan(view, spends);
        mNevers = mPlan.mFound ? mNevers : guessed; // (it was not they that left no plan: they hold for whoever plans next, a goal beside this one)
    }
    // (nothing gets there without it, at any start: now the last stone may go)
    if (!mPlan.mFound && mOffers.HasDropped())
    {
        MakePlan(view, true);
    }
    mPlan.mFound = mPlan.mFound && !(mOnlyAWish && mCount.mNevers > 0);
    mHavePlan = mPlan.mFound;
    mAt = 0;
    BeginStep();
    if (!mHavePlan)
    {
        mWhyShort = mFaultyAction + "no plan: " + mPlan.mMiss + ExplainNeeds(view, mOffers, mGoal, HoldingFrom(view, mNevers));
        mWhy = mWhyShort + " | " + Explain(view, mOffers, mGoal, HoldingFrom(view, mNevers));
        for (const Never& never : mNevers)
        {
            mWhy += "; " + never.mAction + ": never, stopped by " + std::to_string(never.mStoppers.size()) + " stoppers #" + std::to_string(never.mStopperId) + ", nothing changes it";
        }
        mAsk.Log("[core] " + mWhy);
    }
}

bool Runner::LiftEarlyNevers()
{
    std::vector<Never> kept;
    bool lifted = false;
    for (const Never& never : mNevers)
    {
        if (never.mEarly)
        {
            mResumeStage[never.mAction] = never.mAtStage;
            mResumeHits[never.mAction] = never.mHits;
            mNothingToChange.insert(never.mAction);
            mAsk.Log("[core] the early never of " + never.mAction + " leaves no plan: let go, it goes on at width " + std::to_string(never.mAtStage));
            lifted = true;
        }
        else
        {
            kept.push_back(never);
        }
    }
    const auto guess = std::stable_partition(mBarred.begin(), mBarred.end(), [](const Bar& bar) { return !bar.mGuess; });
    std::for_each(guess, mBarred.end(), [this](const Bar& bar) { mNoOtherLevel.insert(bar.mAction); });
    lifted = lifted || guess != mBarred.end();
    mBarred.erase(guess, mBarred.end());
    mNevers = kept;
    return lifted;
}

// The nevers that hold from where he stands: a way that was said no to from another screen is another way from here
std::vector<Never> Runner::HoldingFrom(const View& view, const std::vector<Never>& all)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Cell here = view.CellOf(Who::Abe());
    std::vector<Never> nevers;
    std::copy_if(all.begin(), all.end(), std::back_inserter(nevers), [&](const Never& never) {
        if (never.mWayFrom < 0 || here < 0)
        {
            return true;
        }
        const Bot::NavNode& from = nodes[static_cast<std::size_t>(never.mWayFrom)];
        const Bot::NavNode& at = nodes[static_cast<std::size_t>(here)];
        return from.mHalf == at.mHalf && view.Map().CameraOf(from.mX, from.mY) == view.Map().CameraOf(at.mX, at.mY);
    });
    return nevers;
}

void Runner::KeepWhatHeCameFor(std::vector<Never>& nevers, const Facts& toCome, Cell here)
{
    for (Never& never : nevers)
    {
        const bool cameForIt = std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [&toCome](const Never::Stopper& stopper) { return std::find(toCome.begin(), toCome.end(), Changed(NumberOfGuid(stopper.mTlv))) != toCome.end(); });
        if (cameForIt && never.mWayFrom >= 0 && here >= 0)
        {
            never.mWayFrom = here;
        }
    }
}

// What the steps of the plan after this one change
Facts Runner::StillToCome() const
{
    Facts toCome;
    for (std::size_t i = mAt + 1; i < mPlan.mSteps.size(); i++)
    {
        const Facts changes = mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[i])]->Changes();
        toCome.insert(toCome.end(), changes.begin(), changes.end());
    }
    return toCome;
}

void Runner::MakePlan(const View& view, bool spendsTheLast)
{
    const auto t0 = std::chrono::steady_clock::now();
    mOffers = Offers();
    mFind(view, mOffers);
    if (!spendsTheLast)
    {
        mOffers.DropWhatSpendsTheLast();
        mOffers.HasDropped() ? mAsk.Log("[core] the last he has is kept: what spends it is not in this plan") : void();
    }
    mOffers.SetTurnedAway(mTurnedAway);
    mAtCell = view.CellOf(Who::Abe());
    for (const auto& no : mNoLine)
    {
        if (no.second == mAtCell)
        {
            mOffers.Drop(no.first);
        }
    }
    NoteWhatLiesBeyond(view);
    mPlan = Plan().Make(view, mGoal, mOffers, HoldingFrom(view, mNevers));
    std::string text;
    for (const s32 step : mPlan.mSteps)
    {
        text += (text.empty() ? "" : " > ") + mOffers.All()[static_cast<std::size_t>(step)]->Text();
    }
    mPlans.push_back(mPlan.mFound ? text : "no plan");
    if (mPlan.mGaveUp && !mVaryingShown)
    {
        mVaryingShown = true;
        std::string varying;
        for (const auto& fact : mPlan.mVarying)
        {
            varying += " " + FactText(fact.first) + " in " + std::to_string(fact.second) + ";";
        }
        mAsk.Log("[core] the search found " + std::to_string(mPlan.mStatesFound) + " states: the facts that differ most:" + varying);
    }
    mAsk.Log("[core] plan: " + mPlans.back() + " (" + std::to_string(mPlan.mExpanded) + " states, cost " + std::to_string(mPlan.mCost) + (view.Carried() > 0 ? ", he carries " + std::to_string(view.Carried()) : "") + ")");
    if (mPlans.size() > 3) // search: the last three plans are enough to see a circle
    {
        mPlans.erase(mPlans.begin());
    }
    mCount.mPlanMicros += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
    mCount.mPlans++;
    mCount.mOffers = static_cast<s32>(mOffers.All().size());
}

// Another action of the plan begins: its first variant, the narrowest width
void Runner::BeginStep()
{
    // (where a Scrab or a Slog had him on a way was a matter of where it was then: another step, another time)
    mDearEdges.erase(std::remove_if(mDearEdges.begin(), mDearEdges.end(), [](const DearEdge& dear) { return dear.mStopper.mType == ReliveTypes::eScrab || dear.mStopper.mType == ReliveTypes::eSlog; }), mDearEdges.end());
    mVariant = 0;
    mStood.reset();
    mSeenAt = -1;
    mFrameByFrame = false;
    mStage = 0;
    mLater = 0;
    mMoments = 0;
    mWayOnEnds.clear();
    mTracesShown.clear();
    mOverBudget = false;
    mBadVariants.clear();
    mFailedLines.clear();
    mWishes = true;
    mCalmWishes = true;
    mNeedBroke = false;
    mScaredThere = false;
    mStepTries = 0;
    mStepFrames = 0;
    mCalmBroke = false;
    mWaitEnds = -1;
    mStoppers.clear();
    mAlike = true;
    mAlikeLater = false;
    mAlikeHits.clear();
    mHits.clear();
    mNoWayOnAsked = false;
    mEndsBeforeTheWait = false;
    mNearest.clear();
    mCloseUp = -1;
    mKinds.clear();
    if (mHavePlan && mAt < mPlan.mSteps.size())
    {
        const auto resume = mResumeStage.find(mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]->Text());
        if (resume != mResumeStage.end())
        {
            mStage = resume->second;
            mHits = mResumeHits[resume->first]; // (the wider starts may all come after what ends him where he waits)
            mResumeStage.erase(resume);
        }
    }
}

} // namespace BotCore

#include "../Moves/Hang.hpp"
#include "Rounds.hpp"
#include "Runner.hpp"
#include <algorithm>

// Two lines that press the same keys as far as the step the first one failed in fail alike: the game is the same game from the same world. So a way that begins as one
// that has failed at these starts, and goes its own way only behind the spot, is not asked. Nothing is judged here: it is the answer the game has given already.
namespace BotCore {

static const std::size_t kRoundShown = 220; // packing: enough of the plan to know it by in the log
// (halfway in what was measured in eleven whole games: what sorted itself out had at most 6 such rounds, what did not had 10 and more)
static const s32 kRounds = 8; // search: a plan whose line was played so often from one cell with nothing changed that lasts goes to and fro

// The round he is about to begin: what he does next, from where he stands. (The answer to a line comes when it has been played, and he is elsewhere then)
void Runner::KeepTheRound(const WorldView& view)
{
    std::string plan;
    for (std::size_t i = mAt; mRounds && i < mPlan.mSteps.size(); i++)
    {
        plan += (plan.empty() ? "" : " > ") + mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[i])]->Text();
    }
    mRound = mRounds && !mAsk.OnlyLooks() ? std::pair<u64, std::string>(Rounds::KeyOf(view, mGoal, plan), "from cell " + std::to_string(view.CellOf(Who::Abe())) + " for " + (mGoal.empty() ? "" : FactText(mGoal[0])) + ": " + plan.substr(0, kRoundShown)) : std::pair<u64, std::string>();
}

// He would begin the same round once more: he is stuck, by the door that has: the next way out or goal, and the way back when there is none
bool Runner::GoesToAndFro(const WorldView& view)
{
    KeepTheRound(view);
    if (mRound.second.empty() || mRounds->TimesPlayed(mRound.first) < kRounds)
    {
        return false;
    }
    mWhyShort = mWhy = "to and fro: played " + std::to_string(kRounds) + " times and nothing that lasts has changed, " + mRound.second;
    mHavePlan = false;
    return true;
}

// Its line was played: the round is counted and said, from the second on
void Runner::NoteTheRound()
{
    if (const s32 times = mRound.second.empty() ? 0 : mRounds->Played(mRound.first); times > 1)
    {
        mAsk.Log("[core] round " + std::to_string(times) + " " + mRound.second);
    }
}

// It was tried there, and one of its stoppers was the end of it. A thing of the map that bars the way untried (a lift that is still on its way to him, a shut door) is no failure
static bool WasTried(const Never& never)
{
    return std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [](const Never::Stopper& s) { return s.mHurts > 0; });
}

// A never is over: by the turn of a switch one of its stoppers hangs on, and that may be turned back
void Runner::NeverSleeps(const Never& never)
{
    const bool byASwitch = std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [this](const Never::Stopper& s) { return s.mSwitch >= 0 && KeyOf(s) != s.mKey; });
    if (byASwitch && never.mNearer < 0 && WasTried(never))
    {
        mSleeping.push_back(never);
    }
}

// A never of that action sleeps because a switch stands otherwise than when it was said: he has been there, and it failed (forGood: at every width)
bool Runner::FailedTheOtherWay(const Never& never, bool forGood) const
{
    return WasTried(never) && std::any_of(mSleeping.begin(), mSleeping.end(), [&](const Never& other) {
        const bool otherwise = std::any_of(other.mStoppers.begin(), other.mStoppers.end(), [this](const Never::Stopper& s) { return s.mSwitch >= 0 && KeyOf(s) != s.mKey; });
        return other.mAction == never.mAction && otherwise && !(forGood && other.mEarly);
    });
}

// The switch has been turned back: every stopper is as it was when the never was said, and the action failed the other way too. Then it holds again, and to turn the switch once
// more is no help to it (Rupture Farms, path 5: a lever that moves the mines on his way was pulled to and fro without end)
void Runner::WakeNevers(std::vector<Never>& kept)
{
    std::vector<Never> asleep;
    for (const Never& never : mSleeping)
    {
        const bool asItWas = std::all_of(never.mStoppers.begin(), never.mStoppers.end(), [this](const Never::Stopper& s) { return KeyOf(s) == s.mKey; });
        if (!asItWas || !FailedTheOtherWay(never, false))
        {
            asleep.push_back(never);
            continue;
        }
        kept.push_back(never);
        kept.back().mFailedBothWays = true;
        mAsk.Log("[core] the never of " + never.mAction + " holds again: the switch is as it was then, and it failed the other way too");
    }
    mSleeping = asleep;
}

// What tells a fact as LiveOf reads it from another in the same world (Bot::KeptTries): a place is read by its cells, and those change with what the core learns
u64 Runner::KeyOfLive(const WorldView& view, const Fact& fact)
{
    Bot::Mix key(fact.mKey);
    key.Add(static_cast<u32>(fact.mValue)).Add(static_cast<u32>(view.RescuedCount()));
    Who who;
    Place place;
    if (AsIn(fact, who, place))
    {
        const std::vector<Cell> cells = place.mKind == PlaceKind::eSligScreen ? view.BarredIn(place) : view.CellsOf(place);
        std::for_each(cells.begin(), cells.end(), [&key](Cell cell) { key.Add(static_cast<u32>(cell)); });
    }
    return key.Value();
}

std::vector<Bot::LineStep> Runner::AskLineOf(const WorldView& view, const Action& action, std::size_t variant, const Lines* made)
{
    const Lines lines = made ? Lines() : mLines.Of(action, view);
    const Lines& all = made ? *made : lines;
    Line line = variant < all.size() ? all[variant] : Line(); // (they are made anew each time, from where he stands and what was learned: there may be fewer; or handed on, made from this very view)
    const bool waits = !line.empty() && (line.front().mKind == Step::Kind::eUntil || (view.Ducks() && line.front().mGait == Bot::Gait::eRoll)); // (he goes on hanging, or rolls from his crouch)
    const Line up = line.empty() || waits ? Line() : Hang::PullUp(view, action.WhoDoes());
    if (mStood && action.WaitsThere() && !line.empty() && !line.back().mHangs)
    {
        line.push_back(Step::Press(Bot::Btn::eDown)); // (a stop he can not stay in on his feet: he waits there ducked)
    }
    line.insert(line.begin(), up.begin(), up.end());
    return ToAskLine(action.WhoDoes(), line, view.Map(), [this, &view](const Fact& fact) { return LiveOf(view, fact); });
}

// What the asks of two variants have in common besides the line: the starts and the facts kept
std::string Runner::AskedHow() const
{
    return std::to_string(mStage) + " " + std::to_string(mLater) + " " + std::to_string(mWishes) + " " + std::to_string(mCalmWishes);
}

void Runner::NoteFailedLine(const Bot::Answer& answer)
{
    if (answer.mVerdict != Bot::Verdict::eNoWay || answer.mStops.empty() || answer.mStops.size() != answer.mTried.size() || mCloseUp >= 0)
    {
        return;
    }
    s32 last = -1;
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        last = std::max(last, stop.mPrim);
    }
    FailedLine failed{AskedHow(), {}};
    // (one step more than it came to: a try ends in the turn after)
    for (std::size_t i = 0; i < std::min(mLastLine.size(), static_cast<std::size_t>(last + 2)); i++)
    {
        failed.mSteps.push_back(mLastLine[i].Key());
    }
    if (std::find(failed.mSteps.begin(), failed.mSteps.end(), 0u) == failed.mSteps.end()) // (a step that can not be told from another)
    {
        mFailedLines.push_back(failed);
    }
}

bool Runner::BeginsAsAFailedOne(const WorldView& view, const Action& action, std::size_t variant, const Lines& lines)
{
    const std::string how = AskedHow();
    if (std::none_of(mFailedLines.begin(), mFailedLines.end(), [&how](const FailedLine& failed) { return failed.mHow == how; }))
    {
        return false;
    }
    std::vector<u64> steps;
    for (const Bot::LineStep& step : AskLineOf(view, action, variant, &lines))
    {
        steps.push_back(step.Key());
    }
    const bool same = std::any_of(mFailedLines.begin(), mFailedLines.end(), [&](const FailedLine& failed) {
        return failed.mHow == how && failed.mSteps.size() <= steps.size() && std::equal(failed.mSteps.begin(), failed.mSteps.end(), steps.begin());
    });
    mCount.mSame += same ? 1 : 0;
    return same;
}

// What begins in a place of its own (it needs him there) begins there wherever he comes from: its no is no way's, and holds from every screen
bool Runner::BeginsInItsOwnPlace(const Action& action)
{
    const Facts needs = action.Preconditions();
    return std::any_of(needs.begin(), needs.end(), [](const Fact& need) {
        Who who;
        Place begins;
        return AsIn(need, who, begins) && who.mKind == Who::Kind::eAbe;
    });
}

static const u64 kChangedOnce = ~0ull; // packing: no state's key

// That it was changed once stays true when a lever turns it back: else two saws of one lever, each noted at another of its values, are pulled to and fro for good
void Runner::NoteChangedOnce(const Never& never, const Never::Stopper& stopper)
{
    const auto tried = mLeverTried.find({never.mAction, NumberOfGuid(stopper.mTlv)});
    if (tried != mLeverTried.end() && stopper.mSwitch >= 0) // (a creature that was fed and is back is fed again)
    {
        tried->second = kChangedOnce;
    }
}

static const s32 kMaxReplans = 40; // search: replans from one spot that nothing was learned before, until eStuck
static const s32 kMaxPlans = 200;  // search: and of all of them, whatever was learned

// Another plan is to be made. When something was found not to do since the last it is another one: with many things to try there are many plans, and that is no circle
bool Runner::GoesInACircle()
{
    const s32 found = mCount.mNevers + mCount.mNoLines + static_cast<s32>(mBarred.size());
    mReplans += found > mFoundAtPlan ? 0 : 1;
    mFoundAtPlan = found;
    const bool circle = mReplans > kMaxReplans || ++mPlansMade > kMaxPlans;
    mWhy = circle ? "replanned too often; the last plans: " + PlansText() : mWhy;
    return circle;
}

// What the Runner before this one was told holds for the next goal too, in the same world
void Runner::TakeLearnedFrom(const Runner& from, bool sameWorld, bool sameFrame)
{
    mTurnedAway = from.mTurnedAway;
    mMattersWhen = from.mMattersWhen;
    if (from.StandsForAWhile())
    {
        mNearer = {from.mNearer.front()}; // (its goal is that cell: with no such place nothing leads there, and what he does on the way would have no way on)
    }
    mGates = from.mGates;
    // (the cells the game said no from: a frame later he may do it from there. Not those of a stop, whose places were the other Runner's, nor guesses)
    std::copy_if(from.mBarred.begin(), from.mBarred.end(), std::back_inserter(mBarred), [sameFrame](const Bar& bar) { return sameFrame && !bar.mGuess && bar.mPlace.mKind != PlaceKind::eNearer; });
    if (!sameWorld)
    {
        return;
    }
    mNevers = from.mNevers;
    mSleeping = from.mSleeping;
    const auto ofAStop = [&from](const Never& never) { // (its places were the other Runner's)
        Place place;
        const Action* action = from.WaitedFor(&never);
        return never.mNearer >= 0 || (action && action->Destination(place) && place.mKind == PlaceKind::eNearer);
    };
    mNevers.erase(std::remove_if(mNevers.begin(), mNevers.end(), ofAStop), mNevers.end());
    mDearEdges = from.mDearEdges;
}

} // namespace BotCore

#include "Runner.hpp"
#include "Widen.hpp"
#include "../ObjectTypes.hpp"

// What the Runner says of itself: the nevers in force and the report line.
namespace BotCore {

static const std::size_t kStopsLogged = 3; // search: the log shows the first stops of an answer

static const double kMicrosPerSecond = 1000000.0; // search: unit of the report
static const s64 kMicrosPerMilli = 1000;          // search: unit of the report

static const char* StopKindName(Bot::StopKind kind)
{
    switch (kind)
    {
        case Bot::StopKind::eNone: return "none";
        case Bot::StopKind::eAbeHurt: return "Abe hurt";
        case Bot::StopKind::eAbeDead: return "Abe dead";
        case Bot::StopKind::eMudokonKilled: return "Mudokon killed";
        case Bot::StopKind::ePilotFailed: return "pilot failed";
        case Bot::StopKind::eGoalNotReached: return "goal not reached";
        case Bot::StopKind::eHorizon: return "horizon";
        case Bot::StopKind::eMudokonGone: return "Mudokon gone";
        case Bot::StopKind::eDrivenDead: return "driven body dead";
        case Bot::StopKind::eFactNotTrue: return "a wait ran out";
        case Bot::StopKind::eKeepBroken: return "keep broken";
        case Bot::StopKind::eLeftPath: return "left the path";
    }
    return "?";
}

// Every kind of stop of the step's tries with its count, those that name nobody too: shows whether some start got past, and what stopped it then
std::string Runner::KindsText() const
{
    std::string out;
    for (const auto& kind : mKinds)
    {
        out += std::string(out.empty() ? "" : ", ") + StopKindName(kind.first) + " x" + std::to_string(kind.second);
    }
    return out.empty() ? "no stops" : out;
}

static std::string Stoppers(const Never& never)
{
    std::string out;
    for (const Never::Stopper& stopper : never.mStoppers)
    {
        out += std::string(out.empty() ? "" : ", ") + ReliveTypeName(stopper.mType) + " tlv " + stopper.mTlv.ToString() + " live " + stopper.mGuid.ToString() + " switch " + std::to_string(stopper.mSwitch) + " x" + std::to_string(stopper.mCount);
    }
    return out.empty() ? "nothing named" : out;
}

std::string Runner::NeverText(const Never& never)
{
    return never.mAction + ": stopped by " + Stoppers(never) + ", starts " + std::to_string(never.mFirstTried) + ".." + std::to_string(never.mLastTried) + ", " +
           std::to_string(never.mTries) + " tried";
}

void Counts::Add(const Counts& other)
{
    mSteps += other.mSteps;
    mTries += other.mTries;
    mAsks += other.mAsks;
    mNevers += other.mNevers;
    mNoLines += other.mNoLines;
    mSame += other.mSame;
    mCantAsk += other.mCantAsk;
    mPredictionDiffs = other.mPredictionDiffs; // (the Oracle counts them over the whole game)
    mBudgets += other.mBudgets;
    mFaults += other.mFaults;
    mFrames += other.mFrames;
    mPlans += other.mPlans;
    mOffers = other.mOffers;
    mAskMicros += other.mAskMicros;
    mPlanMicros += other.mPlanMicros;
}

std::string Counts::Text() const
{
    return "budgets " + std::to_string(mBudgets) + " faults " + std::to_string(mFaults) + " steps " + std::to_string(mSteps) + " asks " + std::to_string(mAsks) + " tries " + std::to_string(mTries) + " frames " + std::to_string(mFrames) +
           " nevers " + std::to_string(mNevers) + " no_lines " + std::to_string(mNoLines) + " same " + std::to_string(mSame) + " cant_ask " + std::to_string(mCantAsk) + " prediction_diffs " + std::to_string(mPredictionDiffs) + " plans " + std::to_string(mPlans) +
           " ask_s " + std::to_string(static_cast<double>(mAskMicros) / kMicrosPerSecond) + " plan_ms " + std::to_string(mPlanMicros / kMicrosPerMilli);
}

// One line of the log for each ask: where in the schedule, the way it takes, the starts asked
void Runner::LogAsk(const View& view, const Action& action)
{
    const std::size_t gaits = action.GaitsPerWay();
    const Bot::Starts starts = Widen::StartsOf(mStage);
    mAsk.Log("[core] ask " + action.Text() + " way " + std::to_string(mVariant / gaits) + " gait " + std::to_string(mVariant % gaits) + " first step '" + (mLastLine.empty() ? std::string() : mLastLine[0].mPrim.Text()) +
             "' stage " + std::to_string(mStage) + " starts " + std::to_string(starts.mFirst) + ".." + std::to_string(starts.mLast) + " every " + std::to_string(starts.mCoarse) + " at cell " + std::to_string(view.CellOf(Who::Abe())) + (mVariant == 0 && mStage == 0 ? " | " + action.WhyNoLine(view) : std::string()));
}

std::string Runner::LineText(const std::vector<Bot::LineStep>& line)
{
    std::string steps;
    for (std::size_t i = 0; i < line.size(); i++)
    {
        steps += " | " + std::to_string(i) + " " + (line[i].mUntil ? "until " + line[i].mUntilName : line[i].mPrim.Text());
    }
    return steps;
}

// The first failed try of each action step, and the first of each kind of stop and of thing that did it: one line a change of step, move or motion: how far a try got, and what he did there
void Runner::LogTrace(const std::vector<Bot::Answer::TraceRow>& trace, const std::string& what)
{
    if (trace.empty() || !mTracesShown.insert(what).second)
    {
        return;
    }
    mAsk.Log("[core] " + what + " line" + LineText(mLastLine));
    for (const Bot::Answer::TraceRow& row : trace)
    {
        mAsk.Log("[core] " + what + " trace start " + std::to_string(row.mStart) + " turn " + std::to_string(row.mTurn) + " step " + std::to_string(row.mStep) + " x " + std::to_string(row.mX) + " y " + std::to_string(row.mY) + " " + Bot::MoveName(row.mMove) + " motion " + std::to_string(row.mMotion) + " | " + row.mNote.Text());
    }
}

// One line for each answer: what was tried, and what stopped it, with the step of the line he was in (how far the deepest stop was)
void Runner::LogAnswer(const Bot::Answer& answer)
{
    std::string stops;
    std::size_t shown = 0;
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (shown++ < kStopsLogged)
        {
            stops += " [start " + std::to_string(stop.mStart) + " kind " + std::to_string(static_cast<s32>(stop.mKind)) + " " + ReliveTypeName(stop.mBy) + " step " + std::to_string(stop.mPrim) + " frame " + std::to_string(stop.mFrame) + (stop.mFact.empty() ? "" : " " + stop.mFact) +
                     (stop.mKind == Bot::StopKind::eKeepBroken && stop.mKeep >= 0 && static_cast<std::size_t>(stop.mKeep) < mKeepNames.size() ? " broke " + mKeepNames[static_cast<std::size_t>(stop.mKeep)] : std::string()) +
                     (stop.mFact.empty() ? std::string() : " (" + stop.mFact + ")") + " at " + std::to_string(stop.mX) + "," + std::to_string(stop.mY) + "]";
        }
    }
    const bool first = mTracesShown.empty();
    LogTrace(answer.mTrace, "try");
    answer.mVerdict == Bot::Verdict::ePass ? mAsk.Log("[core] passed" + LineText(mLastLine)) : void();
    mAsk.Log("[core] answer verdict " + std::to_string(static_cast<s32>(answer.mVerdict)) + " tried " + std::to_string(answer.mTried.size()) + " stops " + std::to_string(answer.mStops.size()) +
             stops);
    LogKindTraces(answer, first);
}

// The first try of each kind of stop, and of each killer, once per plan: what did it is in the log, not only how the first failed try went
void Runner::LogKindTraces(const Bot::Answer& answer, bool firstIsShown)
{
    for (std::size_t i = 0; i < answer.mKindTraces.size(); i++)
    {
        const Bot::Answer::KindTrace& of = answer.mKindTraces[i];
        const std::string what = std::string("kind try (") + StopKindName(of.mKind) + (of.mBy == ReliveTypes::eNone ? "" : std::string(" by ") + ReliveTypeName(of.mBy)) + ")";
        if (firstIsShown && i == 0)
        {
            mTracesShown.insert(what); // (the first failed try itself, in the log above)
            continue;
        }
        LogTrace(of.mRows, what);
    }
}

static const s32 kStepTriesBudget = 20000;      // search: a step of the plan that costs more is a flood, said as a sentence
static const u64 kStepFramesBudget = 150000; // search: frames the game plays for the tries of one step of the plan (counted, never timed: the load of the machine decides nothing)

// A step of the plan that has cost more tries or more frames than the budget: it is let go, with the sentence saying where the tries went
void Runner::CheckBudget(const Bot::Answer& answer, const View& view)
{
    if (mFault || mHavePlan == false || mAt >= mPlan.mSteps.size() || (mStepTries <= kStepTriesBudget && mStepFrames <= kStepFramesBudget))
    {
        return;
    }
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const std::size_t variants = action.Do(view).size();
    const std::string spent = "BUDGET: " + action.Text() + ", ways x gaits = " + std::to_string(variants) + " x widths " + std::to_string(Widen::Stages()) + ", so far " + std::to_string(mStepTries) + " tries, " +
           std::to_string(mStepFrames) + " frames played, at width " + std::to_string(mStage) + ", variant " + std::to_string(mVariant) + ", wishes " + (mWishes ? "kept" : "given up");
    mAsk.Log("[core] " + spent);
    mCount.mBudgets++;
    // (what tries a whole floor has had the no of this one: the place may have others)
    if (action.WhatItTries() == Action::Tried::eFloor && StopsAreOfThisCell(answer) && BarThisFloor(action, view))
    {
        return;
    }
    // (it is this action that is given up, not the goal: the plan goes on without it)
    mOverBudget = true;
    OnlyTheWallCounts(action, view, mStoppers);
    SayNever(action, answer, false);
}

// The action of the plan he is at
std::string Runner::InHand() const
{
    return mHavePlan && mAt < mPlan.mSteps.size() ? mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]->Text() : std::string();
}

} // namespace BotCore

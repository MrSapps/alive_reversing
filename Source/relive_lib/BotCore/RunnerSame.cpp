#include "Hang.hpp"
#include "Runner.hpp"
#include <algorithm>

// Two lines that press the same keys as far as the step the first one failed in fail alike: the game is the same game from the same world. So a way that begins as one
// that has failed at these starts, and goes its own way only behind the spot, is not asked. Nothing is judged here: it is the answer the game has given already.
namespace BotCore {

// All that a step does (empty: it can not be told from another, so it is like none)
static std::string TextOf(const Bot::LineStep& step)
{
    if (step.mDrive || (step.mUntil && step.mUntilName.empty()))
    {
        return "";
    }
    if (step.mUntil)
    {
        return "until " + step.mUntilName + " " + std::to_string(step.mUntilBits) + " " + std::to_string(step.mUntilMax);
    }
    const Bot::Prim& p = step.mPrim;
    std::string text = step.mHold ? "hold" : "do";
    for (const s32 value : {static_cast<s32>(p.mKind), p.mX, static_cast<s32>(p.mGait), static_cast<s32>(p.mFaceLeft), static_cast<s32>(p.mBits), p.mFrames, p.mRunUp, static_cast<s32>(p.mSlide), static_cast<s32>(p.mKeen), static_cast<s32>(p.mAfter), p.mRepeat, p.mRunOff, static_cast<s32>(p.mToHang), static_cast<s32>(p.mRunOut), p.mX2, p.mX3, p.mX4, static_cast<s32>(p.mWalkIn), static_cast<s32>(p.mIdleOffLine), p.mWalkMax})
    {
        text += " " + std::to_string(value);
    }
    return text;
}

std::vector<Bot::LineStep> Runner::AskLineOf(const View& view, const Action& action, std::size_t variant)
{
    Line line = action.Do(view)[variant];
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
        failed.mSteps.push_back(TextOf(mLastLine[i]));
    }
    if (std::none_of(failed.mSteps.begin(), failed.mSteps.end(), [](const std::string& step) { return step.empty(); }))
    {
        mFailedLines.push_back(failed);
    }
}

bool Runner::BeginsAsAFailedOne(const View& view, const Action& action, std::size_t variant)
{
    const std::string how = AskedHow();
    if (std::none_of(mFailedLines.begin(), mFailedLines.end(), [&how](const FailedLine& failed) { return failed.mHow == how; }))
    {
        return false;
    }
    std::vector<std::string> steps;
    for (const Bot::LineStep& step : AskLineOf(view, action, variant))
    {
        steps.push_back(TextOf(step));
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
    const Facts needs = action.Needs();
    return std::any_of(needs.begin(), needs.end(), [](const Fact& need) {
        Who who;
        Place begins;
        return AsIn(need, who, begins) && who.mKind == Who::Kind::eAbe;
    });
}

} // namespace BotCore

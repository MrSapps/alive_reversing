#include "Runner.hpp"
#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>

// The wait a line ends in, for what comes by itself after a switch is turned (a gate that opens by a timer): where it is the end of him to stand there, what the line is for
// is done before it.
namespace BotCore {

// The line's last step is a wait with no key held that comes after another wait (the one for the switch itself)
static bool EndsInAWait(const std::vector<Bot::LineStep>& line)
{
    return line.size() > 2 && line.back().mUntil && line.back().mUntilBits == 0 && line[line.size() - 2].mUntil;
}

// How many of its last steps are such waits: one, or as many as there are for what comes by itself after it (a gate and another by timers)
static s32 WaitsAtItsEnd(const Action& action, const std::vector<Bot::LineStep>& line)
{
    const Facts later = action.ComesLater();
    const auto comes = std::find_if(line.rbegin(), line.rend(), [&later](const Bot::LineStep& step) { return !step.mUntil || step.mUntilBits != 0 || std::none_of(later.begin(), later.end(), [&step](const Fact& fact) { return FactText(fact) == step.mUntilName; }); });
    return EndsInAWait(line) ? std::max(1, static_cast<s32>(comes - line.rbegin())) : 0;
}

// The line ends before those waits, and what comes next is asked from that very moment. One that opens the trap door under him ends as his feet touch the floor below
void Runner::WithoutTheWait(Bot::Ask& ask, const Action& action, const WorldView& view)
{
    const bool falls = action.TakesHisFloorAway(view);
    ask.mLine.resize(ask.mLine.size() - (falls ? 0u : static_cast<std::size_t>(WaitsAtItsEnd(action, ask.mLine))));
    ask.mComesDown = nullptr;
    ask.mSafeAfter = 0;
}

// Every try of a switch's line ended in such a wait, or in the turns he is to stay unhurt after the line, and it was the end of him:
// what the line is for is done before that wait
bool Runner::DiedInTheLastWait(const Action& action, const Bot::Answer& answer, const std::vector<Bot::LineStep>& line)
{
    const s32 at = static_cast<s32>(line.size()) - WaitsAtItsEnd(action, line);
    const auto inIt = [at](const Bot::Answer::Stop& stop) { return stop.mPrim >= at && stop.mKind == Bot::StopKind::eAbeDead; };
    // (what comes by itself after it keeps him nowhere: whoever has him at once when it is done has him before it when he begins later)
    return !answer.mStops.empty() && TurnsASwitch(action) && ((!action.ComesLater().empty() && inIt(*std::min_element(answer.mStops.begin(), answer.mStops.end(), [](const Bot::Answer::Stop& a, const Bot::Answer::Stop& b) { return a.mStart < b.mStart; }))) || std::all_of(answer.mStops.begin(), answer.mStops.end(), inIt));
}

// Nothing passes after the switch at any moment, and he lives through the turns after it he is watched for only to be as good as dead at the end of them: whatever he does from there,
// he is dead sooner than those turns were long. They were his to go in: the switch is asked again without them, and the way on is looked for from the very moment it is turned, also
// past the end of a step he can not stay at. So too where the turns were his end by themselves, and where it drops him among them: the turns until he stands were theirs. Once, and for
// the step in hand only: whatever passes without this comes first
bool Runner::AsksFromTheMoment(const Action& action, const WorldView& view)
{
    const s32 watched = action.TakesHisFloorAway(view) ? 0 : Widen::Tail();
    const bool falls = action.TakesHisFloorAway(view);
    const bool asGoodAsDead = mWayOn->LastEnd() >= 0 && (falls || mWayOn->LastEnd() < watched);
    if (mGoesOnWithoutAStay || mChainAction || !TurnsASwitch(action) || !(mEndsBeforeTheWait || asGoodAsDead))
    {
        return false;
    }
    mEndsBeforeTheWait = mGoesOnWithoutAStay = true;
    mLandsRunning = falls;
    mLater = mMoments = 0;
    mWayOnEnds.clear();
    mAsk.Log("[core] after " + action.Text() + " he is watched for " + std::to_string(watched) + " turns and has " + std::to_string(mWayOn->LastEnd()) + " left to live: asked without them, and the way on from that moment is played on with it, stay or no stay");
    return true;
}

// The same of the next action of the plan, asked from the end of the line under way: it opens the trap door under him, and by when he stands below they have him. The whole chain is asked
// again with the way on from the moment his feet touch, and played as it was seen
bool Runner::DropsHimRunning(const Action& action, const WorldView& view)
{
    WorldView there = view;
    there.PretendAt(Who::Abe(), mChainCell);
    if (mGoesOnWithoutAStay || !(mChainWho == Who::Abe()) || !action.TakesHisFloorAway(there) || mWayOn->LastEnd() < 0)
    {
        return false;
    }
    mGoesOnWithoutAStay = mLandsRunning = true;
    mLater = mMoments = 0;
    mWayOnEnds.clear();
    mAsk.Log("[core] after " + action.Text() + " every way on is the end of him from where he stands below: asked from the moment he comes down, and all of it is played on");
    return true;
}

} // namespace BotCore

#include "Runner.hpp"
#include "Widen.hpp"
#include "SligBody.hpp"
#include <algorithm>
#include <functional>

// The Runner's question to the game: the ask of one variant of an action at one width, and the ask of the next step of the plan from the end of a line
// before it is played (the chained ask).
namespace BotCore {

static const s32 kHorizonFrames = 1500; // search: a try longer than this is a no way

// A Slig he holds is the body the line drives: the Ask reads it (Abe's own state is still what the judge watches: Abe unhurt always)
static void SetDrivenBody(Bot::Ask& ask, const View& view, const Action& action)
{
    if (action.WhoDoes().mKind == Who::Kind::eSlig)
    {
        const Guid object = view.SligObject(action.WhoDoes().mId);
        ask.mDriven = object;
        ask.mReadBody = SligBody::Reader(object);
        ask.mEndsPossession = action.EndsPossession();
    }
}

// What the ask keeps true in every turn of a try: the action's own, and (not for the next ask of a chain) what the next action of the plan needs
void Runner::AddKeeps(Bot::Ask& ask, const View& view, const Action& action, bool then)
{
    if (!then)
    {
        mKeepNames.clear();
        mKeepFacts.clear();
    }
    for (const Fact& keep : then ? action.Keeps(view) : KeepsOf(view, action))
    {
        // (a kept fact holds until the line has done what it was for: the Mudokon the portal took is no longer with him, and the portal is gone)
        std::function<bool()> live = LiveOf(view, keep);
        std::vector<std::function<bool()>> ends;
        for (const Fact& end : action.Ends(view))
        {
            ends.push_back(LiveOf(view, end));
        }
        ask.mKeeps.push_back({[live, ends]() {
                                  return live() || std::any_of(ends.begin(), ends.end(), [](const std::function<bool()>& end) { return end(); });
                              },
                              FactText(keep)});
        if (!then)
        {
            mKeepNames.push_back(FactText(keep));
            mKeepFacts.push_back(keep);
        }
    }
}

// The ask for one variant of an action at one width. For the next ask of a chain (then) nothing of the step under way is touched or logged.
Bot::Ask Runner::MakeAsk(const View& view, const Action& action, s32 stage, std::size_t variant, bool then)
{
    Bot::Ask ask;
    ask.mLine = AskLineOf(view, action, variant);
    ask.mStarts = Widen::StartsOf(stage);
    Place stop;
    const bool waitsLong = action.Destination(stop) && !mStopsAreShort;
    ask.mSafeAfter = !action.WaitsThere() ? Widen::Tail() : waitsLong ? Widen::LongStay() : Widen::Stay();
    ask.mHorizon = kHorizonFrames;
    ask.mMaxTries = Widen::TriesOf(stage);
    if (!then && mLater > 0)
    {
        ask.mStarts = Widen::StartsOf(0);
        ask.mStarts.mFirst += mLater;
        ask.mStarts.mLast += mLater;
        ask.mMaxTries = Widen::TriesOf(0);
    }
    if (!then && StartsAbout(action, ask.mStarts))
    {
        ask.mMaxTries = 2 * Widen::TriesOf(0);
    }
    if (!then && mCloseUp >= 0)
    {
        ask.mStarts = CloseStarts();
        ask.mMaxTries = 2 * (ask.mStarts.mLast - ask.mStarts.mFirst + 1);
    }
    SetDrivenBody(ask, view, action);
    ask.mGoNow = then || mCloseUp < 0; // (a closer look goes by its starts only)
    ask.mWatchMudokons = true;
    if (!then)
    {
        mLastLine = ask.mLine;
        ask.mTrace = true;
        ask.mTraceNote = [this]() { return mAsk.Probe(); };
        LogAsk(view, action);
        ask.mPlay = true;
    }
    std::vector<std::function<bool()>> done;
    // (a way inside the path may not lead over an exit's cells: only the action that leaves it may)
    ask.mMayLeavePath = false;
    for (const Fact& fact : action.Changes())
    {
        ask.mMayLeavePath = ask.mMayLeavePath || KindOf(fact) == FactKind::eLeft;
        if (IsObservable(fact))
        {
            done.push_back(LiveOf(view, fact));
        }
    }
    ask.mDone.mKind = Bot::Goal::Kind::eFact;
    ask.mDone.mFact = [done](bool lineOver) {
        for (const auto& f : done)
        {
            if (!f())
            {
                return false;
            }
        }
        return lineOver;
    };
    AddKeeps(ask, view, action, then);
    return ask;
}

} // namespace BotCore

#include "Runner.hpp"
#include <algorithm>

// A stop is worth making when the way it is on goes on from it: what it was made for is asked from there, in the look-ahead, before he goes. It need not get through (there
// may be more to stop for behind it), but it has to get farther than it did without the stop.
namespace BotCore {

static const s32 kFarther = 4;      // search: cells
static const s32 kLatest = 640;     // search: the starts from the stop
static const s32 kLatestBelow = 160; // search: the same from where he waits for a hunter to go
static const s32 kStartsApart = 17; // search: every so many of them is tried (odd: a mine that comes round every 128 turns stood in the same eight places at every start 16 apart)

const Never* Runner::NeedOf(const Action& stop) const
{
    Place place;
    if (!stop.Destination(place) || place.mKind != PlaceKind::eNearer)
    {
        return nullptr;
    }
    const auto need = std::find_if(mNevers.begin(), mNevers.end(), [&place](const Never& never) { return never.mNearer == static_cast<s32>(place.mId); });
    return need == mNevers.end() ? nullptr : &*need;
}

s32 Runner::CellsLeft(const Action& action, const View& view, const std::vector<Bot::Answer::Stop>& hits)
{
    const std::vector<Cell> way = WayOf(action, view);
    return way.empty() || hits.empty() ? -1 : static_cast<s32>(way.size() - 1 - FarthestHit(view, way, hits));
}

// Every try from the stop came as far as only the best did before, and none of what had ended the others sooner (a saw) ended one: that lies behind him. But not where
// what ends them now hangs on a switch (an electric wall): it stays shut for him until that is turned, and that is done from here
bool Runner::IsPast(const Never& need, const Action& action, const View& view, const std::vector<Bot::Answer::Stop>& hits)
{
    const std::vector<Guid>& before = need.mComesAndGoes;
    return !before.empty() && !hits.empty() && std::all_of(hits.begin(), hits.end(), [&](const Bot::Answer::Stop& hit) {
        const s32 left = CellsLeft(action, view, {hit});
        const bool onASwitch = hit.mBy != ReliveTypes::eNone && view.SwitchOfThing(NumberOfGuid(hit.mByTlv)) >= 0;
        return left >= 0 && left <= need.mCellsLeft && !onASwitch && std::find(before.begin(), before.end(), hit.mByTlv) == before.end();
    });
}

// What a stop is for; and of a hunter drawn off to where he waits, the next action of the plan: it may stand right below him there, for good
const Action* Runner::WaitedFor(const Action& action, const Never* need) const
{
    const auto& all = mOffers.All();
    if (!need)
    {
        const bool draws = action.WaitsThere() && action.TurnsAway() != 0 && mNothingToChange.count(action.Text()) == 0;
        return draws && mAt + 1 < mPlan.mSteps.size() ? all[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])].get() : nullptr;
    }
    const auto wanted = std::find_if(all.begin(), all.end(), [need](const std::unique_ptr<Action>& a) { return a->Text() == need->mAction; });
    return wanted == all.end() ? nullptr : wanted->get();
}

// The asks from the end of a stop's line, a way and gait each, until one passes or gets farther
std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> Runner::OnFromTheStop(const Action* wanted, s32 cellsLeft)
{
    mFromStop = {};
    if (!wanted)
    {
        return nullptr;
    }
    mFromStop.mAction = wanted;
    mFromStop.mCellsLeft = cellsLeft;
    return [this](const Bot::Answer* answer) -> std::shared_ptr<Bot::Ask> {
        const std::unique_ptr<View> there = mAsk.Look();
        if (!there)
        {
            return nullptr;
        }
        GiveWhatIsLearned(*there);
        if (answer)
        {
            const s32 left = CellsLeft(*mFromStop.mAction, *there, answer->mStops);
            const Never* need = NeedOf(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]);
            mFromStop.mFarther = mFromStop.mFarther || (need && IsPast(*need, *mFromStop.mAction, *there, answer->mStops)) || (left >= 0 && mFromStop.mCellsLeft >= 0 && left + kFarther <= mFromStop.mCellsLeft);
            mFromStop.mVariant++;
        }
        const Lines lines = mFromStop.mAction->Do(*there);
        if (mFromStop.mFarther || mFromStop.mVariant >= lines.size())
        {
            return nullptr;
        }
        Bot::Ask then = MakeAsk(*there, *mFromStop.mAction, 0, mFromStop.mVariant, true);
        // (a hunter that is off his screen does not stir: a few starts from there say as much as many)
        const s32 latest = mFromStop.mCellsLeft < 0 ? kLatestBelow : kLatest;
        then.mStarts = {0, latest, 1, kStartsApart};
        then.mMaxTries = latest / kStartsApart + 1;
        then.mPlay = false;
        return std::make_shared<Bot::Ask>(std::move(then));
    };
}

// Nothing from the stop got through: he goes there all the same when one got farther, else the cell is no use
void Runner::StopLedNowhere(const Action& stop, const View& view, const Bot::Answer& then, s32 start)
{
    const std::string what = mFromStop.mAction->Text();
    if (mFromStop.mFarther)
    {
        mNoWayOnAsked = true;
        mAsk.Log("[core] from the end of " + stop.Text() + " " + what + " gets farther: he goes there");
        return;
    }
    if (stop.TurnsAway() != 0)
    {
        mLater = NextMoment(start);
        if (mLater > 0)
        {
            return; // (drawn at another moment it stands elsewhere below him)
        }
        mAsk.Log("[core] from the end of " + stop.Text() + " " + what + " has no way: another place first");
        NoteStoppers(then, view);
        SayNever(stop, then, true); // (let go when nothing else is left)
        return;
    }
    const Cell end = stop.EndCell(view, mVariant);
    mAsk.Log("[core] from the end of " + stop.Text() + " (cell " + std::to_string(end) + ") " + what + " gets no farther: not there");
    Place place;
    stop.Destination(place);
    if (end < 0 || view.CellsOf(place).size() < 2)
    {
        SayNever(stop, then, false); // (it was the last: what it was for does without)
        return;
    }
    mBarred.push_back({stop.Text(), place, end});
    mHavePlan = false;
}

} // namespace BotCore

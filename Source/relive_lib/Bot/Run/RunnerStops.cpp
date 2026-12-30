#include "Runner.hpp"
#include "Widen.hpp"
#include <algorithm>

// A stop is worth making when the way it is on goes on from it: what it was made for is asked from there, in the look-ahead, before he goes. It need not get through (there
// may be more to stop for behind it), but it has to get farther than it did without the stop.
namespace BotCore {

static const s32 kFarther = 4;      // search: cells
static const s32 kLatest = 640;     // search: the starts from the stop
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

s32 Runner::CellsLeft(const Action& action, const WorldView& view, const std::vector<Bot::Answer::Stop>& hits)
{
    const std::vector<Cell> way = WayOf(action, view);
    return way.empty() || hits.empty() ? -1 : static_cast<s32>(way.size() - 1 - FarthestHit(view, way, hits));
}

// Every try from the stop came as far as only the best did before, and none of what had ended the others sooner (a saw) ended one: that lies behind him. But not where
// what ends them now hangs on a switch (an electric wall): it stays shut for him until that is turned, and that is done from here
bool Runner::IsPast(const Never& need, const Action& action, const WorldView& view, const std::vector<Bot::Answer::Stop>& hits)
{
    const std::vector<Guid>& before = need.mComesAndGoes;
    return !before.empty() && !hits.empty() && std::all_of(hits.begin(), hits.end(), [&](const Bot::Answer::Stop& hit) {
        const s32 left = CellsLeft(action, view, {hit});
        const bool onASwitch = hit.mBy != ReliveTypes::eNone && view.SwitchOfThing(NumberOfGuid(hit.mByTlv)) >= 0;
        return left >= 0 && left <= need.mCellsLeft && !onASwitch && std::find(before.begin(), before.end(), hit.mByTlv) == before.end();
    });
}

// What a stop is for
const Action* Runner::WaitedFor(const Never* need) const
{
    const auto& all = mOffers.All();
    const auto wanted = std::find_if(all.begin(), all.end(), [need](const std::unique_ptr<Action>& a) { return need && a->Text() == need->mAction; });
    return wanted == all.end() ? nullptr : wanted->get();
}

void Runner::NoteNearestFromTheStop(const std::vector<Bot::Answer::Stop>& stops)
{
    for (const Bot::Answer::Stop& stop : stops)
    {
        const Near near{mFromStop.mVariant, stop.mStart, -stop.mPrim, stop.mFrame - stop.mStart};
        const Near& best = mFromStop.mNearest;
        if (stop.mPrim > 0 && Widen::TheGameStoppedIt(stop) && (best.mLived == 0 || near.mStepsLeft < best.mStepsLeft || (near.mStepsLeft == best.mStepsLeft && near.mLived > best.mLived)))
        {
            mFromStop.mNearest = near;
        }
    }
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
        const std::unique_ptr<WorldView> there = mAsk.Look();
        if (!there)
        {
            return nullptr;
        }
        GiveWhatIsLearned(*there);
        if (answer)
        {
            const s32 left = CellsLeft(*mFromStop.mAction, *there, answer->mStops);
            const Never* need = NeedOf(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]);
            mFromStop.mFarther = mFromStop.mFarther || (need && !mFromStop.mLooksClose && IsPast(*need, *mFromStop.mAction, *there, answer->mStops)) || (left >= 0 && mFromStop.mCellsLeft >= 0 && left + kFarther <= mFromStop.mCellsLeft);
            NoteNearestFromTheStop(answer->mStops);
            mFromStop.mVariant++;
        }
        const Lines lines = mFromStop.mAction->InputToPerform(*there);
        // (before the last word every start around the try that got furthest: a gap between two mines may be open for less than the turns between the starts)
        const bool closer = !mFromStop.mFarther && !mFromStop.mLooksClose && mFromStop.mVariant >= lines.size() && mFromStop.mNearest.mLived > 0;
        mFromStop.mVariant = closer ? mFromStop.mNearest.mVariant : mFromStop.mVariant;
        if (mFromStop.mFarther || mFromStop.mLooksClose || mFromStop.mVariant >= lines.size())
        {
            return nullptr;
        }
        mFromStop.mLooksClose = closer;
        Bot::Ask then = MakeAsk(*there, *mFromStop.mAction, 0, mFromStop.mVariant, true);
        then.mStarts = {0, kLatest, 1, kStartsApart};
        then.mMaxTries = kLatest / kStartsApart + 1;
        if (closer)
        {
            const s32 start = mFromStop.mNearest.mStart;
            then.mStarts = {std::max(0, start - kStartsApart / 2), start + kStartsApart / 2, 1, 1};
        }
        then.mPlay = false;
        return std::make_shared<Bot::Ask>(std::move(then));
    };
}

// The last of all: no way there at any start, and the stops on it were given up because a Slig that did not know of him saw him on the way to each. Seen he may still get to one, and be out
// of its sight there: they are asked once more without that wish
bool Runner::StopWhereHeIsSeen(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    const auto stops = mSeenAtStops.find(action.Text());
    if (stops == mSeenAtStops.end() || stops->second)
    {
        return false;
    }
    stops->second = true;
    mNoStopAt.erase(action.Text());
    mStopsMade.erase(action.Text());
    return StopOnTheWay(action, view, answer);
}

// Nothing from the stop got through: he goes there all the same when one got farther, else the cell is no use
void Runner::StopLedNowhere(const Action& stop, const WorldView& view, const Bot::Answer& then)
{
    const std::string what = mFromStop.mAction->Text();
    const Cell end = stop.EndCell(view, mVariant);
    const std::vector<Cell> way = mFromStop.mFarther ? std::vector<Cell>() : WayOf(*mFromStop.mAction, view);
    const std::vector<Cell> landings = way.empty() ? way : LandingsOnTheWay(view, way, way.size());
    // (beyond a well or a portal he can wait for his moment as long as he likes, with what comes and goes on this side of it behind him: Bonewerkz, four drills before a well)
    const bool beyond = end >= 0 && std::find(landings.begin(), landings.end(), end) != landings.end();
    if (mFromStop.mFarther || beyond)
    {
        mNoWayOnAsked = true;
        mAsk.Log("[core] from the end of " + stop.Text() + " " + what + (beyond ? " gets no farther, but he is let out there: he goes there" : " gets farther: he goes there"));
        return;
    }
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
    mReplans--; // (the next cell of the same stop is no new plan: thirty of them left none for what else could be done from here)
}

static const s32 kOfARow = 2; // search: cells: with no more than one between them he has nowhere to take off from the second

// The mines of a row stop him together: a jump over it is another one when any of them is gone, so those that lie beside one that stopped him are named too
void Runner::NoteTheRow(const WorldView& view)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (std::size_t i = 0; i < mStoppers.size(); i++)
    {
        const auto its = std::find_if(view.FloorMines().begin(), view.FloorMines().end(), [&](const FloorMine& mine) { return mine.mGuid == mStoppers[i].mTlv && mine.mCell >= 0; });
        for (const FloorMine& other : its == view.FloorMines().end() ? std::vector<FloorMine>() : view.FloorMines())
        {
            const Bot::NavNode& at = nodes[static_cast<std::size_t>(its->mCell)];
            const bool beside = other.mCell >= 0 && view.FloorOf(other.mCell) == view.FloorOf(its->mCell) && std::abs(nodes[static_cast<std::size_t>(other.mCell)].mX - at.mX) <= kOfARow * Bot::NavGraph::GridStep(at.mHalf);
            if (beside && std::none_of(mStoppers.begin(), mStoppers.end(), [&other](const Never::Stopper& s) { return s.mTlv == other.mGuid; }))
            {
                Never::Stopper stopper;
                stopper.mType = ReliveTypes::eMine;
                stopper.mGuid = stopper.mTlv = other.mGuid;
                stopper.mKey = KeyOf(stopper);
                mStoppers.push_back(stopper);
            }
        }
    }
}

} // namespace BotCore

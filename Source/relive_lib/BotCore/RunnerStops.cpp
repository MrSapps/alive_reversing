#include "Runner.hpp"
#include "Widen.hpp"
#include <algorithm>

// A stop is worth making when the way it is on goes on from it: what it was made for is asked from there, in the look-ahead, before he goes. It need not get through (there
// may be more to stop for behind it), but it has to get farther than it did without the stop.
namespace BotCore {

static const s32 kFarther = 4;      // search: cells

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

// The asks of that action from the end of a line, a way and gait each, at every moment of a round, until one passes. From a stop it is enough to get farther
std::shared_ptr<Bot::Ask> Runner::NextFromTheEnd(const Bot::Answer* answer)
{
    const std::unique_ptr<View> there = mAsk.Look();
    if (!there)
    {
        return nullptr;
    }
    GiveWhatIsLearned(*there);
    if (answer)
    {
        const s32 left = mFrom.mStop ? CellsLeft(*mFrom.mAction, *there, answer->mStops) : -1;
        mFrom.mFarther = mFrom.mFarther || (left >= 0 && mFrom.mCellsLeft >= 0 && left + kFarther <= mFrom.mCellsLeft);
        mFrom.mVariant++;
    }
    else
    {
        mFrom.mCell = there->CellOf(mFrom.mAction->WhoDoes());
    }
    const Lines lines = mFrom.mAction->Do(*there);
    if (mFrom.mFarther || mFrom.mVariant >= lines.size() || (!mFrom.mStop && lines.size() != 1) || AskLineOf(*there, *mFrom.mAction, mFrom.mVariant).empty())
    {
        return nullptr;
    }
    Bot::Ask then = MakeAsk(*there, *mFrom.mAction, 0, mFrom.mVariant, true);
    then.mStarts = Widen::WholeRound();
    then.mMaxTries = Widen::TriesOf(then.mStarts);
    then.mPlay = false;
    return std::make_shared<Bot::Ask>(std::move(then));
}

// Nothing from the stop got through: he goes there all the same when one got farther, else the cell is no use
void Runner::StopLedNowhere(const Action& stop, const View& view, const Bot::Answer& then)
{
    const std::string what = mFrom.mAction->Text();
    if (mFrom.mFarther)
    {
        mFartherOnly = static_cast<s32>(mVariant);
        mAsk.Log("[core] from the end of " + stop.Text() + " " + what + " gets farther: he goes there if he is safe there");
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

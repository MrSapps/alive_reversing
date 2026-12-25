#include "Runner.hpp"
#include "Actions/Go.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>

// No start of a whole way gets through, but some get past the first thing on it: what they show is when to set out for a stop behind it.
namespace BotCore {

static const s32 kAround = 24; // search: the starts about that of the try that got farthest
static const s32 kAroundCoarse = 8; // search: every 8th of them is tried first

static const std::size_t kMomentsOfAStop = 6;  // search: so many moments a try got far at are tried again for a stop
static const std::size_t kAsFar = 12;          // search: the cells short of the farthest that are as far

// The starts of the tries that got farthest, the farthest first, none about another
std::vector<s32> Runner::StartsThatGotFar(const View& view, const std::vector<Cell>& way) const
{
    std::vector<std::pair<std::size_t, s32>> far; // how far, the start
    std::transform(mHits.begin(), mHits.end(), std::back_inserter(far), [&](const Bot::Answer::Stop& hit) { return std::make_pair(FarthestHit(view, way, {hit}), hit.mStart); });
    std::stable_sort(far.begin(), far.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<s32> starts;
    for (const auto& one : far)
    {
        const bool known = std::any_of(starts.begin(), starts.end(), [&one](s32 start) { return std::abs(start - one.second) <= kAround; });
        if (!known && one.first + kAsFar >= far[0].first && starts.size() < kMomentsOfAStop)
        {
            starts.push_back(one.second);
        }
    }
    return starts;
}

// Every start failed, but some got farther than the others: a stop short of where they ended, asked about from those starts
bool Runner::StopWhereOneGot(const Action& action, const View& view, const Bot::Answer& answer)
{
    const std::vector<Cell> way = WayOf(action, view);
    if (way.empty() || mHits.empty() || !mStoppedFar.insert(action.Text()).second)
    {
        return false;
    }
    const std::vector<s32> starts = StartsThatGotFar(view, way);
    mStopsMade.erase(action.Text());
    if (!StopOnTheWay(action, view, answer))
    {
        return false;
    }
    std::string text;
    std::for_each(starts.begin(), starts.end(), [&text](s32 start) { text += " " + std::to_string(start); });
    mAsk.Log("[core] " + action.Text() + ": the tries that got farthest began at" + text + ": the stop is asked about those first");
    mStartAbout[Go(Who::Abe(), {PlaceKind::eNearer, static_cast<u32>(mNearer.size() - 1)}).Text()] = starts;
    return true;
}

// That start is done with: false when there was none
bool Runner::NextStartAbout(const Action& action)
{
    const auto about = mStartAbout.find(action.Text());
    if (about == mStartAbout.end())
    {
        return false;
    }
    about->second.erase(about->second.begin());
    if (about->second.empty())
    {
        mStartAbout.erase(about);
    }
    return true;
}

// The starts of an action's first ask, when it is known about when it works
bool Runner::StartsAbout(const Action& action, Bot::Starts& starts) const
{
    const auto about = mStartAbout.find(action.Text());
    if (about == mStartAbout.end() || about->second.empty())
    {
        return false;
    }
    starts = {std::max(0, about->second.front() - kAround), about->second.front() + kAround, 1, kAroundCoarse};
    return true;
}

} // namespace BotCore

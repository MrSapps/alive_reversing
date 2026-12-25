#include "Fry.hpp"
#include "../Line.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const s32 kTimesAWalk = 3;          // search: dearer than a way round it
static const std::size_t kDepthsTried = 8; // search: how many of the cells past the beam he turns back from, spread over them
static const s32 kABeat = 120;             // search: the turns the hunter is given to come into the beam (it may be on for no longer than the pull)

Lines Fry::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || std::none_of(mLever.mStands.begin(), mLever.mStands.end(), [here](const Lever::Stand& s) { return s.mCell == here; }))
    {
        return {};
    }
    const Lever::Stand stand = PullsFrom(view);
    Lines lines;
    for (std::size_t i = 1; i <= kDepthsTried; i++)
    {
        const Cell far = mPast[(mPast.size() - 1) * i / kDepthsTried];
        Line line = WayLine(view.Map(), view.WayEdges(here, far, true), Bot::Gait::eRun);
        const Line back = WayLine(view.Map(), view.WayEdges(far, stand.mCell, true), Bot::Gait::eRun);
        line.insert(line.end(), back.begin(), back.end());
        line.push_back(Step::Face(stand.mFaceLeft));
        line.push_back(Step::Press(Bot::Btn::eAction)); // (no wait for the switch: something else may put it back at once, and the beam was on all the same)
        line.push_back(Step::Until(Dead(mHunter.mId), kABeat));
        lines.push_back(line);
    }
    return lines;
}

// Of the cells the lever is pulled from, the one nearest the beam: he comes back to it first, and it is the hunter that must be too late
Lever::Stand Fry::PullsFrom(const View& view) const
{
    const auto far = [&](const Lever::Stand& s) { return view.WalkFrames(s.mCell, mPast.front()); };
    return *std::min_element(mLever.mStands.begin(), mLever.mStands.end(), [&far](const Lever::Stand& a, const Lever::Stand& b) { return far(a) < far(b); });
}

s32 Fry::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

// The cells of the lever's own floor the way to which goes through a beam that its pull puts on, the nearest first
static std::vector<Cell> PastItsBeam(const View& view, const Lever& lever, Cell stand)
{
    const Bot::NavGraph& map = view.Map();
    const auto itsBeam = [&](s32 edge)
    {
        const s32 fence = map.Edges()[static_cast<std::size_t>(edge)].mFence;
        const Bot::NavFeature* f = fence < 0 ? nullptr : &map.Input().mFeatures[static_cast<std::size_t>(fence)];
        return f && f->mBeam && f->mSwitch == lever.mSwitch && (lever.mValueAfterPull != 0) != f->mStartClosed;
    };
    std::vector<std::pair<s32, Cell>> found;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const std::vector<s32> way = view.StretchOf(cell) == view.StretchOf(stand) ? view.WayEdges(stand, cell, true) : std::vector<s32>();
        if (std::any_of(way.begin(), way.end(), itsBeam))
        {
            found.push_back({static_cast<s32>(way.size()), cell});
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<Cell> past;
    std::transform(found.begin(), found.end(), std::back_inserter(past), [](const auto& at) { return at.second; });
    return past;
}

void Fry::Find(const View& view, Offers& offers)
{
    const std::vector<Bot::NavFeature>& features = view.Map().Input().mFeatures;
    for (const Lever& lever : view.Levers())
    {
        const bool hasABeam = std::any_of(features.begin(), features.end(), [&lever](const Bot::NavFeature& f) { return f.mBeam && f.mSwitch == lever.mSwitch; });
        if (lever.mKind != Lever::Kind::eLever || lever.mStands.empty() || !hasABeam || view.Hunters().empty())
        {
            continue;
        }
        const std::vector<Cell> past = PastItsBeam(view, lever, lever.mStands.front().mCell);
        for (const Hunter& hunter : view.Hunters())
        {
            if (!past.empty() && !hunter.mEatsMeat)
            {
                offers.Add<Fry>(hunter, lever, past);
            }
        }
    }
}

} // namespace BotCore

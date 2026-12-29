#include "Fry.hpp"
#include "../Scrabs/Lure.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const s32 kTimesAWalk = 3;          // search: dearer than a way round it
static const std::size_t kDepthsTried = 8; // search: how many of the cells past the beam he turns back from, spread over them
static const s32 kABeat = 120;             // search: the turns the hunter is given to come into the beam (it may be on for no longer than the pull)

Lines Fry::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || std::none_of(mLever.mStands.begin(), mLever.mStands.end(), [here](const Lever::Stand& s) { return s.mCell == here; }))
    {
        return {};
    }
    const bool byLift = mPast.empty();
    s32 from = -1; // (the stop the lift stands at, on his way, and the one the pull sends it to)
    s32 to = -1;
    const std::vector<Cell> past = byLift ? PastItsLift(view, here, from, to) : mPast;
    const Lever::Stand stand = byLift ? *std::find_if(mLever.mStands.begin(), mLever.mStands.end(), [here](const Lever::Stand& s) { return s.mCell == here; }) : PullsFrom(view);
    std::vector<std::pair<Line, Cell>> outs; // his way out, and the cell he turns back from
    Cell last = -1;
    for (std::size_t i = 1; i <= kDepthsTried && !past.empty(); i++)
    {
        const Cell far = past[(past.size() - 1) * i / kDepthsTried];
        if (byLift && far == last)
        {
            continue;
        }
        last = far;
        outs.push_back({WayLine(view.Map(), view.WayEdges(here, far, true), Bot::Gait::eRun), far});
    }
    // (one that stands where its screen begins has him before he is at any of those: only until it is after him, at a walk, from which he turns at once)
    const std::vector<Cell> in = byLift && !past.empty() ? Lure::WayIn(view, mHunter, Bot::Gait::eWalk) : std::vector<Cell>();
    if (in.size() > 1)
    {
        outs.push_back({Lure::UntilItHunts(view, mHunter, in, Bot::Gait::eWalk), in.back()});
    }
    Lines lines;
    for (const auto& out : outs)
    {
        Line line = out.first;
        const Line back = WayLine(view.Map(), view.WayEdges(out.second, stand.mCell, true), Bot::Gait::eRun);
        line.insert(line.end(), back.begin(), back.end());
        if (!back.empty() && back.back().mKind == Step::Kind::eMoveTo && back.back().mGait == Bot::Gait::eRoll)
        {
            line.push_back(Step::Press(Bot::Btn::eUp)); // (a roll ends crouched, and a lever is not pulled from a crouch)
        }
        line.push_back(Step::Face(stand.mFaceLeft));
        if (byLift)
        {
            line.push_back(Step::Until(OnALift(mHunter.mId, from)));
        }
        line.push_back(Step::Press(Bot::Btn::eAction)); // (no wait for the switch: something else may put it back at once, and the beam was on all the same)
        for (const Fact& then : byLift ? Facts{LiftsRest(false), OnALift(mHunter.mId, to), LiftsRest()} : Facts())
        {
            line.push_back(Step::Until(then));
        }
        if (!byLift)
        {
            line.push_back(Step::Until(Dead(mHunter.mId), kABeat));
        }
        lines.push_back(line);
    }
    return lines;
}

// The cells of his way to the hunter that lie past the platform of the lift the lever moves, the nearest first (none: the lift is not on that way now)
std::vector<Cell> Fry::PastItsLift(const WorldView& view, Cell here, s32& from, s32& to) const
{
    std::vector<Cell> past;
    bool over = false;
    for (const s32 edge : mHunter.mCell < 0 ? std::vector<s32>() : view.WayEdges(here, mHunter.mCell)) // (at a walk: a run may jump the shaft)
    {
        const Cell cell = view.Map().Edges()[static_cast<std::size_t>(edge)].mTo;
        const s32 sent = view.SendsTheLiftOf(mLever, cell);
        const bool on = sent >= 0 && sent != view.Map().Nodes()[static_cast<std::size_t>(cell)].mLiftStop; // (not where the pull would leave it)
        from = on ? view.Map().Nodes()[static_cast<std::size_t>(cell)].mLiftStop : from;
        to = on ? sent : to;
        over = over || on;
        if (over && !on)
        {
            past.push_back(cell);
        }
    }
    return past;
}

// Of the cells the lever is pulled from, the one nearest the beam: he comes back to it first, and it is the hunter that must be too late
Lever::Stand Fry::PullsFrom(const WorldView& view) const
{
    const auto far = [&](const Lever::Stand& s) { return view.WalkFrames(s.mCell, mPast.front()); };
    return *std::min_element(mLever.mStands.begin(), mLever.mStands.end(), [&far](const Lever::Stand& a, const Lever::Stand& b) { return far(a) < far(b); });
}

s32 Fry::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

// The cells of the lever's own floor the way to which goes through a beam that its pull puts on, the nearest first
static std::vector<Cell> PastItsBeam(const WorldView& view, const Lever& lever, Cell stand)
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
        const std::vector<s32> way = view.FloorOf(cell) == view.FloorOf(stand) ? view.WayEdges(stand, cell, true) : std::vector<s32>();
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

void Fry::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Bot::NavFeature>& features = view.Map().Input().mFeatures;
    for (const Lever& lever : view.Levers())
    {
        const bool hasABeam = std::any_of(features.begin(), features.end(), [&lever](const Bot::NavFeature& f) { return f.mBeam && f.mSwitch == lever.mSwitch; });
        if (lever.mKind != Lever::Kind::eLever || lever.mStands.empty() || view.Hunters().empty())
        {
            continue;
        }
        bool movesALift = false;
        for (std::size_t i = 0; i < view.Map().Nodes().size() && !movesALift; i++)
        {
            movesALift = view.SendsTheLiftOf(lever, static_cast<Cell>(i)) >= 0;
        }
        for (const Hunter& hunter : movesALift ? view.Hunters() : std::vector<Hunter>())
        {
            if (!hunter.mEatsMeat)
            {
                offers.Add<Fry>(hunter, lever, std::vector<Cell>());
            }
        }
        if (!hasABeam)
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

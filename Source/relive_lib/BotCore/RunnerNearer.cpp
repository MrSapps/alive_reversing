#include "Runner.hpp"
#include <algorithm>
#include <cstdlib>

// A thing whose clock begins as he comes (a saw the game makes when its screen is loaded): it hits him the same time after EVERY start, however long he waited
// where he was. No wider start helps then: he goes to its screen first, and the starts are tried from there.
namespace BotCore {

static const std::size_t kStartsToCompare = 3; // search: fewer starts than this say nothing about being alike
static const std::size_t kCellsOff = 2;        // search: the cells before the one he was hit in that are left out (the ask says whether the others are safe)

// The game says what ended the try: a thing of it, or how he died with none (a fall through a trap door)
static bool Named(const Bot::Answer::Stop& stop)
{
    return stop.mBy != ReliveTypes::eNone || stop.mHow[0] != 0;
}

void Runner::NoteAlike(const Bot::Answer& answer)
{
    const std::vector<Bot::Answer::Stop>& stops = answer.mStops;
    // Starts while he was still at the end of another motion are one and the same start (the same frame of the game each time): they say nothing, the
    // next width does. Nor does a way that nothing in the game stopped
    const auto sameFrame = [&stops](const Bot::Answer::Stop& s) { return s.mFrame == stops[0].mFrame; };
    const auto unnamed = [](const Bot::Answer::Stop& s) { return !Named(s); };
    const bool oneStart = stops.size() >= kStartsToCompare && stops[0].mStart != stops[1].mStart && std::all_of(stops.begin(), stops.end(), sameFrame);
    if (oneStart || std::all_of(stops.begin(), stops.end(), unnamed))
    {
        mAlikeLater = mAlikeLater || oneStart;
        return;
    }
    // (one step between the starts is let pass: the first start may still have a turn or a slide to end before the line begins)
    const s32 step = stops.size() >= kStartsToCompare ? stops[1].mStart - stops[0].mStart : 0;
    const bool alike = stops.size() >= kStartsToCompare && std::all_of(stops.begin(), stops.end(), [&stops, step](const Bot::Answer::Stop& s) {
        // (the same thing of the path: its object is made as its screen is loaded, so it is another one, with another id, in every try)
        const bool same = s.mById == stops[0].mById || (s.mByTlv.IsValid() && s.mByTlv == stops[0].mByTlv);
        return Named(s) && same && std::abs((s.mFrame - s.mStart) - (stops[1].mFrame - stops[1].mStart)) <= step;
    });
    mAlike = mAlike && alike;
    if (alike)
    {
        mAlikeHits.push_back(stops[0]);
    }
}

// He is hit within a step or two of where he comes in: the cells of that floor from there on, short of the nearest spot he was hit in (a run into the screen
// ends a cell or two further than the first)
static std::vector<Cell> CellsWhereHeComesIn(const View& view, Cell first, const std::vector<Bot::Answer::Stop>& hits)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& in = nodes[static_cast<std::size_t>(first)];
    s32 reach = std::abs(hits[0].mX - in.mX);
    for (const Bot::Answer::Stop& stop : hits)
    {
        reach = std::min(reach, std::abs(stop.mX - in.mX));
    }
    std::vector<Cell> cells = {first};
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& node = nodes[i];
        const bool towards = (node.mX > in.mX) == (hits[0].mX > in.mX);
        if (static_cast<Cell>(i) != first && node.mLine == in.mLine && node.mHalf == in.mHalf && towards && std::abs(node.mX - in.mX) < reach && view.Map().CameraOf(node.mX, node.mY) == view.Map().CameraOf(in.mX, in.mY))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// The cells of the way there that are on the screen he was hit on, short of that spot: the action needs him to stand in one of them first
bool Runner::ComeNearer(const Action& action, const View& view, const Bot::Answer& answer)
{
    const Cell from = view.CellOf(Who::Abe());
    const Cell to = action.EndCell(view, 0);
    Place place;
    const bool nearerAlready = action.Destination(place) && place.mKind == PlaceKind::eNearer; // (the way to there is not cut in two again)
    if (nearerAlready || !mAlike || mAlikeHits.empty() || action.WhoDoes().mKind != Who::Kind::eAbe || from < 0 || to < 0)
    {
        return false;
    }
    std::vector<Cell> way = {from};
    for (const s32 edge : view.WayEdges(from, to))
    {
        way.push_back(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo);
    }
    // (the spot the farthest try came to: a gait that is heard may end before the thing that matters)
    std::size_t hit = 0;
    for (const Bot::Answer::Stop& stop : mAlikeHits)
    {
        std::size_t nearest = 0;
        s32 best = -1;
        for (std::size_t i = 0; i < way.size(); i++)
        {
            const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(way[i])];
            const s32 off = std::abs(node.mX - stop.mX) + std::abs(node.mY - stop.mY);
            if (node.mHalf == stop.mHalf && (best < 0 || off < best))
            {
                best = off;
                nearest = i;
            }
        }
        hit = std::max(hit, nearest);
    }
    const auto screenOf = [&view](Cell cell) {
        const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
        return view.Map().CameraOf(node.mX, node.mY);
    };
    std::vector<Cell> cells;
    for (std::size_t i = 0; i + kCellsOff < hit; i++)
    {
        if (screenOf(way[i]) == screenOf(way[hit]))
        {
            cells.push_back(way[i]);
        }
    }
    if (cells.empty())
    {
        cells = CellsWhereHeComesIn(view, *std::find_if(way.begin(), way.end(), [&](Cell cell) { return screenOf(cell) == screenOf(way[hit]); }), mAlikeHits);
    }
    if (cells.empty() || std::find(cells.begin(), cells.end(), from) != cells.end())
    {
        return false;
    }
    Never need = MakeNever(action, answer);
    need.mNearer = static_cast<s32>(mNearer.size());
    mAsk.Log("[core] " + action.Text() + ": hit the same time after every start (" + NeverText(need) + "): its clock begins as he comes: first to its screen, " + std::to_string(cells.size()) + " cells");
    mNearer.push_back(cells);
    mNevers.push_back(need);
    mHavePlan = false;
    return true;
}

} // namespace BotCore

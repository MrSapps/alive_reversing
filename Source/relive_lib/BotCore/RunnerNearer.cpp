#include "Runner.hpp"
#include "Actions/Go.hpp"
#include "Hang.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>

// A way with a stop on it. Two reasons to stop: a thing whose clock begins as he comes (a saw the game makes when its screen is loaded) hits him the same
// time after EVERY start, so he goes to its screen first; or no start gets past something at the first widths, so the way is cut short of it, at a cell he can
// stay in, and the starts are tried from there. Such a cell is the place eNearer, which the action needs from then on; a rest that fails is cut again.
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
    // (a Slig that noticed him ended the try too, where he was then)
    const auto noticed = [this](const Bot::Answer::Stop& s) {
        return s.mKind == Bot::StopKind::eKeepBroken && s.mKeep >= 0 && static_cast<std::size_t>(s.mKeep) < mKeepFacts.size() && KindOf(mKeepFacts[static_cast<std::size_t>(s.mKeep)]) == FactKind::eCalm;
    };
    std::copy_if(stops.begin(), stops.end(), std::back_inserter(mHits), [&noticed](const Bot::Answer::Stop& s) { return (Named(s) || noticed(s)) && s.mPrim >= 0; });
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

static s32 ScreenOf(const View& view, Cell cell)
{
    const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
    return view.Map().CameraOf(node.mX, node.mY);
}

// The cells of the action's nearest way from where he stands, that one first (none: it is no way of his, or it ends where he waits:
// such a stop, which is not cut in two again, or what comes after him is meant to)
static std::vector<Cell> WayOf(const Action& action, const View& view)
{
    const Cell from = view.CellOf(Who::Abe());
    const Cell to = action.EndCell(view, 0);
    if (from < 0 || to < 0 || action.WhoDoes().mKind != Who::Kind::eAbe || action.WaitsThere())
    {
        return {};
    }
    std::vector<Cell> way = {from};
    for (const s32 edge : view.WayEdges(from, to))
    {
        way.push_back(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo);
    }
    return way.size() > 1 ? way : std::vector<Cell>(); // (he is there: there is nothing to cut)
}

// How far along the way the farthest try came (a gait that is heard may end before the thing that matters)
static std::size_t FarthestHit(const View& view, const std::vector<Cell>& way, const std::vector<Bot::Answer::Stop>& hits)
{
    std::size_t hit = 0;
    for (const Bot::Answer::Stop& stop : hits)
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
    return hit;
}

// From now on the action needs him to stand in one of the cells first (in the place of an older stop of it, which he has passed)
void Runner::NeedStop(const Action& action, const Bot::Answer& answer, const std::vector<Cell>& cells, const std::string& why)
{
    mNevers.erase(std::remove_if(mNevers.begin(), mNevers.end(), [&action](const Never& never) { return never.mNearer >= 0 && never.mAction == action.Text(); }), mNevers.end());
    Never need = MakeNever(action, answer);
    need.mNearer = static_cast<s32>(mNearer.size());
    mAsk.Log("[core] " + action.Text() + ": " + why + " (" + NeverText(need) + "): " + std::to_string(cells.size()) + " cells to stop in first");
    mNearer.push_back(cells);
    mNevers.push_back(need);
    mHavePlan = false;
}

// The clock begins as he comes: the cells of the way that are on the screen he was hit on, short of that spot
bool Runner::ComeNearer(const Action& action, const View& view, const Bot::Answer& answer)
{
    const std::vector<Cell> way = WayOf(action, view);
    if (way.empty() || !mAlike || mAlikeHits.empty())
    {
        return false;
    }
    const std::size_t hit = FarthestHit(view, way, mAlikeHits);
    const auto onItsScreen = [&](Cell cell) { return ScreenOf(view, cell) == ScreenOf(view, way[hit]); };
    std::vector<Cell> cells;
    for (std::size_t i = 0; i + kCellsOff < hit; i++)
    {
        if (onItsScreen(way[i]))
        {
            cells.push_back(way[i]);
        }
    }
    if (cells.empty())
    {
        cells = CellsWhereHeComesIn(view, *std::find_if(way.begin(), way.end(), onItsScreen), mAlikeHits);
    }
    if (cells.empty() || std::find(cells.begin(), cells.end(), way[0]) != cells.end())
    {
        return false;
    }
    NeedStop(action, answer, cells, "hit the same time after every start, its clock begins as he comes");
    return true;
}

static const s32 kStopsOnAWay = 8;         // search: an action's way is cut this often at most
static const std::size_t kBetweenStops = 2; // search: every other cell is one to stop in
static const std::size_t kPastTheHit = 12;   // search: a shadow this many cells past the farthest try is still looked at
static const std::size_t kLedgesFirst = 2;  // search: the ledges to hang from tried before the plain cells
static const std::size_t kShadowsFirst = 2; // search: the shadows tried before the plain cells

// The shadows on the way as far as a little past the farthest try, the farthest first: of each the cell in its middle. Whether he is seen there the game says
static std::vector<Cell> ShadowsOnTheWay(const View& view, const std::vector<Cell>& way, std::size_t hit)
{
    std::vector<std::pair<std::size_t, Cell>> found; // how far along the way, the cell
    for (const Bot::NavFeature& zone : view.Map().Input().mFeatures)
    {
        std::vector<std::size_t> in;
        for (std::size_t i = 1; zone.mKind == Bot::FeatureKind::eInvisibleZone && i < std::min(way.size(), hit + kPastTheHit); i++)
        {
            const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(way[i])];
            if (node.mX >= zone.mX1 && node.mX <= zone.mX2 && node.mY >= zone.mY1 && node.mY <= zone.mY2)
            {
                in.push_back(i);
            }
        }
        if (!in.empty())
        {
            found.push_back({in[in.size() / 2], way[in[in.size() / 2]]});
        }
    }
    std::sort(found.rbegin(), found.rend());
    std::vector<Cell> cells;
    std::transform(found.begin(), found.end(), std::back_inserter(cells), [](const auto& at) { return at.second; });
    cells.resize(std::min(cells.size(), kShadowsFirst));
    return cells;
}

// No start gets past: the shadows on the way first, then the ledges to hang from, then the cells short of where the farthest try ended, the farthest first
bool Runner::StopOnTheWay(const Action& action, const View& view, const Bot::Answer& answer)
{
    const std::vector<Cell> way = WayOf(action, view);
    if (way.empty() || mHits.empty() || mStopsMade[action.Text()] >= kStopsOnAWay)
    {
        return false;
    }
    const std::size_t hit = FarthestHit(view, way, mHits);
    std::vector<Cell> cells = ShadowsOnTheWay(view, way, hit);
    const std::vector<Cell> ledges = Hang::LedgesOf(view, way, hit + kPastTheHit);
    cells.insert(cells.end(), ledges.begin(), ledges.begin() + static_cast<std::ptrdiff_t>(std::min(ledges.size(), kLedgesFirst)));
    for (std::size_t i = hit; i > kCellsOff; i -= std::min(i, kBetweenStops))
    {
        cells.push_back(way[i - kCellsOff]);
    }
    if (cells.empty())
    {
        return false;
    }
    mStopsMade[action.Text()]++;
    NeedStop(action, answer, cells, "no start gets past");
    return true;
}

static const s32 kAround = 24; // search: the starts about that of the try that got farthest
static const s32 kAroundCoarse = 8; // search: every 8th of them is tried first

// Every start failed, but one of them got farther than the others: a stop short of where it ended, asked about from that start
bool Runner::StopWhereOneGot(const Action& action, const View& view, const Bot::Answer& answer)
{
    const std::vector<Cell> way = WayOf(action, view);
    if (way.empty() || mHits.empty() || !mStoppedFar.insert(action.Text()).second)
    {
        return false;
    }
    const auto farther = [&](const Bot::Answer::Stop& a, const Bot::Answer::Stop& b) { return FarthestHit(view, way, {a}) < FarthestHit(view, way, {b}); };
    const s32 start = std::max_element(mHits.begin(), mHits.end(), farther)->mStart;
    mStopsMade.erase(action.Text());
    if (!StopOnTheWay(action, view, answer))
    {
        return false;
    }
    mStartAbout[Go(Who::Abe(), {PlaceKind::eNearer, static_cast<u32>(mNearer.size() - 1)}).Text()] = start;
    return true;
}

// The starts of an action's first ask, when it is known about when it works
bool Runner::StartsAbout(const Action& action, Bot::Starts& starts) const
{
    const auto about = mStartAbout.find(action.Text());
    if (about == mStartAbout.end())
    {
        return false;
    }
    starts = {std::max(0, about->second - kAround), about->second + kAround, 1, kAroundCoarse};
    return true;
}

// Every start of every width failed, and no stop on the way is safe for a whole round: one that is safe for a while is better than none
bool Runner::StopForAWhile(const Action& action, const View& view, const Bot::Answer& answer)
{
    if (mStopsAreShort)
    {
        return false;
    }
    mStopsAreShort = true;
    mStopsMade.erase(action.Text());
    return StopOnTheWay(action, view, answer);
}

// There is no way to a stop: the action it was for does without, and goes on at the width it had come to
bool Runner::DropStop(const Action& action, s32 stage)
{
    Place place;
    if (!action.Destination(place) || place.mKind != PlaceKind::eNearer)
    {
        return false;
    }
    const auto need = std::find_if(mNevers.begin(), mNevers.end(), [&place](const Never& never) { return never.mNearer == static_cast<s32>(place.mId); });
    if (need == mNevers.end())
    {
        return false;
    }
    mAsk.Log("[core] " + action.Text() + ": no way to stop there: " + need->mAction + " does without");
    mStopsMade[need->mAction] = kStopsOnAWay;
    mResumeStage[need->mAction] = stage;
    mNevers.erase(need);
    mHavePlan = false;
    return true;
}

} // namespace BotCore

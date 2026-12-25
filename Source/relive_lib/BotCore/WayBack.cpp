#include "WayBack.hpp"
#include "View.hpp"
#include "../Bot/NavGraph.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kKept = 8; // search: the worlds kept, each some megabytes

s32 WayBack::PassageOf(const View& view, Cell before, Cell now)
{
    const auto goes = [&view](Cell from, Cell to) {
        const s32 frames = from == to ? 0 : view.WalkFrames(from, to);
        return frames >= 0 && !View::GoesThroughAThing(frames);
    };
    if (before < 0 || now < 0 || goes(now, before))
    {
        return -1;
    }
    // (the last of the way: it is the one he is shut in by. On a floor he can always turn round)
    const std::vector<s32> way = view.WayEdges(before, now);
    const auto last = std::find_if(way.rbegin(), way.rend(), [&](s32 at) {
        const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
        return edge.mKind != Bot::EdgeKind::eWalk && !goes(edge.mTo, edge.mFrom);
    });
    return last == way.rend() ? -1 : *last;
}

void WayBack::Note(const View& view, Cell before, Cell now, const std::function<Bot::Checkpoint()>& world)
{
    const s32 edge = PassageOf(view, before, now);
    if (edge >= 0)
    {
        mPassages.push_back({edge, world()});
        if (mPassages.size() > kKept)
        {
            mPassages.erase(mPassages.begin()); // (the way he came long ago)
        }
    }
}

bool WayBack::GoBack(BaseMap& map, Bot::NavGraph& nav, std::string& what)
{
    if (mPassages.empty())
    {
        return false;
    }
    const s32 at = mPassages.back().mEdge;
    const Bot::NavEdge& edge = nav.Edges()[static_cast<std::size_t>(at)];
    const Bot::NavNode& from = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    what = std::string(Bot::EdgeKindName(edge.mKind)) + " at " + std::to_string(from.mX) + "," + std::to_string(from.mY);
    nav.Shut(at);
    mLoaded = std::move(mPassages.back().mWorld);
    mPassages.pop_back();
    mLoaded.Load(map);
    mTaken++;
    return true;
}

bool WayBack::Loading(BaseMap& map, bool betweenFrames)
{
    return mLoaded.Loading(map, betweenFrames);
}

} // namespace BotCore

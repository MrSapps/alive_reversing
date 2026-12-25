#include "WayBack.hpp"
#include "View.hpp"
#include "../Bot/NavGraph.hpp"

namespace BotCore {

s32 WayBack::PassageOf(const View& view, Cell before, Cell now)
{
    const auto back = [&view, before](Cell cell) {
        const s32 frames = cell == before ? 0 : view.WalkFrames(cell, before);
        return frames >= 0 && !View::GoesThroughAThing(frames);
    };
    if (before < 0 || now < 0 || back(now))
    {
        return -1;
    }
    for (const s32 at : view.WayEdges(before, now))
    {
        const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
        if (!back(edge.mTo))
        {
            return at;
        }
    }
    return -1;
}

void WayBack::Note(const View& view, Cell before, Cell now, const std::function<Bot::Checkpoint()>& world)
{
    const s32 edge = PassageOf(view, before, now);
    if (edge >= 0)
    {
        mPassages.push_back({edge, world()});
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

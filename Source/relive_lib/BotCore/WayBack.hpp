#pragma once

#include "../Bot/Checkpoint.hpp"
#include "Facts.hpp"
#include <functional>
#include <string>
#include <vector>

class BaseMap;

namespace Bot
{
class NavGraph;
}

// The way back out of a place that turned out to be a trap. A line that took him where the map has no way back from (a portal, a drop) is only as good as what he
// can do there. The world from before each such line is kept; when nothing goes on any more he is put back before the last of them, and that passage is shut: a try
// the size of a room, in the real game. May know: the map's ways (View), the world before the line (Checkpoint).
namespace BotCore {

class View;

class WayBack final
{
public:
    // After a line: where he was before it and is now, and the world from before it (asked for only when it is kept)
    void Note(const View& view, Cell before, Cell now, const std::function<Bot::Checkpoint()>& world);
    // Nothing goes on: the world from before the last passage is loaded, and the passage shut in the map. False when there is none
    bool GoBack(BaseMap& map, Bot::NavGraph& nav, std::string& what);
    // That load takes some turns
    bool Loading(BaseMap& map, bool betweenFrames);
    void Clear() { mPassages.clear(); }
    s32 Taken() const { return mTaken; }
    // The last edge of the way from one cell to the other that no way leads back over (-1: none, or he can go back; public for the unit tests)
    static s32 PassageOf(const View& view, Cell before, Cell now);

private:
    struct Passage final
    {
        s32 mEdge = -1;
        Bot::Checkpoint mWorld;
    };
    std::vector<Passage> mPassages;
    Bot::Checkpoint mLoaded;
    s32 mTaken = 0;
};

} // namespace BotCore

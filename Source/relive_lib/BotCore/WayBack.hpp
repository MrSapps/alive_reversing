#pragma once

#include "../Bot/Checkpoint.hpp"
#include "Plan.hpp"
#include <functional>
#include <string>
#include <vector>

class BaseMap;

namespace Bot
{
class NavGraph;
}

// The way back out of a place that turned out to be a trap. A line that took him where the map has no way back from (a portal, a drop), or through a well (it throws him:
// what is where he comes down he can not look at first), is only as good as what he can do there. The world from before each such line is kept; when nothing goes on
// any more he is put back before the last of them. Creatures ended him beyond it: they are owed, the action that took him there needs them changed first (fed, drawn
// off, shot), and he goes again. Nobody did: that passage is shut. A try the size of a room, in the real game.
// May know: the map's ways (View), the world before the line (Checkpoint), what a never is (Plan).
namespace BotCore {

class View;

class WayBack final
{
public:
    // After a line: where he was before it and is now, the action it was of, and the world from before it (asked for only when it is kept)
    void Note(const View& view, Cell before, Cell now, const std::string& action, const std::function<Bot::Checkpoint()>& world);
    // He comes into a path (or is put back in it): the door is a passage too, one with a way back. What ends him beyond it the first action after it owes
    void Begin(Bot::Checkpoint world) { mPassages.push_back({-1, true, "", std::move(world)}); }
    // The same with the world as it is now, and what is owed there
    std::vector<Never> Begin(BaseMap& map, const View& view);
    // Nothing goes on: the world from before the last passage is loaded; who stopped him beyond it is owed, or the passage shut in the map. False when there is none
    bool GoBack(BaseMap& map, Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, std::string& what);
    // The choice of it alone, with nothing loaded (public for the unit tests)
    bool Choose(Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, std::string& what);
    // What is owed on this path: a never each, with the screen each creature is on in the world he was put back to
    std::vector<Never> Owed(const View& view);
    // That load takes some turns
    bool Loading(BaseMap& map, bool betweenFrames);
    void Clear()
    {
        mPassages.clear();
        mOwed.clear();
        mTimesOwed = 0;
    }
    s32 Taken() const { return mTaken; }
    // The last edge of the way from one cell to the other that no way leads back over (-1: none, or he can go back; public for the unit tests). With blind: else the last well or drop of it, and which of the two it is
    static s32 PassageOf(const View& view, Cell before, Cell now, bool* blind = nullptr);

private:
    struct Passage final
    {
        s32 mEdge = -1;
        bool mBlind = false; // it has a way back: never shut, only owed
        std::string mAction;
        Bot::Checkpoint mWorld;
    };
    std::vector<Never> mOwed;
    s32 mTimesOwed = 0; // on this path
    std::vector<Passage> mPassages;
    Bot::Checkpoint mLoaded;
    s32 mTaken = 0;
};

} // namespace BotCore

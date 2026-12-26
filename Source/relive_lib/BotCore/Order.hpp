#pragma once

#include "Facts.hpp"
#include <map>
#include <string>

// What to do first on a path, from a data file (the script's bot_order <file>): goals in the order they are favoured, nothing on how. It is a wish: a goal
// of it that has no plan or fails is parked like any other and the next is taken; one that was reached once is done with; what the file does not name comes after it, the cheapest first.
//   route <paths>        the whole game's paths in turn, each as often as he comes through it; more of these lines go on where the last one ended
//   rupture_farms/18     the path; its goals follow, a line each (rupture_farms/18>rupture_farms/19: only when he is on his way there)
//   dead <id>            a Slig, a mine or an orb is gone
//   throw <id>, drop <id>, defuse <id>  the same by a grenade, by a trap door, by hand (a blinking bomb)
//   take <id>            that Slig is taken over (what it can do before it is let go is the bot's: OwnerWorth.cpp)
//   in <id>              he is through the trap door that lever opens
//   switch <id> <value>  the game's switch has that value
//   flip <id> <value>    the same with nobody thrown at, dropped or taken over for it
//   rescue <id>          that Mudokon is through a portal
//   bring <id> <lever>   that Mudokon waits by the lever
//   leave_with_ring, leave_with_throwable  the way out is taken only with a Mudokon's ring, or something to throw, on him: for the next path
//   carry                he has something to throw on him: for the next path
// What stands after the last rescue is for the way out: it is done when nobody is left to rescue too.
// '#' begins a comment. May know: Facts.
namespace BotCore {

class Order final
{
public:
    static bool Parse(const std::string& text, Order& order, std::string& error);
    // One goal, and the way it is to be reached when the file says it
    struct Wish final
    {
        Fact mGoal;
        How mHow = How::eAny;
        std::string mText; // the line as it stands there
        bool mToLeave = false; // no goal: the way out is taken only with it
    };
    // The goals of <level>/<path>: none when the file does not name it. When nobody is rescued only what stands after the last rescue
    std::vector<Wish> For(const std::string& path, bool rescues) const;
    std::vector<Wish> For(const std::string& path, const std::string& next, bool rescues) const; // and those for his way to that path (<path>><next>)
    // The paths of the whole game, one after the other
    const std::vector<std::string>& TheRoute() const { return mRoute; }

private:
    std::map<std::string, std::vector<Wish>> mPaths;
    std::vector<std::string> mRoute;
};

} // namespace BotCore

#pragma once

#include "Facts.hpp"
#include <map>
#include <string>

// What to do first on a path, from a data file (the script's bot_order <file>): goals in the order they are favoured, nothing on how. It is a wish: a goal
// of it that has no plan or fails is parked like any other and the next is taken; one that was reached once is done with; what the file does not name comes after it, the cheapest first.
//   rupture_farms/18     the path; its goals follow, a line each
//   dead <id>            a Slig, a mine or an orb is gone
//   take <id>            that Slig is taken over (what it can do before it is let go is the bot's: OwnerWorth.cpp)
//   in <id>              he is through the trap door that lever opens
//   switch <id> <value>  the game's switch has that value
//   rescue <id>          that Mudokon is through a portal
// '#' begins a comment. May know: Facts.
namespace BotCore {

class Order final
{
public:
    static bool Parse(const std::string& text, Order& order, std::string& error);
    // The goals of <level>/<path>: none when the file does not name it
    Facts For(const std::string& path) const;

private:
    std::map<std::string, Facts> mPaths;
};

} // namespace BotCore

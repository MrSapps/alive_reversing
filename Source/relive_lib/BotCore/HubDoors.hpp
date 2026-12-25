#pragma once

#include "Order.hpp"
#include <vector>

class BaseMap;

// A door of the level that opens once a set of switches is on (a temple's last door, a Zulag's), and the paths that turn them on, one each: what a path can
// do for such a door is a goal there, before its way out. Read from the level's own doors: nothing here names a path.
// May know: the TLVs of the loaded paths (HubDoors.cpp only).
namespace BotCore {

class View;

class HubDoors final
{
public:
    // The switches the doors want that something of this path turns on, as goals
    static std::vector<Order::Wish> WantedHere(BaseMap& map, const View& view);
};

} // namespace BotCore

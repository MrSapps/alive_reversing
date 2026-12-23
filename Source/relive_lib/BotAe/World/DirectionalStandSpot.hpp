#pragma once

#include "../../Types.hpp"

namespace BotAe {

using Cell = s32; // a node of the map's graph

// A place to do something from: the cell Abe stands on and which way he faces. For every action that uses a thing (a lever, a
// stone, a wheel, a lock, a rock): WorldView::SpotsToUse gives them.
struct DirectionalStandSpot final
{
    Cell mCell = -1;
    bool mFaceLeft = false;
};

} // namespace BotAe

#pragma once

#include "../../../NavGraph.hpp"

namespace Bot {

// AO: a cell where Abe stood still is in an invisible zone, by his idle frame's box (VGetBoundingRect, 22 either side of
// him: 1592..1636 at 1614), which IsInInvisibleZone wants all inside the zone. Narrower than NavGraph's mHidden, which is
// for him on the move. The Stock Yards' path 3, camera 5: the zones of 1462..1512 and 1312..1364 under the Slig's beat
// hide him stood at 1489 and at 1339, and nowhere else between the shadow at the screen's right end and its left edge.
bool AoStillCover(const NavGraph& nav, const NavNode& n);

} // namespace Bot

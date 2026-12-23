#include "Helpers.hpp"
#include "../../../NavGraph.hpp"

namespace Bot {

bool AoStillCover(const NavGraph& nav, const NavNode& n)
{
    const s32 w = n.mHalf ? 11 : 22;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eInvisibleZone && n.mX - w >= f.mX1 && n.mX + w <= f.mX2 && n.mY >= f.mY1 + NavGraph::ZoneTall(nav.Input(), false) && n.mY <= f.mY2 + 4)
        {
            return true;
        }
    }
    return false;
}

} // namespace Bot

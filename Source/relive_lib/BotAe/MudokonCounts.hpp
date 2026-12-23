#pragma once

#include "Types.hpp"

namespace BotAe {

// The Mudokons killed and rescued so far and the ones alive in the world now, in whichever game runs (what a try of the Oracle judges by)
struct MudokonCounts final
{
    s32 mKilled = 0;
    s32 mRescued = 0;
    s32 mLive = 0;
    static MudokonCounts Read();
};

} // namespace BotAe

#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

// AO: the cells and the timings of the web Paramites' ambush on a foot switch's rocks (Bot.cpp's PlateAmbushTask)
struct PlateAmbushRules final
{
    // A runner's speed a frame, the first rock's fall, his roll onto the switch, and the frames ahead looked at
    static constexpr s32 kRunnerStep = 7;
    static constexpr s32 kFall = 16;
    static constexpr s32 kRoll = 4;
    static constexpr s32 kLook = 24;
    struct Cells final
    {
        // The last cell of the webs' screen on the way out
        s32 mEdgeX = 0;
        // The first rock's middle
        s32 mRockX = 0;
        // Where he runs to before the roll into the barrier's tunnel, and the tunnel
        s32 mRunX = 0;
        s32 mTunnelX = 0;
        // The furthest distance from the first rock, of the nearest runner, at which the roll onto the switch is begun
        s32 mRollAt = 0;
    };
    static Cells CellsOf(const NavGraph& nav, const std::vector<Entity>& entities, s32 backNode, s32 pastNode, s32 onNode, s32 dir);
    static bool RollNow(const std::vector<ParamiteAt>& paramites, s32 abeY, const Cells& c, s32 dir);
    static bool Cue(const std::vector<ParamiteAt>& paramites, s32 abeY);
};

} // namespace BotAe

#pragma once

#include "../Run/Route.hpp"
#include "../../Types.hpp"
#include <vector>

class BaseMap;

namespace Bot
{
class NavGraph;
struct NavFeature;
} // namespace Bot

// A path cut into pieces has several ways out into the same next path, and each comes in on another piece of it: only from some of them does that path's map have a way to where
// the route goes on after it. Those are tried first. None is left out: the map only says in which order the game is asked.
// May know: the maps (Maps), and what the route says.
namespace BotCore {

class LeadsOn final
{
public:
    // The exits of the map that lead to that path (level -1: of the same level, or the only one of that number) (the same way out on two floors is two of them)
    static std::vector<s32> ExitsTo(const Bot::NavGraph& map, s32 level, s32 path);
    // Whether he can come by the map from where that way out puts him in the next path to its ways out into the path after it. True too when the map can not say where he comes in
    static bool By(const Bot::NavFeature& out, const Bot::NavGraph& next, s32 level, s32 path);
    // Whether that path's map lets only who rides come from where that way out puts him to its ways out into the path after it, and the path gives no beast (no bell, none that
    // stands there). False too when the map can not say where he comes in, or has no way for who rides either
    static bool OnlyRidden(const Bot::NavFeature& out, const Bot::NavGraph& next, s32 level, s32 path);
    // Those of these exits that lead into such a path (none when no beast can be in the path he is in, or the route does not say where it goes on)
    static std::vector<s32> OnlyRiddenBeyond(BaseMap& map, const Bot::NavGraph& here, const std::vector<s32>& exits, const Route::Stop& stop);
    // These exits of the path he is in, those that lead on first, else in the order they were in
    static std::vector<s32> Sorted(BaseMap& map, const Bot::NavGraph& here, std::vector<s32> exits, const Route::Stop& stop);
    // Where he comes in by it (-1: not known)
    static s32 WhereHeComesIn(const Bot::NavFeature& out, const Bot::NavGraph& next);

private:
    // The same for a way out that is walked through too: every cell of the screen it leads to (where on it the game puts him hangs on how he walks in)
    static std::vector<s32> WhereHeMayComeIn(const Bot::NavFeature& out, const Bot::NavGraph& next);
};

} // namespace BotCore

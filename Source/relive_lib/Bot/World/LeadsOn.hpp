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
    // These exits of the path he is in, those that lead on first, else in the order they were in
    static std::vector<s32> Sorted(BaseMap& map, const Bot::NavGraph& here, std::vector<s32> exits, const Route::Stop& stop);

private:
    // Where he comes in by it (-1: not known)
    static s32 WhereHeComesIn(const Bot::NavFeature& out, const Bot::NavGraph& next);
};

} // namespace BotCore

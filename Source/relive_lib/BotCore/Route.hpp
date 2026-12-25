#pragma once

#include "../Types.hpp"
#include <string>
#include <vector>

// The paths of a game in the order he goes through them: which one he is in decides which of its ways out is wanted. From the profile (core=<level>/<path>[><path>][+<mudokon id>],
// in any order: a part of the game), or from the order file's route line (the whole game, a path as often as he comes through it).
// May know: names of levels and numbers of paths. Nothing of the game.
namespace BotCore {

class Route final
{
public:
    struct Stop final
    {
        bool mPlays = false;    // the path is on the route
        std::string mNextLevel; // empty: the same one
        s32 mNextPath = -1;     // -1: not named, or the last
        u32 mOnlyMud = 0;       // this Mudokon alone and no way out (for measuring one action)
    };
    // The profile's parts, when it has any, else the whole route
    void Set(const std::vector<std::string>& parts, const std::vector<std::string>& whole);
    // He is in this path now: the route goes on to it when it is the next (or a later one), and says where to from there
    Stop In(const std::string& level, s32 path);

private:
    static Stop PartOf(const std::string& entry);
    std::vector<std::string> mParts;
    std::vector<std::string> mWhole;
    std::size_t mAt = 0;
};

} // namespace BotCore

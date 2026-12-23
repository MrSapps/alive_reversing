#pragma once

#include "../../Types.hpp"
#include <algorithm>

namespace BotAe {

// The hurry of Bot::RunFor: the frame it lasts to when asked for at a frame (no longer than a few seconds: a Slog's eating time is what its
// map says), and whether it is on (only in the path it was asked in: with three hundred of it he was still at a run in the next path, off a
// ledge under falling crates)
class Hurry final
{
public:
    static s32 Until(s32 frame, s32 frames)
    {
        return frame + std::min(frames, 200);
    }
    static bool On(s32 frame, s32 until, s32 askedPath, s32 path)
    {
        return frame < until && askedPath == path;
    }
};

} // namespace BotAe

#include "Film.hpp"
#include <algorithm>
#include <cstdio>

namespace BotCore {

void Film::Note(u32 frame, u32 pad, bool inAModal)
{
    // (it begins with a frame: "replay" asks for the frame of its first line)
    if (!inAModal || !mTurns.empty())
    {
        mTurns.push_back({frame, inAModal ? pad | kInAModal : pad & ~kInAModal});
    }
}

void Film::CutTo(u32 frame)
{
    // (a world is saved in a turn of a frame, after the movie before it: the movie's turns bear that frame's number too, and stay)
    mTurns.erase(std::find_if(mTurns.begin(), mTurns.end(), [frame](const TurnOf& turn) { return turn.mFrame >= frame && (turn.mPad & kInAModal) == 0; }), mTurns.end());
}

std::string Film::Text() const
{
    std::string text = "start " + std::to_string(mTurns.empty() ? 0 : mTurns.front().mFrame) + "\n";
    for (const TurnOf& turn : mTurns)
    {
        char hex[16] = {}; // packing: eight hex digits and the line's end
        snprintf(hex, sizeof(hex), "%x\n", turn.mPad);
        text += hex;
    }
    return text;
}

} // namespace BotCore

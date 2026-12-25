#pragma once
#include "../TaskBase.hpp"

namespace Bot {

// A flying Slig that goes round and round its track: where it was each frame, and from that where it will be.
// (It turns corners and waits at ends, so where it is going now says little about where it is half a second on;
// but left alone it does the same round again, to the pixel.)
class FlierWatch final
{
public:

private:
    struct Seen final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    std::vector<Seen> mSeen;
    s32 mFrame = -1;
};


} // namespace Bot

#pragma once

#include "Things.hpp"
#include <algorithm>
#include <vector>

// The Sligs of the path that have no trousers, and the buttons only such a one can press (Exoddus).
namespace BotCore {

struct NakedHere final
{
    struct One final
    {
        u32 mId = 0;
        s32 mX = 0; // now, else where the path has it
        s32 mY = 0;
        s32 mScreen = -1;
        std::vector<u32> mOrbs; // those of its screen: no chant of his takes it before they are gone
    };
    std::vector<One> mAll;
    s32 ScreenOf(u32 id) const
    {
        const auto it = std::find_if(mAll.begin(), mAll.end(), [id](const One& one) { return one.mId == id; });
        return it == mAll.end() ? -1 : it->mScreen;
    }
    std::vector<Lever> mButtons; // (as levers, but not among them: nobody else turns one)
};

} // namespace BotCore

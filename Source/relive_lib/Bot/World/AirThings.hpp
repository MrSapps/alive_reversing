#pragma once

#include "../Planner/Facts.hpp"
#include "../../data_conversion/guid.hpp"
#include <algorithm>
#include <vector>

// What the WorldView holds of brew machines, of flying Sligs and of what can be blown up from the air (WorldView::Air).
namespace BotCore {

// A machine that gives a brew: he stands in its rectangle and holds up
struct Brewer final
{
    u32 mId = 0;
    std::vector<Cell> mStands;
    s32 mLeft = 0;
};

// A flying Slig of the path
struct Flier final
{
    u32 mId = 0;
    Guid mGuid; // its TLV's own id, or its spawner's
    bool mHalf = false;
    bool mSpawned = false; // out of a spawner: when it is dead the switch makes another
    s32 mMadeBy = 0;       // the switch that lets it out (0: it is about, or the switch is on)
    s32 mX = 0;            // where it is now, else where it begins
    s32 mY = 0;
    s32 mCamera = -1;
    std::vector<s32> mRound = {}; // the other screens it comes by on its patrol, but those with an orb: it is waited for there
    bool mAfterHim = false; // it has seen him, and bombs him
    std::vector<u32> mOrbs = {}; // the orbs of the screen it is on that are still there: each ends every chant of his on it (SecurityOrb::VUpdate), wherever he stands
};

// What a blast does away with, wherever it is
struct AirTarget final
{
    u32 mId = 0;
    Guid mGuid;
    s32 mX = 0; // where it stands now, else its place in the path's data: the floor under it
    s32 mY = 0;
    bool mHalf = false;
    bool mLies = false; // a mine or a bomb: a flying Slig that comes on to it sets it off
    bool mSlig = false;
};

struct AirThings final
{
    std::vector<Brewer> mBrewers;
    std::vector<Flier> mFliers;
    std::vector<AirTarget> mTargets; // (empty where nothing flies and nothing gives a brew)

    s32 ScreenOf(u32 flier) const // -1: it is no flying Slig
    {
        const auto is = std::find_if(mFliers.begin(), mFliers.end(), [flier](const Flier& f) { return f.mId == flier; });
        return is == mFliers.end() ? -1 : is->mCamera;
    }
    std::vector<s32> RoundOf(u32 flier) const
    {
        const auto is = std::find_if(mFliers.begin(), mFliers.end(), [flier](const Flier& f) { return f.mId == flier; });
        return is == mFliers.end() ? std::vector<s32>() : is->mRound;
    }
    std::vector<Cell> StandsAt(u32 brewer) const // (empty: it is no brew machine)
    {
        const auto is = std::find_if(mBrewers.begin(), mBrewers.end(), [brewer](const Brewer& b) { return b.mId == brewer; });
        return is == mBrewers.end() ? std::vector<Cell>() : is->mStands;
    }
};

} // namespace BotCore

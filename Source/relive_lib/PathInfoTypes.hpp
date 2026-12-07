#pragma once

#include "Types.hpp"
#include <string>
#include <map>
#include <array>
#include <vector>

// Which throwable Abe finds on a path ("throwable" in path.json). A game has the ones it has: AO has no bone
enum class PathThrowable : u8
{
    eNone,
    eRock,
    eMeat,
    eBone,
    eGrenade,
};

// What a level's music and sounds are: the rows of the original games' per level tables ("sound_environment" in level_info.json). The music controllers copy it
// when they see the level change.
struct SoundEnvironment final
{
    // How long the first, second and third ambient sequence runs (count < 0: the rest of the time) and which ambient sequences it picks between
    struct Ambient final
    {
        s32 mCount = -1;
        s32 mMin = -1;
        s32 mMax = -1;
    };
    Ambient mAmbient[3];
    s32 mAmbientRepeat = 1;
    // AE: the beat period when no music type picks one
    s32 mBeat = 16;

    // What a music type plays on this level: the sequence (-1: none), its beat period or the beats to wait (AO: sync), and whether the ambient music goes on
    struct MusicRecord final
    {
        s32 mSeq = -1;
        s32 mBeat = 16;
        bool mAmbient = false;
    };
    std::map<std::string, MusicRecord> mRecords;

    // AO: a music type that plays something else on this level than the code's default: the sequence and the beats to wait
    struct Override final
    {
        s32 mSeq = -1;
        s32 mSync = 1;
    };
    std::map<std::string, Override> mOverrides;

    // Which of the original games' level wide sound rules this level has (the sounds the objects choose by the level they are in)
    bool mIndustrialMachines = false; // levers, trap doors (and AO's pull rings) clank
    bool mIndustrialSteps = false;    // the footsteps, knockbacks and hits on the ground are the metal ones (and AE's foot switch and pull ring clank)
    bool mDoorAlarm = false;          // doors sound the alarm's way (AO Rupture Farms)
    bool mLaughVariant = false;       // AO: Abe's laugh is the other one

    MusicRecord Record(const std::string& name) const
    {
        auto it = mRecords.find(name);
        return it != mRecords.end() ? it->second : MusicRecord{};
    }
    const Override* FindOverride(const std::string& name) const
    {
        auto it = mOverrides.find(name);
        return it != mOverrides.end() ? &it->second : nullptr;
    }
};

// What a level says of itself ("level_info.json"); every path of the level carries a copy
struct LevelInfo final
{
    s16 mReverb = 0;
    s16 mBackgroundMusic = -1;
    // The Mudokons of the level: all of them, how many saved make the good ending and how many killed the bad one, and (AE) how many are in the level
    s32 mMudsTotal = 0;
    s32 mMudsGoodEnding = 0;
    s32 mMudsBadEnding = 0;
    s32 mMudsInLevel = 0;
    SoundEnvironment mSound;
    // Rules of the whole level ("world_rules" in level_info.json)
    bool mPurpleLight = true; // a screen change out of it shows the purple light effect (the Board Room has none)
    bool mAlarmFlash = true;  // the alarm flashes the screen red (the Stock Yards' does not)
    bool mKeepSoundChannels = false; // going into it from another level the sound channels (the music) go on: the screen change does not silence them (AO's escapes and return)
    // What colour objects of a class get in this level ("tints": {class: [r, g, b]}) and which palette they load ("palettes": {class: "<name>.pal"}): see LevelColours.hpp
    std::map<std::string, std::array<u8, 3>> mTints;
    std::map<std::string, std::string> mPalettes;
};

// "rock", "meat", "bone", "grenade" or "none" (anything else is logged as being from `where` and is none)
// The names path.json has, in the order a drop-down lists them ("none" first), and one's name
std::vector<std::string> PathThrowableNames();
const char* PathThrowableName(PathThrowable throwable);
// False for a name that is none of them
bool PathThrowableByName(const std::string& name, PathThrowable& out);

PathThrowable PathThrowableFromString(const std::string& name, const char* where);

#pragma once

#include "../../relive_lib/Types.hpp"
#include <string>

class IReflector;

// What a level says of itself: the values of its level_info.json (the file beside the level's path folders). A level's values are shared by every path of it, are their own document (LevelDocument)
// and are shown in the property panel when the level is selected in the mod tree. A new level field is: a member here, its reading and writing in LevelProperties.cpp (FromJson, WriteTo)
// and one line in VisitLevelProperties.
struct LevelProperties final
{
    // False: there is no level_info.json (a path that is not in a level's folder); the values below mean nothing
    bool mKnown = false;
    // The echo of the level (the reverb the game uses in it), 0 if the file has none
    s32 mReverb = 0;
    // The level's background music id, -1 for none
    s32 mBackgroundMusic = -1;
    // "mudokons": how many in all, how many saved make the good ending, how many killed the bad one, and how many are in the level itself
    s32 mMudsTotal = 0;
    s32 mMudsGoodEnding = 0;
    s32 mMudsBadEnding = 0;
    s32 mMudsInLevel = 0;

    bool operator==(const LevelProperties& rhs) const
    {
        return mKnown == rhs.mKnown && mReverb == rhs.mReverb && mBackgroundMusic == rhs.mBackgroundMusic && mMudsTotal == rhs.mMudsTotal && mMudsGoodEnding == rhs.mMudsGoodEnding && mMudsBadEnding == rhs.mMudsBadEnding && mMudsInLevel == rhs.mMudsInLevel;
    }
    bool operator!=(const LevelProperties& rhs) const
    {
        return !(*this == rhs);
    }

    // The values of a level_info.json text (mKnown is true if it is a json object)
    static LevelProperties FromJsonText(const std::string& text);
    // The values of the file (mKnown false if it cannot be read)
    static LevelProperties FromFile(const std::string& fileName);
    // `existingText` (the file as it is now, may be empty) with these values written into it, every key of it that is not one of these kept as it is. A key the file does not have is written only
    // if its value is not the default (so a file that never had a reverb does not get one for nothing).
    std::string ToJsonText(const std::string& existingText) const;
};

// Older name: the values were facts shown with a path's properties before a level was a document of its own
using LevelFacts = LevelProperties;

// What the property panel shows for a level. `readOnlyReason` empty: the rows are editable; else they are facts and the reason is the tooltip of each. One line a field.
void VisitLevelProperties(const std::string& levelName, LevelProperties& properties, const std::string& readOnlyReason, IReflector& r);

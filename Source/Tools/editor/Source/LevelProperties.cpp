#include "LevelProperties.hpp"
#include "../../relive_lib/LevelColours.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>

ColourTables ColourTables::FromJson(const nlohmann::json& object)
{
    LevelInfo info;
    LevelColours::Read(object, info);
    ColourTables out;
    out.mTints = info.mTints;
    out.mPalettes = info.mPalettes;
    return out;
}

void ColourTables::WriteTo(nlohmann::json& object) const
{
    if (!mTints.empty() || object.contains("tints"))
    {
        nlohmann::json tints = nlohmann::json::object();
        for (const auto& [name, rgb] : mTints)
        {
            tints[name] = {rgb[0], rgb[1], rgb[2]};
        }
        object["tints"] = tints;
    }
    if (!mPalettes.empty() || object.contains("palettes"))
    {
        nlohmann::json palettes = nlohmann::json::object();
        for (const auto& [name, file] : mPalettes)
        {
            palettes[name] = file;
        }
        object["palettes"] = palettes;
    }
}

LevelInfo ColourTables::ToInfo() const
{
    LevelInfo info;
    info.mTints = mTints;
    info.mPalettes = mPalettes;
    return info;
}

LevelProperties LevelProperties::FromJsonText(const std::string& text)
{
    LevelProperties out;
    const nlohmann::json info = nlohmann::json::parse(text, nullptr, false);
    if (!info.is_object())
    {
        return out;
    }
    out.mKnown = true;
    out.mReverb = info.value("reverb", 0);
    out.mBackgroundMusic = info.value("background_music", -1);
    if (info.contains("mudokons") && info["mudokons"].is_object())
    {
        const nlohmann::json& muds = info["mudokons"];
        out.mMudsTotal = muds.value("total", 0);
        out.mMudsGoodEnding = muds.value("good_ending", 0);
        out.mMudsBadEnding = muds.value("bad_ending", 0);
        out.mMudsInLevel = muds.value("in_level", 0);
    }
    out.mColours = ColourTables::FromJson(info);
    return out;
}

LevelProperties LevelProperties::FromFile(const std::string& fileName)
{
    std::ifstream f(fileName, std::ios::binary);
    if (!f)
    {
        return LevelProperties();
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return FromJsonText(ss.str());
}

// Sets a key if the object has it or the value is not the default
template <typename T>
static void SetKey(nlohmann::json& object, const char* key, T value, T defaultValue)
{
    if (object.contains(key) || value != defaultValue)
    {
        object[key] = value;
    }
}

std::string LevelProperties::ToJsonText(const std::string& existingText) const
{
    nlohmann::json info = nlohmann::json::parse(existingText, nullptr, false);
    if (!info.is_object())
    {
        info = nlohmann::json::object();
    }
    SetKey<s32>(info, "reverb", mReverb, 0);
    SetKey<s32>(info, "background_music", mBackgroundMusic, -1);
    if (!info.contains("mudokons") || !info["mudokons"].is_object())
    {
        info["mudokons"] = nlohmann::json::object();
    }
    nlohmann::json& muds = info["mudokons"];
    SetKey<s32>(muds, "total", mMudsTotal, 0);
    SetKey<s32>(muds, "good_ending", mMudsGoodEnding, 0);
    SetKey<s32>(muds, "bad_ending", mMudsBadEnding, 0);
    SetKey<s32>(muds, "in_level", mMudsInLevel, 0);
    mColours.WriteTo(info);
    return info.dump(4);
}

// One row: editable, or a fact with the reason it is not editable as its tooltip
static void LevelRow(IReflector& r, const char* name, s32& value, const std::string& readOnlyReason, const char* tooltip, const char* noneText = nullptr)
{
    if (readOnlyReason.empty())
    {
        r.Visit(name, value);
        r.Describe(name, tooltip);
    }
    else
    {
        r.VisitReadOnly(name, noneText && value < 0 ? std::string(noneText) : std::to_string(value));
        r.Describe(name, (std::string(tooltip) + "\n\nRead only: " + readOnlyReason).c_str());
    }
}

void VisitLevelProperties(const std::string& levelName, LevelProperties& p, const std::string& readOnlyReason, IReflector& r)
{
    r.VisitReadOnly("Level", levelName);
    LevelRow(r, "Reverb", p.mReverb, readOnlyReason, "The echo the game uses in this level (level_info.json: reverb). Every path of the level has it; a path that has a reverb of its own (the ender paths) uses that instead");
    LevelRow(r, "Background music", p.mBackgroundMusic, readOnlyReason, "The level's background music id (level_info.json: background_music), -1 for none", "none");
    LevelRow(r, "Mudokons in all", p.mMudsTotal, readOnlyReason, "How many Mudokons there are in the game's tally for this level (mudokons.total)");
    LevelRow(r, "Good ending at", p.mMudsGoodEnding, readOnlyReason, "How many Mudokons must be saved for the good ending (mudokons.good_ending)");
    LevelRow(r, "Bad ending at", p.mMudsBadEnding, readOnlyReason, "How many Mudokons killed make the bad ending (mudokons.bad_ending)");
    LevelRow(r, "Mudokons in this level", p.mMudsInLevel, readOnlyReason, "How many of the Mudokons are in this level itself (mudokons.in_level)");
}

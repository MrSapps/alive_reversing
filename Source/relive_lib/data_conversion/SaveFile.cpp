#include "stdafx.h"
#include "SaveFile.hpp"
#include "../LevelRegistry.hpp"
#include "../ResourceManager.hpp"
#include "../logger.hpp"
#include <nlohmann/json.hpp>
#include <exception>

const char_type* SaveFile::Message(Problem problem)
{
    switch (problem)
    {
        case Problem::eDamaged:
            return "This save is damaged";
        case Problem::eOtherVersion:
            return "This save is of another version";
        case Problem::eOtherGame:
            return "This is not a save of this game";
        case Problem::eNoSuchPlace:
            return "The mod of this save is missing";
        case Problem::eNone:
            break;
    }
    return "";
}

std::string SaveFile::ShownName(const std::string& name)
{
    // What the menus let him type fits as it is
    constexpr std::size_t kMaxShown = 20;
    return name.size() > kMaxShown ? name.substr(0, kMaxShown - 3) + "..." : name;
}

void SaveFile::AddHeader(nlohmann::json& j, const char_type* format)
{
    j["format"] = format;
    j["version"] = kVersion;
}

SaveFile::Problem SaveFile::Read(const std::string& text, const char_type* format, Unversioned unversioned, const std::function<void(const nlohmann::json&)>& read)
{
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object())
    {
        LOG_ERROR("Save file: it is no json object (%u bytes)", static_cast<u32>(text.size()));
        return Problem::eDamaged;
    }

    try
    {
        // (those from before there was a version have no format either, but for the tools' worlds)
        const bool hasFormat = j.contains("format");
        if (hasFormat && j.at("format").get<std::string>() != format)
        {
            LOG_ERROR("Save file: it is a \"%s\", not a \"%s\"", j.at("format").get<std::string>().c_str(), format);
            return Problem::eOtherGame;
        }

        if (!j.contains("version"))
        {
            if (unversioned == Unversioned::eRefuse)
            {
                LOG_ERROR("Save file: it is from before saves had a version");
                return Problem::eOtherVersion;
            }
            LOG_WARNING("Save file: it has no version, read as if it was of this one");
        }
        else if (!hasFormat || j.at("version").get<s32>() != kVersion)
        {
            LOG_ERROR("Save file: it is of version %d, this game's are of version %d", j.at("version").get<s32>(), kVersion);
            return Problem::eOtherVersion;
        }

        read(j);
    }
    catch (const std::exception& e)
    {
        LOG_ERROR("Save file: it is damaged: %s", e.what());
        return Problem::eDamaged;
    }
    return Problem::eNone;
}

SaveFile::Problem SaveFile::CheckPlace(Problem soFar, ResourceManager& resMan, EReliveLevelIds level, s32 path, s32 camera)
{
    if (soFar == Problem::eNone && !resMan.HasCamera(level, path, camera))
    {
        LOG_ERROR("Save file: there is no camera %d in path %d of level \"%s\"", camera, path, LevelRegistry::Name(level).c_str());
        return Problem::eNoSuchPlace;
    }
    return soFar;
}

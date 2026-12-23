#pragma once

#include "file_system.hpp"
#include <string>

// What the original games hard-coded about their story, as data: "game_config.json" in the data directory (see DATA_DRIVEN.md section 13).
// Conversion only: the engine reads the file (ResourceManager::GlobalSwitchNames), and takes this text for converted data from before the file.
namespace GameConfig
{
// The file's text for an original game: the names of its global switches, in the order their slots have
std::string OriginalText(bool isAo);

// Writes <dataDir>/game_config.json
void Write(FileSystem& fs, const FileSystem::Path& dataDir, bool isAo);
}

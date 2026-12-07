#pragma once

#include "file_system.hpp"
#include "../FmvInfo.hpp"
#include <string>

// What the original games hard-coded about their movies, as data: written to "fmvs.json" in the data directory, which is all the engine reads
// (ResourceManager::LookUpFmv). Conversion only.
namespace FmvList
{
// The name a TLV gets for a movie of an original level's list. Almost always the movie's own name. A name that two levels' lists give different
// behaviour (AO's R1P18P1.DDV and R1P1P18.DDV stop the music in the two Rupture Farms levels that share a list, not in the first) is an entry of
// its own for the behaviour that is not the plain one ("R1P18P1~STOP.DDV", whose "file" is the movie).
std::string NameInTlv(bool isAo, const relive::FmvInfoEntry& rec);

// Writes <dataDir>/fmvs.json with every movie of the game's lists
void Write(FileSystem& fs, const FileSystem::Path& dataDir, bool isAo);
}

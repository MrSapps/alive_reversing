#pragma once

#include <nlohmann/json_fwd.hpp>

// Light header for (de)serializing a whole AE save - the per object serializers in
// AESaveSerialization.hpp are only needed by AESaveSerialization.cpp and a couple of converters.

struct Quicksave;

void to_json(nlohmann::json& j, const Quicksave& p);
void from_json(const nlohmann::json& j, Quicksave& p);

// A save from before there was a version, with the fields it lacks at what their absence meant. For what is still read without one (see
// SaveFile::Unversioned): the demos of data that was converted before, and the scripts' worlds
nlohmann::json WithTheFieldsOfVersion1(nlohmann::json j);

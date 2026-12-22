#pragma once

#include <nlohmann/json_fwd.hpp>

// Light header for (de)serializing a whole AO quicksave as json (the counterpart of data_conversion/AEQuicksaveJson.hpp).
// The world info and the switches are plain fields. The per object states, the TLV flags and Abe's checkpoint state are
// the raw bytes the game keeps them in (as hex): they are all trivially copyable structs, so a file written by one build
// is exact for the same build, which is what a test or a harness save needs. It is not a format to keep between versions.

namespace AO {

struct Quicksave;

void to_json(nlohmann::json& j, const Quicksave& p);
void from_json(const nlohmann::json& j, Quicksave& p);

} // namespace AO

#pragma once

#include "Plan.hpp"

// Why a goal has no plan, in one sentence: from each goal fact that is not true, walked back through the actions that make it, to the needs
// nothing makes. For the log when the search finds nothing (Runner's eStuck); it decides nothing.
// May know: WorldView, PossibleActions, Facts. About 80 lines (Explain.cpp).
namespace BotCore {

std::string Explain(const WorldView& view, const PossibleActions& offers, const Facts& goal, const std::vector<Never>& nevers);

// Only the walk back from the goal: which fact needs which, and the first no action makes (what a parked goal is missing)
std::string ExplainNeeds(const WorldView& view, const PossibleActions& offers, const Facts& goal, const std::vector<Never>& nevers);

} // namespace BotCore

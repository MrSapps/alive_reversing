#pragma once

#include "../World/WorldView.hpp"
#include <map>
#include <string>

// The rounds he goes: how often a line of the same plan was played from the same cell for the same goal while nothing that lasts has changed. What lasts is what only his own
// deeds change: a switch, who is dead or rescued, whom he holds, how many he has to throw, who follows him. Where anybody else stands, who is calm or hunts, an open portal
// and the frame are not in it: with those no round is ever the same.
// Kept by the Owner for a path, so that it outlives the Runner of one goal; put back to an earlier world he begins to count anew.
// May know: the WorldView's facts, a plan's text. About 60 lines (Rounds.cpp).
namespace BotCore {

class Rounds final
{
public:
    // The round he would begin now
    static u64 KeyOf(const WorldView& view, const Facts& goal, const std::string& plan);
    // A line of that plan is played from there: how many times it is now
    s32 Played(u64 round) { return ++mPlayed[round]; }
    s32 TimesPlayed(u64 round) const { return mPlayed.count(round) != 0 ? mPlayed.at(round) : 0; }
    // (public for the unit tests)
    static bool Lasts(const Fact& fact);

private:
    std::map<u64, s32> mPlayed;
};

} // namespace BotCore

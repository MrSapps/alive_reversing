#pragma once

#include "../../../Types.hpp"

namespace Bot {

// What the Sligs awake on a Mudokon's floor mean to a word or a slap at it
enum class SligWatch : u8
{
    eNothingToWaitFor,    // quiet enough, or he is not near yet: the walk there is the walk's own business
    eNeverLeavesTheScreen, // one whose beat never takes it off the screen: there is no quiet to wait for
    eWaitForItsBack        // wait, in a shadow if one is near, until it has its back to them
};

// Which Sligs count: those on Abe's screen, or only those that are on the Mudokon's own screen too
enum class SligScreen : u8
{
    eAbes,
    eTheMudokons
};

// The frames of quiet each user asks for before it speaks or slaps (the frames before a Slig turns round to where the Mudokon is).
// They are each tuned to its own line of speech and its answer; none is derived from another.
struct QuietNeeded final
{
    static constexpr s32 kForASlap = 25;                 // Kill: a slap, and what the Mudokon says to it
    static constexpr s32 kForAHelloAndWhatFollows = 130; // Recruit: all of it, before the first word
    static constexpr s32 kForALineAndItsAnswer = 45;     // Recruit: after the hello
    static constexpr s32 kForTheFollowMeListening = 40;  // Recruit: the follow me to one that listens
    static constexpr s32 kForTheHelloNotListening = 60;  // Recruit: the hello to one that does not yet
    static constexpr s32 kForAWordFromALedgeListening = 53; // Recruit, AE: a word from a ledge over its floor, to one that listens
    static constexpr s32 kForAWordFromALedge = 95;          // Recruit, AE: the same to one that does not
};

} // namespace Bot

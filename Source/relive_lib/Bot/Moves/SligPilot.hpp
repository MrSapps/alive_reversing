#pragma once

#include "Line.hpp"
#include "SligBody.hpp"
#include "../World/NavGraph.hpp"
#include <functional>
#include <memory>

// Steers a Slig Abe has taken over, the way Bot::Pilot steers Abe: by watching it. Its pad is Abe's pad (HandlePlayerControlled,
// AliveLibAO/Slig.cpp:1789): a direction walks it, with the run key it runs, the opposite direction turns it, the throw key shoots,
// the action key pulls a lever. The state it reads is the body's (SligBody::Read: the Slig's own motion in mMotion), and it names what the Slig does
// by that motion enum (SligBody::DoingOf), never by a number. Nothing is reckoned from how far a Slig goes: it is steered by what it does
// now (a step is one cell, a walk goes on until the key is let go and the Slig stops at the next frame it may), and a miss is mended by a step.
// May know: SligBody, Bot::AbeState (the body), Bot::BodyStep (the Ask's hook for another body's pilot).
namespace BotCore {

class SligPilot final
{
public:
    // End standing on the cell of x, walking or running on, with single steps for the last cells
    static std::shared_ptr<Bot::BodyStep> MoveTo(s32 x, bool run);
    // A run let go of a few cells before x (counted by the cells of its floor, given by their x), over where it slides to a stand: no step mends it
    static std::shared_ptr<Bot::BodyStep> RunIn(s32 x, const std::vector<s32>& cells);
    // End standing, facing left or right (a direction pressed while it faces the other way turns it)
    static std::shared_ptr<Bot::BodyStep> Face(bool left);
    // Press the keys until the Slig starts something, then let it play out and stand: the shot, the lever's pull. It fails when the game
    // answers with a word instead (SpeakWhat: no lever here) or nothing starts.
    static std::shared_ptr<Bot::BodyStep> Press(u32 bits);

    // One edge of the map that is no walk: off the end of a floor, or a lift's ride to the stop at toY
    static std::shared_ptr<Bot::BodyStep> OffOrLift(const Bot::NavEdge& edge, s32 toY);

    // On to a plate at x that teleports it to toX, toY, and there until it stands (Exoddus/SligPlates.cpp)
    static std::shared_ptr<Bot::BodyStep> ByAPlate(s32 x, s32 toX, s32 toY);
    // Bursts of fire until the fact is so, then until it stands: the key is let go before the gun kicks it back (the same file)
    static std::shared_ptr<Bot::BodyStep> ShotsUntil(const std::function<bool()>& fact, s32 maxFrames);

    // What the Slig does at the step's x (the cell of a MoveTo is given by the map's x): null for a step a Slig has no pilot for
    static std::shared_ptr<Bot::BodyStep> DriveOf(const Step& step, s32 x);
};

} // namespace BotCore

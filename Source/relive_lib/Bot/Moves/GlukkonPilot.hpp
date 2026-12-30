#pragma once

#include <optional>
#include "Line.hpp"
#include <memory>

// Steers a Glukkon he holds, as SligPilot steers a Slig: by watching it. A direction turns it and walks it, half a stride (a cell) at the least; the hop key has it
// jump from a stand the way it faces; a word is a key pressed anew while it stands (Glukkon::HandleInput). It neither climbs, crouches, runs nor pulls anything.
// Nothing is reckoned from how far it goes: a miss is mended by another step.
// May know: Bot::AbeState (the body, read by SligBody::Read), Bot::BodyStep.
namespace BotCore {

// What a Glukkon can say, each the key the game has for it
enum class GlukkonWord : u8
{
    eHey,      // the nearest Slig it faces listens; so does a voice lock
    eComeHere, // that Slig follows it, and stops by itself before a lever and on a lift
    eStayHere,
    eDoIt,     // that Slig pulls the lever beside it or sends the lift it is on; a voice lock that has asked opens
    eKillEm,   // that Slig fires the way it faces
    eAllOYa,   // every Slig about listens
    eHelp,     // sets the switch a spawner makes a Slig by
    eLaugh,
};

class GlukkonPilot final
{
public:
    // End standing on the cell of x
    static std::shared_ptr<Bot::BodyStep> WalkTo(s32 x);
    static std::shared_ptr<Bot::BodyStep> Face(bool left);
    // One jump that way from where it stands, until it stands again
    static std::shared_ptr<Bot::BodyStep> Jump(bool left);
    // Off the end of its floor, or into a hole in it, until it stands again
    static std::shared_ptr<Bot::BodyStep> Off(bool left);
    // One key, until what it starts has played out
    static std::shared_ptr<Bot::BodyStep> Press(u32 bits);

    static bool Lost(const Bot::AbeState& body);
    static bool Stands(const Bot::AbeState& body);
    static Step Say(GlukkonWord word); // (the words: GlukkonWords.cpp)
    // Not said when the fact is true by then
    static Step SayUnless(GlukkonWord word, const Fact& fact);
    // The same word over and over until the fact is true
    static Step SayUntil(GlukkonWord word, const Fact& fact, s32 maxFrames, const std::optional<Fact>& needless = std::nullopt); // (needless: not while that is so. A word takes it ten turns, and it goes nowhere before it has said it)
    // A line of a Glukkon's as the Ask's steps: walks to a cell, jumps (Step::Kind::eRunJump: from that cell), drops (an edge of the map), words and waits.
    // Empty when it holds a step no Glukkon can do
    static std::vector<Bot::LineStep> Steps(const Line& line, const Bot::NavGraph& map, const LiveFact& live);
};

} // namespace BotCore

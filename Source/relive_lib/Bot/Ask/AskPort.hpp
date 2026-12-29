#pragma once

#include "AskTypes.hpp"
#include "../Moves/Line.hpp"
#include <string>

// What the core uses of the game's look-ahead (Bot/Ask): a question and its answer. The Bot implements it with its AskDesk; a unit test
// implements it with a table. One place the core meets the old bot's machinery. About 30 lines.
namespace BotCore {

class WorldView;
class AskPort
{
public:
    virtual ~AskPort() = default;
    // Put the question: the number to ask for the answer with
    virtual u32 Put(const Bot::Ask& ask) = 0;
    // The answer, null while the game works on it
    virtual const Bot::Answer* Get(u32 ticket) = 0;
    // Whether the game can be asked now (Checkpoint::CanSave). When not: he stands and the Runner asks again next turn. Nothing is
    // ever played that was not tried
    virtual bool CanAsk() const = 0;
    // The live game as an Until step reads it: one fact, checked each turn of a try
    virtual std::function<bool()> Live(const Fact& fact) = 0;
    // The cell Abe stands in now, read from the game (-1: none)
    virtual std::function<s32()> AbeCell() = 0;
    // Who breaks a fact when it is broken, by the game's own rule (null: it has none for this one)
    virtual std::function<const BaseAliveGameObject*()> WhoBreaks(const Fact& /*fact*/) { return nullptr; }
    // What a never holds under now (the stopper's state key: Oracle::KeyOfStopper); 0: the game has no object of it, kGoneForGood: its TLV says it is gone and never
    // will be again
    static constexpr u64 kGoneForGood = 1; // packing: no key of an object is that small
    virtual u64 StopperKey(ReliveTypes type, const Guid& id, const Guid& tlv) = 0;
    // Frames of the chosen try played for real that came out differently than tried (Oracle's prediction diffs): must stay 0
    virtual s32 PredictionDiffs() const = 0;
    // Where the time of the asks went (restores, frames), for the report
    virtual std::string Costs() const = 0;
    // How many Mudokons the game has counted as rescued (the game's own count): a Mudokon gone from its TLV is rescued only if this went up, a killed one is gone too
    virtual s32 RescuedCount() = 0;
    // The cell of the Slig he holds, on its feet (-1: none): what an In fact of the held Slig reads each turn. Abe's own where there is no other.
    virtual std::function<s32()> HeldCell()
    {
        return AbeCell();
    }
    // The picture of the game as it is now, in the middle of a try too (null: a port with no game)
    virtual std::unique_ptr<WorldView> Look();
    // Nothing is played of what is asked here: one line that passes is only to say that there is a way on (WayOn)
    virtual bool OnlyLooks() const { return false; }
    // The game's own state of what an ask is about, for the log (bird portals: their state and whether their doves exist)
    virtual void Probe(Bot::GameNote& note) = 0;
    // A switch of the path as it is now (the value its levers set), read from the game
    virtual s32 SwitchValue(s32 switchId) = 0;
    // The frame the game is in
    virtual u32 Frame() const { return 0; }
    // A line for the log
    virtual void Log(const std::string& text) = 0;
};

} // namespace BotCore

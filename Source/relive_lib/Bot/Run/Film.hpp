#pragma once

#include "../../Types.hpp"
#include <string>
#include <vector>

// The pads of the game as it was kept: one for each turn the game took in a world that was not taken back, in the form the script's "replay" takes. The tries are
// not in it (their worlds are put back before he goes on), and a way back (WayBack) cuts it at the frame of the world he is put back to. So what is left plays the
// same game from the turn after "bot" with no bot, no save and no load, and that game never goes back.
// May know: nothing of the game.
namespace BotCore {

class Film final
{
public:
    static constexpr u32 kInAModal = 0x80000000u; // packing: the bit "replay" reads as: the pad of a turn of a movie, not of a frame

    void Clear() { mTurns.clear(); }
    // The pad the game reads in this turn, and the frame it is the turn of (a movie's turns: the frame that comes after it)
    void Note(u32 frame, u32 pad, bool inAModal);
    // He is put back to the world saved in that frame: what was played from it on never was
    void CutTo(u32 frame);
    std::size_t Turns() const { return mTurns.size(); }
    // "start <frame>", then a pad a line
    std::string Text() const;

private:
    struct TurnOf final
    {
        u32 mFrame = 0;
        u32 mPad = 0;
    };
    std::vector<TurnOf> mTurns;
};

} // namespace BotCore

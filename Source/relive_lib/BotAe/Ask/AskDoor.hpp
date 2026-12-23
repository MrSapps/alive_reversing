#pragma once

#include "Oracle.hpp"

namespace BotAe {

class Bot;

// An action's question "may I play this move now?" put to the game (ActionContext::WhenSafe is the one door to it). The move is tried from
// the world as it is, from each of the next starts; the first start of the widest run that gets through unhurt is how many frames to wait.
// One question under way at a time per action: Poll is called again each turn until it says go or no way.
class AskDoor final
{
public:
    enum class Reply : u8
    {
        eGo,     // play the move now
        eWait,   // the question is out, or the frames to the chosen start are being waited
        eNoWay,  // no start gets through: the planner looks for another way
        eCannot, // the game cannot be asked (not a bot that plays, or the Oracle gave up): the older rule decides
    };
    Reply Poll(Bot& bot, const Prim& move);

private:
    // The frames a start may be from now, and the frames of the line (the move, then a wait for it to show)
    static constexpr s32 kLastStart = 60;
    static constexpr s32 kLineWait = 30;
    Ask Build(const Prim& move) const;
    Reply Answered(const Answer& answer);

    s32 mState = 0; // 0 nothing asked, 1 asked (mTicket), 2 waiting for the start
    u32 mTicket = 0;
    s32 mWait = 0;
};

} // namespace BotAe

#pragma once

#include "../Line.hpp"
#include <string>

namespace BotAe {

class Bot;

// GoToTask's question "from which frame is the way to the next rest safe?" put to the game, and what it said: one question under way, a "no way"
// kept for as long as he stands on the same cell. The Oracle plays the chosen start itself, frame by frame, checking each against the try.
class WhenAsk final
{
public:
    enum class Reply : u8
    {
        eAsking,  // the question is out
        eNoWay,   // no start gets through (Stops says what stopped them)
        eCantAsk, // the game cannot be asked: the older rules decide
        eGo,      // the line was played: he is where it ends
    };
    Reply Poll(Bot& bot, const RestLine& line, s32 abeCell);
    const std::string& Stops() const
    {
        return mStops;
    }

private:
    Ask Build(const RestLine& line) const;
    Reply Answered(const Answer& answer);

    s32 mState = 0; // 0 nothing asked, 1 asked (mTicket)
    u32 mTicket = 0;
    s32 mClosedAt = -2; // the cell a "no way" was said on: -2 none
    std::string mStops;
};

} // namespace BotAe

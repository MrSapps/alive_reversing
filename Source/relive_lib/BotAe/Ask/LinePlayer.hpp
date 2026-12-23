#pragma once

#include "AskTypes.hpp"
#include "../GameView.hpp"
#include "../Pilot.hpp"

namespace BotAe {

// The turns of a line, as a script's bot_do / hold / wait_frames play them
class LinePlayer final
{
public:
    // The step before the first is taken to end in the turn of the first call of Turn
    void Begin(const std::vector<LineStep>& steps);
    // The buttons of the next turn, and whether the line goes on, is over (eDone: this was its last turn) or a step failed
    PilotStatus Turn(const AbeState& abe, u32& bits);
    const std::string& Why() const
    {
        return mPilot.Why();
    }
    // The step of the line under way (the number of the Prim being played)
    s32 Index() const
    {
        return static_cast<s32>(mIdx);
    }

private:
    // What the bot does at the start of a turn: a Pilot step asked for in the turn before begins, and one under way goes on
    PilotStatus StartOfTurn(const AbeState& abe, u32& bits);
    // What the script's commands do after that, in the same turn: a step that is over lets the next begin at once (a hold) or in the next turn (a Pilot step)
    PilotStatus Commands(u32& bits);
    // One step of the loop of Commands: false when the turn is settled
    bool NextCommand(u32& bits);

    std::vector<LineStep> mSteps;
    std::size_t mIdx = 0;
    bool mStarted = false;
    bool mPending = false;
    bool mActive = false;
    s32 mTurn = 0;
    s32 mHoldEnd = 0;
    Pilot mPilot;
};

} // namespace BotAe

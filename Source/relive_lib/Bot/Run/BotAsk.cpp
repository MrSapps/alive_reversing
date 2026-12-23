#include "../Bot.hpp"
#include "../../Engine.hpp"

namespace Bot {

void Bot::Turn(BaseMap& map, bool betweenFrames)
{
    if (StepAskRecording(map, betweenFrames))
    {
        return;
    }
    // Thinking is free: while the core has a question to put, the game does not take a turn. The Oracle answers from its saved base, the core puts the
    // next question from that same base, until a line is passed (it is played) or nothing is left to ask. Only a "can't ask now" waits for a frame.
    static const u32 kMaxQuestionsATurn = 2000; // search: a bound against a core that asks for ever without a frame passing: past it is a FAULT
    for (u32 asked = 0; asked < kMaxQuestionsATurn; asked++)
    {
        if (TakeNewAnswer())
        {
            // The answer is in: the task's step and the pilot start over from the world as it is
            mPilotActive = false;
            mReflex.reset();
            mLastPrimFailed.clear();
            mLastPrimNoReaction = false;
        }
        if (!CoreTurn(map))
        {
            break;
        }
        if (!betweenFrames || !AskWaiting() || StepAskRecording(map, betweenFrames))
        {
            return;
        }
    }
    if (mCore && mState == BotState::eRunning)
    {
        mWhy = "core: FAULT: more than " + std::to_string(kMaxQuestionsATurn) + " asks without a frame passing (asks so far " + std::to_string(TheOracle().Count().mAsks) + ")";
        Log("[core] " + mWhy.substr(6));
        mState = BotState::eStuck;
        mCore.reset();
        return;
    }
    Update(map, betweenFrames);
}

// (the frames an ask plays for real are inputs of the run from the first one: a replay of the run needs them all)
bool Bot::StepAskRecording(BaseMap& map, bool betweenFrames)
{
    const std::size_t inputsBefore = mInputs.size();
    const bool asking = StepAsk(map, betweenFrames, &mInputs);
    if (!mInputsStarted && mInputs.size() > inputsBefore)
    {
        mInputsStarted = true;
        mInputsStartFrame = sGnFrame;
    }
    return asking;
}

} // namespace Bot

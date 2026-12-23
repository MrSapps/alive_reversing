#include "../Bot.hpp"
#include "../../Engine.hpp"

namespace Bot {

void Bot::Turn(BaseMap& map, bool betweenFrames)
{
    // (the frames an ask plays for real are inputs of the run from the first one: a replay of the run needs them all)
    const std::size_t inputsBefore = mInputs.size();
    const bool asking = StepAsk(map, betweenFrames, &mInputs);
    if (!mInputsStarted && mInputs.size() > inputsBefore)
    {
        mInputsStarted = true;
        mInputsStartFrame = sGnFrame;
    }
    if (asking)
    {
        return;
    }
    if (TakeNewAnswer())
    {
        // The answer is in: the task's step and the pilot start over from the world as it is
        mPilotActive = false;
        mReflex.reset();
        mLastPrimFailed.clear();
        mLastPrimNoReaction = false;
    }
    Update(map, betweenFrames);
}

} // namespace Bot

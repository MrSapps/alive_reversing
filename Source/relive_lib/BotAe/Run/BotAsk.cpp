#include "../Bot.hpp"

namespace BotAe {

void Bot::Turn(BaseMap& map, bool betweenFrames)
{
    if (StepAsk(map, betweenFrames, mInputsStarted ? &mInputs : nullptr))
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

} // namespace BotAe

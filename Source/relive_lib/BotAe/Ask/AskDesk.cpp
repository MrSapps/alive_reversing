#include "AskDesk.hpp"

namespace BotAe {

u32 AskDesk::QueueAsk(const Ask& ask)
{
    mQueuedAsk = ask;
    mQueued = true;
    return ++mTicket;
}

const Answer* AskDesk::AskAnswer(u32 ticket) const
{
    return ticket != 0 && ticket == mAnswered ? &mOracle.Result() : nullptr;
}

std::string AskDesk::AskDebug() const
{
    return "queued=" + std::to_string(mQueued) + " active=" + std::to_string(mOracle.Active()) + " ticket=" + std::to_string(mTicket) + " running=" + std::to_string(mRunning) + " answered=" + std::to_string(mAnswered) + " phase=" + std::to_string(mOracle.PhaseNumber());
}

bool AskDesk::StepAsk(BaseMap& map, bool betweenFrames, std::vector<u32>* inputs)
{
    if (mQueued && !mOracle.Active() && betweenFrames)
    {
        mQueued = false;
        mRunning = mTicket;
        mOracle.Begin(map, mQueuedAsk);
    }
    else if (mOracle.Active())
    {
        mOracle.Step(map, betweenFrames);
    }
    if (mRunning != 0 && !mOracle.Active())
    {
        mAnswered = mRunning;
    }
    // (a question of the game's: the frames it plays for real are in the inputs, the tries are not)
    u32 played = 0;
    if (mOracle.TakePlayedInput(played) && inputs)
    {
        inputs->push_back(played);
    }
    return mOracle.Active();
}

bool AskDesk::TakeNewAnswer()
{
    if (mRunning != 0 && mAnswered == mRunning && mSeen != mRunning)
    {
        mSeen = mRunning;
        return true;
    }
    return false;
}

} // namespace BotAe

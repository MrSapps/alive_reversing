#pragma once

#include "Oracle.hpp"

namespace Bot {

// What a bot has of the Oracle: the question a task has put (QueueAsk), the answer to it (AskAnswer), and the turns the Oracle takes from the bot while
// it works. A task asks and goes on asking for its answer; it is begun at the top of the next turn, from the world as it is then.
class AskDesk
{
public:
    Oracle& TheOracle()
    {
        return mOracle;
    }
    // A task's question to the game: the number to ask for the answer with
    u32 QueueAsk(const Ask& ask);
    // The answer to that question, once the game has given it (nullptr while it has not)
    const Answer* AskAnswer(u32 ticket) const;
    // Whether the tasks may ask the game: a bot that plays (AllowAsking), and the Oracle not given up
    bool MayAsk() const
    {
        return mAllowed && !mOracle.Broken();
    }
    void AllowAsking(bool allowed)
    {
        mAllowed = allowed;
    }
    // A question queued or being answered
    bool AskBusy() const
    {
        return mQueued || mOracle.Active();
    }
    // A question queued that the Oracle has not begun, and the last answer was not a "can't ask now" (that one waits for a frame to pass)
    bool AskWaiting() const
    {
        return mQueued && !mOracle.Active() && mOracle.Result().mVerdict != Verdict::eCantAsk;
    }
    // One turn: the question under way is worked on, and the frames it plays for real are given to inputs. True while it is working: the bot waits.
    bool StepAsk(BaseMap& map, bool betweenFrames, std::vector<u32>* inputs);
    // True once for each answer that has come in: the bot's step and pilot start over from the world as it is
    bool TakeNewAnswer();

protected:
    ~AskDesk() = default;

private:
    Oracle mOracle;
    Ask mQueuedAsk;
    bool mQueued = false;
    bool mAllowed = false;
    u32 mTicket = 0;
    // The ticket of the question the Oracle is working on, the last it answered, and the last the bot has seen the answer of
    u32 mRunning = 0;
    u32 mAnswered = 0;
    u32 mSeen = 0;
};

} // namespace Bot

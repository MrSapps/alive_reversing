#pragma once

#include "AskTypes.hpp"
#include "../Checkpoint.hpp"
#include <memory>
#include <string>
#include <vector>

namespace Bot {

class Oracle;

// What a bot has of the Oracle: the question a task has put (QueueAsk), the answer to it (AskAnswer), and the turns the Oracle takes from the bot while
// it works. A task asks and goes on asking for its answer; it is begun at the top of the next turn, from the world as it is then.
class AskDesk
{
public:
    // A task's question to the game: the number to ask for the answer with
    u32 QueueAsk(const Ask& ask);
    // The answer to that question, once the game has given it (nullptr while it has not)
    const Answer* AskAnswer(u32 ticket) const;
    // Whether the tasks may ask the game: a bot that plays (AllowAsking), and the Oracle not given up
    bool MayAsk() const;
    void AllowAsking(bool allowed)
    {
        mAllowed = allowed;
    }
    // A question queued or being answered
    bool AskBusy() const;
    // A question queued that the Oracle has not begun, and the last answer was not a "can't ask now" (that one waits for a frame to pass)
    bool AskWaiting() const;
    // Not empty: a restored world was not the one saved, or a chosen line played again was not what the try saw: no answer is worth anything after it
    const std::string& RewindFault() const;
    // The world the last question was asked in, taken from the Oracle (it saves another with the next question)
    Checkpoint TakeWorldBefore();
    // The last answer's line was played for real (that of a question that only looks, or of a failed one, is not)
    bool WasPlayed() const;
    // What ended Abe, as the game has it of him (mBy eNone: it names nobody)
    static Answer::Stop WhoEndedHim();
    // The question queued is not wanted any more: whoever put it is gone
    void DropTheQueued() { mQueued = false; }
    // How many questions the Oracle has answered in this run
    s32 Asks() const;
    // What the core's port and host read of the Oracle, so that they need not include it: frames of the chosen try that came out differently than tried,
    // where the time of the asks went, whether its tries are being played, its restores, its report line, and the check expect_oracle_clean makes
    s32 PredictionDiffs() const;
    std::string Costs() const;
    bool Trying() const;
    s32 Restores() const;
    // The buttons the game reads in this turn
    static u32 PadNow();
    std::string ReportLine() const;
    bool Clean(bool pass, std::string& why) const;
    // The state key of what a never holds under (Oracle::KeyOfStopper)
    static u64 StopperKey(ReliveTypes type, const Guid& id);
    // One turn: the question under way is worked on, and the frames it plays for real are given to inputs. True while it is working: the bot waits.
    bool StepAsk(BaseMap& map, bool betweenFrames, std::vector<u32>* inputs);
    // True once for each answer that has come in: the bot's step and pilot start over from the world as it is
    bool TakeNewAnswer();

protected:
    AskDesk();
    ~AskDesk();

private:
    std::unique_ptr<Oracle> mOracle;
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

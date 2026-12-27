#include "AskDesk.hpp"
#include "Oracle.hpp"
#include "../World/GameSide.hpp"
#include "../../../AliveLibAE/Input.hpp"

namespace Bot {

AskDesk::AskDesk() : mOracle(std::make_unique<Oracle>()) {}

AskDesk::~AskDesk() = default;

bool AskDesk::MayAsk() const
{
    return mAllowed && !mOracle->Broken();
}

bool AskDesk::AskBusy() const
{
    return mQueued || mOracle->Active();
}

bool AskDesk::AskWaiting() const
{
    return mQueued && !mOracle->Active() && mOracle->Result().mVerdict != Verdict::eCantAsk;
}

const std::string& AskDesk::RewindFault() const
{
    return mOracle->RewindFault();
}

Checkpoint AskDesk::TakeWorldBefore()
{
    return mOracle->TakeBase();
}

bool AskDesk::WasPlayed() const
{
    return mOracle->WasPlayed();
}

Answer::Stop AskDesk::WhoEndedHim()
{
    Answer::Stop stop;
    stop.mKind = StopKind::eAbeDead;
    Oracle::HurtByOf(GameSide::Now().Abe(), 0, stop.mBy, stop.mById, stop.mByTlv);
    return stop;
}

s32 AskDesk::Asks() const
{
    return static_cast<s32>(mOracle->Count().mAsks);
}

s32 AskDesk::PredictionDiffs() const
{
    return static_cast<s32>(mOracle->Count().mPredictionDiffs);
}

std::string AskDesk::Costs() const
{
    const Oracle::Counters& c = mOracle->Count();
    return "oracle: tries " + std::to_string(c.mTries) + " restores " + std::to_string(c.mRestores) + " restore_ms " + std::to_string(c.mRestoreUs / 1000) + " hash_ms " +
           std::to_string(c.mRestoreHashUs / 1000) + " frames " + std::to_string(c.mFrames) + " ask_ms " + std::to_string(c.mAskUs / 1000);
}

bool AskDesk::Trying() const
{
    return mOracle->Trying();
}

u32 AskDesk::PadNow()
{
    return Input().mAutomationInput;
}

s32 AskDesk::Restores() const
{
    return static_cast<s32>(mOracle->Count().mRestores);
}

std::string AskDesk::ReportLine() const
{
    return mOracle->ReportLine();
}

bool AskDesk::Clean(bool pass, std::string& why) const
{
    const Oracle::Counters& c = mOracle->Count();
    if (c.mAsks == 0 || c.mRestoreDiffs != 0 || c.mPredictionDiffs != 0 || (pass && mOracle->Result().mVerdict != Verdict::ePass))
    {
        why = "the oracle: " + mOracle->ReportLine();
        return false;
    }
    return true;
}

u64 AskDesk::StopperKey(ReliveTypes type, const Guid& id)
{
    return Oracle::KeyOfStopper(type, id);
}

u32 AskDesk::QueueAsk(const Ask& ask)
{
    mQueuedAsk = ask;
    mQueued = true;
    return ++mTicket;
}

const Answer* AskDesk::AskAnswer(u32 ticket) const
{
    return ticket != 0 && ticket == mAnswered ? &mOracle->Result() : nullptr;
}
bool AskDesk::StepAsk(BaseMap& map, bool betweenFrames, std::vector<u32>* inputs)
{
    if (mQueued && !mOracle->Active() && betweenFrames)
    {
        mQueued = false;
        mRunning = mTicket;
        mOracle->Begin(map, mQueuedAsk);
    }
    else if (mOracle->Active())
    {
        mOracle->Step(map, betweenFrames);
    }
    if (mRunning != 0 && !mOracle->Active())
    {
        mAnswered = mRunning;
    }
    // (a question of the game's: the frames it plays for real are in the inputs, the tries are not)
    u32 played = 0;
    if (mOracle->TakePlayedInput(played) && inputs)
    {
        inputs->push_back(played);
    }
    return mOracle->Active();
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

} // namespace Bot

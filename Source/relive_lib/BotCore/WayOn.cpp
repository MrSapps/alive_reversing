#include "WayOn.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kGoalsLookedAt = 3; // search: what is wanted next is looked at this far
static const s32 kTurnsForAnAsk = 200;       // search: a bound against a Runner that thinks for ever without a question

class WayOn::Port final : public AskPort
{
public:
    Port(AskPort& game, bool playedOn) : mGame(game), mPlayedOn(playedOn) {}
    u32 Put(const Bot::Ask& ask) override
    {
        mAsk = std::make_shared<Bot::Ask>(ask);
        mAsk->mThen.reset(); // (one step is enough, and the look-ahead looks no deeper)
        mAsk->mMakeThen = nullptr;
        if (mPlayedOn)
        {
            mAsk->mMakeThen = [](const Bot::Answer*) { return nullptr; }; // (nothing more is asked: with it the try that is chosen is kept)
        }
        mAsk->mPlayOn = mPlayedOn;
        mAsk->mPlay = false;
        mAnswered = false;
        return ++mTicket;
    }
    const Bot::Answer* Get(u32) override { return mAnswered ? &mAnswer : nullptr; }
    bool CanAsk() const override { return true; }
    std::function<bool()> Live(const Fact& fact) override { return mGame.Live(fact); }
    std::function<s32()> AbeCell() override { return mGame.AbeCell(); }
    std::function<s32()> HeldCell() override { return mGame.HeldCell(); }
    std::function<const BaseAliveGameObject*()> WhoBreaks(const Fact& fact) override { return mGame.WhoBreaks(fact); }
    u64 StopperKey(ReliveTypes type, const Guid& id, const Guid& tlv) override { return mGame.StopperKey(type, id, tlv); }
    s32 PredictionDiffs() const override { return mGame.PredictionDiffs(); }
    std::string Costs() const override { return mGame.Costs(); }
    s32 RescuedCount() override { return mGame.RescuedCount(); }
    std::string Probe() override { return mGame.Probe(); }
    s32 SwitchValue(s32 switchId) override { return mGame.SwitchValue(switchId); }
    std::unique_ptr<View> Look() override { return mGame.Look(); }
    void Log(const std::string&) override {} // (what it tries is nobody's story: the one who asks says what came of it)
    std::shared_ptr<Bot::Ask> Taken() { return std::move(mAsk); }
    void Answered(const Bot::Answer& answer)
    {
        mAnswer = answer;
        mAnswered = true;
    }

private:
    AskPort& mGame;
    bool mPlayedOn;
    std::shared_ptr<Bot::Ask> mAsk;
    Bot::Answer mAnswer;
    bool mAnswered = false;
    u32 mTicket = 0;
};

WayOn::WayOn(AskPort& port, const std::vector<Runner::Wanted>& wanted, const Runner& learned, const std::string& done, bool playedOn, Cell over) : mPort(std::make_unique<Port>(port, playedOn)), mWanted(wanted), mOver(over), mLearned(learned)
{
    mDone.mAction = done;
}

WayOn::~WayOn() = default;

std::string WayOn::Goal() const
{
    return mAt < mWanted.size() ? FactText(mWanted[mAt].mFact) : "nothing";
}

bool WayOn::Begin(const View& now)
{
    if (mAt >= std::min(mWanted.size(), kGoalsLookedAt))
    {
        return false;
    }
    mRunner = std::make_unique<Runner>(*mPort, mOffers, mWanted[mAt].mFind);
    mRunner->Begin(now, {mWanted[mAt].mFact});
    mRunner->TakeLearnedFrom(mLearned);
    mRunner->Owe({mDone});
    mRunner->SetMindsMudokons(mLearned.MindsMudokons());
    return true;
}

std::shared_ptr<Bot::Ask> WayOn::Next(const Bot::Answer* answer)
{
    const std::unique_ptr<View> now = mPort->Look();
    if (!now)
    {
        return nullptr;
    }
    if (mOver >= 0 && now->CellOf(Who::Abe()) < 0)
    {
        now->PretendAt(Who::Abe(), mOver);
    }
    if (answer)
    {
        mPort->Answered(*answer);
        mHarmed = mHarmed || std::any_of(answer->mStops.begin(), answer->mStops.end(), [](const Bot::Answer::Stop& stop) {
                      return stop.mKind == Bot::StopKind::eAbeDead || stop.mKind == Bot::StopKind::eAbeHurt || stop.mKind == Bot::StopKind::eDrivenDead;
                  });
    }
    while (mRunner || Begin(*now))
    {
        for (s32 i = 0; i < kTurnsForAnAsk && mRunner->Step(*now) == Turn::eAsking; i++)
        {
            if (std::shared_ptr<Bot::Ask> ask = mPort->Taken())
            {
                return ask;
            }
        }
        mRunner.reset(); // (it is stuck: what is wanted after that)
        mAt++;
    }
    return nullptr;
}

} // namespace BotCore

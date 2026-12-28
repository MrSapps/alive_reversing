#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>
#include <limits>

namespace BotCore {

static const std::size_t kGoalsLookedAt = 3; // search: what is wanted next is looked at this far
static const std::size_t kLookedShown = 400;  // packing: enough of what was asked for the log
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
        const bool on = mPlayedOn && !ask.mMayLeavePath;
        if (on)
        {
            mAsk->mMakeThen = [](const Bot::Answer*) { return nullptr; }; // (nothing more is asked: with it the try that is chosen is kept)
        }
        mAsk->mPlayOn = on;
        mAsk->mThenAtGoal = on; // (played to where it is done, not through the turns after it he was watched for: at the end of those whoever is after him is upon him)
        mAsk->mPlay = false;
        mAsk->mSafeAfter = mStays ? std::max(mAsk->mSafeAfter, Widen::Stay()) : mAsk->mSafeAfter;
        mAnswered = false;
        return ++mTicket;
    }
    const Bot::Answer* Get(u32) override { return mAnswered ? &mAnswer : nullptr; }
    bool CanAsk() const override { return true; }
    bool OnlyLooks() const override { return true; }
    std::function<bool()> Live(const Fact& fact) override { return mGame.Live(fact); }
    std::function<s32()> AbeCell() override { return mGame.AbeCell(); }
    std::function<s32()> HeldCell() override { return mGame.HeldCell(); }
    std::function<const BaseAliveGameObject*()> WhoBreaks(const Fact& fact) override { return mGame.WhoBreaks(fact); }
    u64 StopperKey(ReliveTypes type, const Guid& id, const Guid& tlv) override { return mGame.StopperKey(type, id, tlv); }
    s32 PredictionDiffs() const override { return mGame.PredictionDiffs(); }
    std::string Costs() const override { return mGame.Costs(); }
    s32 RescuedCount() override { return mGame.RescuedCount(); }
    void Probe(Bot::GameNote& note) override { mGame.Probe(note); }
    s32 SwitchValue(s32 switchId) override { return mGame.SwitchValue(switchId); }
    std::unique_ptr<View> Look() override { return mGame.Look(); }
    void Log(const std::string&) override {} // (what it tries is nobody's story: the one who asks says what came of it)
    void Say(const std::string& text) { mGame.Log(text); }
    u32 WorldOf() const { return mGame.Frame(); } // the frame the look begins in
    std::shared_ptr<Bot::Ask> Taken() { return std::move(mAsk); }
    // Hunters are with him: a line after which they have him all the same (fed one, and the other comes) is no way on
    void SetStays(bool stays) { mStays = stays; }
    void Answered(const Bot::Answer& answer)
    {
        mAnswer = answer;
        mAnswered = true;
    }

private:
    AskPort& mGame;
    bool mPlayedOn;
    bool mStays = false;
    std::shared_ptr<Bot::Ask> mAsk;
    Bot::Answer mAnswer;
    bool mAnswered = false;
    u32 mTicket = 0;
};

WayOn::WayOn(AskPort& port, const std::vector<Runner::Wanted>& wanted, const Runner& learned, const std::vector<std::string>& done, bool playedOn, Cell over) : mPort(std::make_unique<Port>(port, playedOn)), mWanted(wanted), mOver(over), mLearned(learned)
{
    std::for_each(done.begin(), done.end(), [this](const std::string& action) {
        mDone.emplace_back();
        mDone.back().mAction = action;
    });
}

WayOn::~WayOn() = default;

// A hunter is on his screen, awake (it may be after him in the next turn): a way on that is open now is shut a few turns later
bool WayOn::AHunterIsWithHim(const View& now)
{
    const Cell here = now.CellOf(Who::Abe());
    return here >= 0 && std::any_of(now.Hunters().begin(), now.Hunters().end(), [&](const Hunter& hunter) { return hunter.mCell >= 0 && !hunter.mAsleep && now.ScreenOfCell(hunter.mCell) == now.ScreenOfCell(here); });
}

bool WayOn::Begin(const View& now)
{
    if (mAt >= std::min(mWanted.size(), kGoalsLookedAt))
    {
        return false;
    }
    mRunner = std::make_unique<Runner>(*mPort, mOffers, [find = mWanted[mAt].mFind](const View& view, Offers& offers) {
        find(view, offers);
        offers.DropWhatOnlyMakesRoom(); // (one step is all that is looked at: what it makes room for is not)
    });
    mRunner->Begin(now, {mWanted[mAt].mFact});
    mRunner->TakeLearnedFrom(mLearned);
    mRunner->Owe(mDone);
    mRunner->SetMindsMudokons(mLearned.MindsMudokons());
    return true;
}

// The frame of the try that lived longest, counted from the world it was asked in (nothing stopped one: there is no last)
static s32 LastFrameOf(const Bot::Answer& answer)
{
    s32 last = answer.mStops.empty() ? std::numeric_limits<s32>::max() : -1;
    std::for_each(answer.mStops.begin(), answer.mStops.end(), [&last](const Bot::Answer::Stop& stop) { last = std::max(last, stop.mFrame); });
    return last;
}

// What came of one question: the verdict, where and when the first start was stopped, and how long the one that lived longest did (frames from the world it was asked in)
static std::string EndsText(const Bot::Answer& answer)
{
    const std::string head = "verdict " + std::to_string(static_cast<s32>(answer.mVerdict)) + ", " + std::to_string(answer.mTried.size()) + " tried";
    if (answer.mStops.empty())
    {
        return head;
    }
    const Bot::Answer::Stop& first = answer.mStops[0];
    return head + ", start " + std::to_string(first.mStart) + " kind " + std::to_string(static_cast<s32>(first.mKind)) + " " + ReliveTypeName(first.mBy) + " step " + std::to_string(first.mPrim) + " frame " + std::to_string(first.mFrame) +
           " at " + std::to_string(first.mX) + "," + std::to_string(first.mY) + ", the last at frame " + std::to_string(LastFrameOf(answer));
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
    mPort->SetStays(AHunterIsWithHim(*now));
    if (answer)
    {
        mPort->Answered(*answer);
        mLastEnd = std::max(mLastEnd, LastFrameOf(*answer));
        mHarmed = mHarmed || std::any_of(answer->mStops.begin(), answer->mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.Harms(); });
        mPort->Say("[core] looked from f=" + std::to_string(mPort->WorldOf()) + ": " + EndsText(*answer));
        mLooked += (mLooked.empty() ? "" : "; ") + mSaid + ": " + std::to_string(answer->mTried.size()) + " tried" + (answer->mStops.empty() ? "" : ", first stop " + std::string(ReliveTypeName(answer->mStops[0].mBy)));
    }
    while (mRunner || Begin(*now))
    {
        for (s32 i = 0; i < kTurnsForAnAsk && mRunner->Step(*now) == Turn::eAsking; i++)
        {
            if (std::shared_ptr<Bot::Ask> ask = mPort->Taken())
            {
                // (the last one said before the line is played is the one that passed)
                const std::string by = FactText(mWanted[mAt].mFact) + " by " + mRunner->InHand();
                if (by != mSaid)
                {
                    mSaid = by;
                    mPort->Say("[core] a way on from there: " + by);
                }
                mLine = ask->mLine;
                return ask;
            }
        }
        const JumpedThings jumped = mRunner->WhatHeJumped();
        mJumped.insert(jumped.begin(), jumped.end());
        mRunner.reset(); // (it is stuck: what is wanted after that)
        mAt++;
    }
    mPort->Say("[core] no way on from there, " + std::to_string(mAt) + " of " + std::to_string(mWanted.size()) + " goals looked at: " + (mLooked.empty() ? now->CellOf(Who::Abe()) < 0 ? "nothing to ask, he is in no cell of the map" : "nothing to ask" : mLooked.substr(0, kLookedShown)));
    return nullptr;
}

} // namespace BotCore

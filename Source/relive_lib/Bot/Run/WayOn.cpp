#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>
#include <limits>

namespace BotCore {

static const std::size_t kGoalsLookedAt = 3; // search: what is wanted next is looked at this far
static const s32 kWidthsOfTheOnlyOne = 2;     // search: the one action that is looked for is asked at the first two widths
static const std::size_t kLookedShown = 400;  // packing: enough of what was asked for the log
static const std::size_t kGoneOnFrom = 4;    // search: so many of the lines he can not stay at the end of are asked with what comes after them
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
        mAsk->mOnlyWithThen = false;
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
    std::unique_ptr<WorldView> Look() override { return mGame.Look(); }
    void Log(const std::string&) override {} // (what it tries is nobody's story: the one who asks says what came of it)
    void Say(const std::string& text) { mGame.Log(text); }
    u32 WorldOf() const { return mGame.Frame(); } // the frame the look begins in
    std::shared_ptr<Bot::Ask> Taken() { return std::move(mAsk); }
    // Hunters are with him: a line after which they have him all the same (fed one, and the other comes) is no way on
    void SetStays(bool stays) { mStays = stays; }
    bool Stays() const { return mStays; }
    AskPort& Game() { return mGame; }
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

WayOn::WayOn(AskPort& port, const std::vector<Runner::Wanted>& wanted, const Runner& learned, const std::vector<std::string>& done, bool playedOn, Cell over, s32 link) : mPort(std::make_unique<Port>(port, playedOn)), mWanted(wanted), mOver(over), mLearned(learned), mPlayedOn(playedOn), mLink(link)
{
    std::for_each(done.begin(), done.end(), [this](const std::string& action) {
        mDone.emplace_back();
        mDone.back().mAction = action;
    });
}

WayOn::~WayOn() = default;

// A hunter is on his screen, awake (it may be after him in the next turn), or a flying Slig that is after him: a way on that is open now is shut a few turns later
bool WayOn::AHunterIsWithHim(const WorldView& now)
{
    const Cell here = now.CellOf(Who::Abe());
    const auto bombs = [&](const Flier& flier) { return flier.mAfterHim && flier.mCamera == now.ScreenOfCell(here); };
    return here >= 0 && (std::any_of(now.Air().mFliers.begin(), now.Air().mFliers.end(), bombs) || std::any_of(now.Hunters().begin(), now.Hunters().end(), [&](const Hunter& hunter) { return hunter.mCell >= 0 && !hunter.mAsleep && now.ScreenOfCell(hunter.mCell) == now.ScreenOfCell(here); }));
}

bool WayOn::Begin(const WorldView& now)
{
    if (mAt >= std::min(mWanted.size(), kGoalsLookedAt))
    {
        return false;
    }
    // (the ones before stay: what they asked may be asked once more, and reads them)
    mOffers.push_back(std::make_unique<PossibleActions>());
    mRunners.push_back(std::make_unique<Runner>(*mPort, *mOffers.back(), [this, find = mWanted[mAt].mFind](const WorldView& view, PossibleActions& offers) {
        find(view, offers);
        offers.DropWhatOnlyMakesRoom(); // (one step is all that is looked at: what it makes room for is not)
        // (nor is the same lever pulled back once more, whatever else is done with it)
        offers.DropIf([this](const Action& offer) { return (!mOnly.empty() && offer.Text() != mOnly) || std::any_of(mDone.begin(), mDone.end(), [&offer](const Never& done) { return !done.mAction.empty() && done.mAction == offer.DoesAlso(); }); });
    }));
    mRunner = mRunners.back().get();
    mRunner->Begin(now, {mWanted[mAt].mFact});
    mRunner->TakeLearnedFrom(mLearned);
    mRunner->Owe(mDone);
    mRunner->ForgetNeversOf(mOnly); // (it was refused before what is done for it now)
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

// A line got him where he was to go and he died there after it, at every start: the game names who did it
void WayOn::NoteWhoEndedHim(const Bot::Answer& answer)
{
    const auto diedThere = [](const Bot::Answer::Stop& stop) { return stop.mKind == Bot::StopKind::eAbeDead && stop.mInTail; };
    if (answer.mVerdict == Bot::Verdict::eCantStay && !answer.mStops.empty() && std::all_of(answer.mStops.begin(), answer.mStops.end(), diedThere))
    {
        mEndsOfHim.insert({mLast.mAction, answer});
    }
}

// Where one gait of a way on ended he died at every start, by hunters that another action on offer there kills: its other gaits and later starts are not tried, he
// does not go there while they live. The answer is the one the game gave, so they are the stoppers of that way on and the look goes on to the kill
bool WayOn::AnsweredAsItEndedThere(const WorldView& now)
{
    const auto ended = mEndsOfHim.find(mRunner->InHand());
    const auto& offers = mOffers.back()->All();
    const auto killed = [&](const Bot::Answer::Stop& stop) {
        const auto hunter = std::find_if(now.Hunters().begin(), now.Hunters().end(), [&stop](const Hunter& one) { return one.mGuid == stop.mByTlv; });
        return hunter != now.Hunters().end() && std::any_of(offers.begin(), offers.end(), [&](const std::unique_ptr<Action>& offer) {
            const Facts changes = offer->ExpectedResult();
            return offer->Text() != mRunner->InHand() && std::find(changes.begin(), changes.end(), Dead(hunter->mId)) != changes.end();
        });
    };
    const bool there = ended != mEndsOfHim.end() && std::all_of(ended->second.mStops.begin(), ended->second.mStops.end(), killed);
    there ? mPort->Answered(ended->second) : void();
    return there;
}

// Where the way on under way was to get him is a door or a well: one key more and he is gone, whatever comes to where he stands (Bonewerkz' last path: a drill comes down before the well)
bool WayOn::GoesToAnExit() const
{
    const auto& all = mOffers.back()->All();
    const auto last = std::find_if(all.begin(), all.end(), [this](const std::unique_ptr<Action>& offer) { return offer->Text() == mLast.mAction; });
    Place place;
    return last != all.end() && (*last)->Destination(place) && place.mKind == PlaceKind::eExit;
}

std::shared_ptr<Bot::Ask> WayOn::Next(const Bot::Answer* answer)
{
    const std::unique_ptr<WorldView> now = mPort->Look();
    if (!now)
    {
        return nullptr;
    }
    if (mOver >= 0 && now->CellOf(Who::Abe()) < 0)
    {
        now->PretendAt(Who::Abe(), mOver);
    }
    mPort->SetStays(AHunterIsWithHim(*now));
    if (mGoesOn > 0)
    {
        return NextWithoutTheStay(answer);
    }
    if (answer)
    {
        mPort->Answered(*answer);
        if (answer->mVerdict == Bot::Verdict::eCantStay && mLast.mAsk && ((mPort->Stays() && !mOnlyPastExits) || GoesToAnExit()))
        {
            mCantStay.push_back(mLast);
        }
        NoteWhoEndedHim(*answer);
        mLastEnd = std::max(mLastEnd, LastFrameOf(*answer));
        // (the body he holds is in danger there when it dies before a line of it has begun, under a drill. One that walks into its end says nothing against where it stood)
        mHarmed = mHarmed || std::any_of(answer->mStops.begin(), answer->mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.Harms() && (stop.mKind != Bot::StopKind::eDrivenDead || stop.mPrim < 0); });
        mByASlig = mByASlig || std::any_of(answer->mStops.begin(), answer->mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.Harms() && stop.mBy == ReliveTypes::eSlig; });
        mPort->Say("[core] looked from f=" + std::to_string(mPort->WorldOf()) + ": " + EndsText(*answer));
        mLooked += (mLooked.empty() ? "" : "; ") + mSaid + ": " + std::to_string(answer->mTried.size()) + " tried" + (answer->mStops.empty() ? "" : ", first stop " + std::string(ReliveTypeName(answer->mStops[0].mBy)));
    }
    while (mRunner || Begin(*now))
    {
        for (s32 i = 0; i < kTurnsForAnAsk && mRunner->Step(*now) == Turn::eAsking; i++)
        {
            if (std::shared_ptr<Bot::Ask> ask = mPort->Taken(); ask && !AnsweredAsItEndedThere(*now))
            {
                // (the last one said before the line is played is the one that passed)
                const std::string by = FactText(mWanted[mAt].mFact) + " by " + mRunner->InHand();
                if (by != mSaid)
                {
                    mSaid = by;
                    mPort->Say("[core] a way on from there: " + by);
                }
                if (mKeen && !ask->mLine.empty() && ask->mLine[0].mPrim.mKind == Bot::Prim::Kind::eMoveTo)
                {
                    ask->mLine[0].mPrim.mKeen = true;
                }
                mLine = ask->mLine;
                mLast = {ask, mRunner->InHand(), mRunner->WayInHand()};
                return mOnly.empty() || ask->mStarts.mFirst <= Widen::StartsOf(kWidthsOfTheOnlyOne - 1).mLast ? ask : nullptr;
            }
        }
        const JumpedThings jumped = mRunner->WhatHeJumped();
        mJumped.insert(jumped.begin(), jumped.end());
        mRunner = nullptr; // (it is stuck: what is wanted after that)
        mAt++;
    }
    mPort->Say("[core] no way on from there, " + std::to_string(mAt) + " of " + std::to_string(mWanted.size()) + " goals looked at: " + (mLooked.empty() ? now->CellOf(Who::Abe()) < 0 ? "nothing to ask, he is in no cell of the map" : "nothing to ask" : mLooked.substr(0, kLookedShown)));
    return NextWithoutTheStay(answer);
}

// No line leaves him where he can stay. The ones that got him there are asked once more, to the moment they are done, and what comes after each is looked for from that very moment
// by a look of its own: it is a way on when he leaves the path at last, or can stay. What the ones before were stopped by is what is said of it when there is none
std::shared_ptr<Bot::Ask> WayOn::NextWithoutTheStay(const Bot::Answer* answer)
{
    if (mLink >= kLastLinkThatGoesOn || mGoesOn >= std::min(mCantStay.size(), kGoneOnFrom))
    {
        return nullptr;
    }
    mEnded = mGoesOn == 0 && answer ? std::make_unique<Bot::Answer>(*answer) : std::move(mEnded);
    const Asked& stood = mCantStay[mGoesOn++];
    auto ask = std::make_shared<Bot::Ask>(*stood.mAsk);
    ask->mSafeAfter = 0;
    ask->mThenAtGoal = true;
    ask->mOnlyWithThen = true;
    ask->mPlayOn = mPlayedOn && !ask->mMayLeavePath;
    ask->mMakeThen = [this, action = stood.mAction](const Bot::Answer* beyond) {
        mBeyond = beyond ? std::move(mBeyond) : std::make_unique<WayOn>(mPort->Game(), mWanted, mLearned, std::vector<std::string>{action}, mPlayedOn, -1, mLink + 1);
        mBeyond->SetOnlyPastExits(mOnlyPastExits);
        return mBeyond->Next(beyond);
    };
    mPort->Say("[core] he can not stay where " + stood.mAction + " ends: asked as far as that, and what comes after it from that moment");
    mLine = ask->mLine;
    return ask;
}

} // namespace BotCore

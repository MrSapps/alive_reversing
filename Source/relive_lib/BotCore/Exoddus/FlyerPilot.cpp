#include "FlyerPilot.hpp"
#include "../../Bot/World/GameSide.hpp"
#include <cstdlib>

namespace BotCore {

static const s32 kFlightFrames = 1200; // search: a flight that takes longer fails (a fart has 900 frames, a flying Slig any number)
static const s32 kThere = 8;           // search: this near is there
static const s32 kCorner = 12;         // search: this near to a corner it goes on to the next
static const s32 kDrifts = 4000;       // search: let go it drifts on by its speed (hundredths of a pixel) squared over this, about: only when a key is let go, a miss is mended
static const s32 kMuchTooFast = 2;     // search: so many times what is left: it presses against it
static const s32 kHeldUp = 30;         // search: turns without coming nearer: something holds it up there
static const s32 kGoesRound = 16;      // search: times it goes round what the map did not have, in one try
static const s32 kFollows = 24;        // search: what it goes for has walked so far that the way is looked for anew
static const s32 kPressFrames = 120;   // search: a turn round or a word that has not played out by then fails

FlyerPilot::Read FlyerPilot::OfTheGame()
{
    return []() { return Bot::GameSide::Now().Flown(); };
}

// Of one axis: towards what is left, nothing when it gets there by itself, or against its speed
static u32 KeyFor(s32 rest, s32 speed, u32 less, u32 more)
{
    if (std::abs(rest) <= kThere / 2)
    {
        return 0;
    }
    const bool toward = (speed > 0) == (rest > 0) && speed != 0;
    const s32 drifts = toward ? speed * speed / kDrifts : 0;
    const u32 ahead = rest > 0 ? more : less;
    const u32 back = rest > 0 ? less : more;
    return drifts > std::abs(rest) * kMuchTooFast ? back : drifts >= std::abs(rest) ? 0 : ahead;
}

u32 FlyerPilot::KeysFor(s32 restX, s32 restY, const Bot::FlownAt& at)
{
    return KeyFor(restX, at.mVelX100, Bot::Btn::eLeft, Bot::Btn::eRight) | KeyFor(restY, at.mVelY100, Bot::Btn::eUp, Bot::Btn::eDown);
}

static bool Near(const Bot::FlownAt& at, const AirPoint& to, s32 far)
{
    return std::abs(to.mX - at.mX) <= far && std::abs(to.mY - at.mY) <= far;
}

class FlightDrive final : public Bot::BodyStep
{
public:
    FlightDrive(const AirMap& air, const FlyerPilot::Where& where, const FlyerPilot::HeldUp& heldUp, const FlyerPilot::Read& read) : mGiven(air), mAir(air), mWhere(where), mHeldUp(heldUp), mRead(read) {}
    // (what the try before found out is not known in this one: the chosen try is played again to be recorded, and has to go the same way)
    void Start(const Bot::AbeState&) override
    {
        mAir = mGiven;
        mWay.clear();
        mFrames = 0;
        mRound = 0;
        mRests = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState&, u32& bits) override
    {
        bits = 0;
        const Bot::FlownAt at = mRead();
        if (!at.mLive || ++mFrames > kFlightFrames)
        {
            return Bot::PilotStatus::eFailed;
        }
        if (mRests)
        {
            return at.mStill ? Bot::PilotStatus::eDone : Bot::PilotStatus::eRunning;
        }
        const AirPoint to = mWhere();
        if ((mWay.empty() || std::abs(to.mX - mTo.mX) > kFollows || std::abs(to.mY - mTo.mY) > kFollows) && !FindsAWay(at, to))
        {
            return Bot::PilotStatus::eFailed;
        }
        while (mWay.size() > 1 && Near(at, mWay.front(), kCorner))
        {
            mWay.erase(mWay.begin());
            mBest.mLeft = 0;
        }
        if (mWay.size() == 1 && Near(at, mWay.front(), kThere))
        {
            mRests = true; // (it comes to rest where it is: what it went for may walk on)
            return Bot::PilotStatus::eRunning;
        }
        if (IsHeldUp(at) && !GoesRound(at, to))
        {
            return Bot::PilotStatus::eFailed;
        }
        bits = FlyerPilot::KeysFor(mWay.front().mX - at.mX, mWay.front().mY - at.mY, at);
        return Bot::PilotStatus::eRunning;
    }

private:
    bool FindsAWay(const Bot::FlownAt& at, const AirPoint& to)
    {
        mTo = to;
        mWay = mAir.WayFrom({at.mX, at.mY}, to);
        mBest.mLeft = 0;
        return !mWay.empty();
    }
    // It has not come nearer to the next point for a while
    bool IsHeldUp(const Bot::FlownAt& at)
    {
        const s32 left = 1 + std::abs(mWay.front().mX - at.mX) + std::abs(mWay.front().mY - at.mY);
        if (mBest.mLeft == 0 || left < mBest.mLeft)
        {
            mBest.mLeft = left;
            mBest.mAt = {at.mX, at.mY};
            mBest.mFrame = mFrames;
        }
        return mFrames - mBest.mFrame > kHeldUp;
    }
    bool GoesRound(const Bot::FlownAt& at, const AirPoint& to)
    {
        const AirBox bar = mAir.Before(mBest.mAt, mWay.front());
        mAir.Bar(bar);
        mHeldUp(bar);
        return ++mRound <= kGoesRound && FindsAWay(at, to);
    }
    const AirMap mGiven;
    AirMap mAir;
    FlyerPilot::Where mWhere;
    FlyerPilot::HeldUp mHeldUp;
    FlyerPilot::Read mRead;
    std::vector<AirPoint> mWay; // what is left of it, the next point first
    AirPoint mTo;
    // The nearest to the next point it has come
    struct Best final
    {
        s32 mLeft = 0; // (0: nothing measured yet)
        s32 mFrame = 0;
        AirPoint mAt;
    };
    Best mBest;
    s32 mFrames = 0;
    s32 mRound = 0;
    bool mRests = false;
};

class FlyerFaces final : public Bot::BodyStep
{
public:
    FlyerFaces(bool left, const FlyerPilot::Read& read) : mLeft(left), mRead(read) {}
    void Start(const Bot::AbeState&) override { mFrames = 0; }
    Bot::PilotStatus Step(const Bot::AbeState&, u32& bits) override
    {
        const Bot::FlownAt at = mRead();
        const bool faces = at.mFacingLeft == mLeft;
        bits = faces ? 0 : mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight;
        return !at.mLive || ++mFrames > kPressFrames ? Bot::PilotStatus::eFailed : faces && at.mStill && at.mIdles ? Bot::PilotStatus::eDone : Bot::PilotStatus::eRunning;
    }

private:
    bool mLeft;
    FlyerPilot::Read mRead;
    s32 mFrames = 0;
};

// (the game reads the key when it hangs still or flies, and says the word in a motion of its own: FlyingSlig::HandlePlayerControls, Motion_8_GameSpeak)
class FlyerSays final : public Bot::BodyStep
{
public:
    FlyerSays(u32 key, const FlyerPilot::Read& read) : mKey(key), mRead(read) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mSpoke = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState&, u32& bits) override
    {
        const Bot::FlownAt at = mRead();
        mSpoke = mSpoke || at.mSpeaks;
        bits = mSpoke ? 0 : mKey;
        return !at.mLive || ++mFrames > kPressFrames ? Bot::PilotStatus::eFailed : mSpoke && at.mIdles ? Bot::PilotStatus::eDone : Bot::PilotStatus::eRunning;
    }

private:
    u32 mKey;
    FlyerPilot::Read mRead;
    s32 mFrames = 0;
    bool mSpoke = false;
};

class FlyerTaps final : public Bot::BodyStep
{
public:
    FlyerTaps(u32 key, const std::function<bool()>& until, s32 frames, const FlyerPilot::Read& read) : mKey(key), mUntil(until), mAtMost(frames), mRead(read) {}
    void Start(const Bot::AbeState&) override { mFrames = 0; }
    Bot::PilotStatus Step(const Bot::AbeState&, u32& bits) override
    {
        bits = 0;
        if (mUntil())
        {
            return Bot::PilotStatus::eDone;
        }
        bits = mFrames++ % 2 == 0 ? mKey : 0;
        return !mRead().mLive || mFrames > mAtMost ? Bot::PilotStatus::eFailed : Bot::PilotStatus::eRunning;
    }

private:
    u32 mKey;
    std::function<bool()> mUntil;
    s32 mAtMost;
    FlyerPilot::Read mRead;
    s32 mFrames = 0;
};

std::shared_ptr<Bot::BodyStep> FlyerPilot::To(const AirMap& air, const Where& where, const HeldUp& heldUp, const Read& read)
{
    return std::make_shared<FlightDrive>(air, where, heldUp, read);
}

std::shared_ptr<Bot::BodyStep> FlyerPilot::Face(bool left, const Read& read)
{
    return std::make_shared<FlyerFaces>(left, read);
}

std::shared_ptr<Bot::BodyStep> FlyerPilot::Say(u32 key, const Read& read)
{
    return std::make_shared<FlyerSays>(key, read);
}

std::shared_ptr<Bot::BodyStep> FlyerPilot::Tap(u32 key, const std::function<bool()>& until, s32 frames, const Read& read)
{
    return std::make_shared<FlyerTaps>(key, until, frames, read);
}

} // namespace BotCore

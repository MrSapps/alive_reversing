#include "SligPilot.hpp"
#include "../../Grid.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include "../World/GameSide.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kMoveFrames = 900; // search: a move that takes longer than this fails
static const s32 kPressFrames = 120; // search: a press that has started nothing by now, or a shot that has not played out, fails
static const s32 kWalkLeaves = 3;   // search: cells before the target at which a walk is let go (it goes on to the next frame it may stop at); steps mend a miss
static const s32 kLiftLetGo = 20;   // search: the rope is let go this far from the stop: the keys are read some 20 apart, and a lift left within 25 comes to its stop (LiftPoint)
static const s32 kRunLeaves = 6;    // search: the same for a run (it slides to a stand)

static s32 GridOf(const Bot::AbeState& body)
{
    return FP_GetExponent(ScaleToGridSize(body.mHalfScale ? FP_FromInteger(1) / FP_FromInteger(2) : FP_FromInteger(1)));
}

static bool Lost(const Bot::AbeState& body)
{
    const SligBody::Doing doing = SligBody::DoingOf(body.mMotion);
    return !body.mValid || body.mMove == Bot::Move::eDead || doing == SligBody::Doing::eAir || doing == SligBody::Doing::eHurt;
}

class MoveToDrive final : public Bot::BodyStep
{
public:
    MoveToDrive(s32 x, bool run, const std::vector<s32>& cells, bool whereItEnds) : mX(x), mRun(run), mCells(cells), mWhereItEnds(whereItEnds) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mRan = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > kMoveFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        const s32 grid = GridOf(body);
        const s32 away = mX - body.mX;
        const bool left = away < 0;
        const u32 dir = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
        // (by the floor's cells where they are known: between two screens there is a stretch with none)
        const s32 between = static_cast<s32>(std::count_if(mCells.begin(), mCells.end(), [&](s32 x) { return x > std::min(mX, body.mX) && x < std::max(mX, body.mX); }));
        const s32 cells = mCells.empty() ? std::abs(away) / grid : between;
        mRan = mRan || SligBody::DoingOf(body.mMotion) == SligBody::Doing::eRunning;
        const SligBody::Doing doing = SligBody::DoingOf(body.mMotion);
        if (doing == SligBody::Doing::eStanding)
        {
            if (std::abs(away) * 2 < grid || (mWhereItEnds && mRan))
            {
                return Bot::PilotStatus::eDone;
            }
            // a direction turns it, then steps it (one cell), or sets it off if the key stays
            bits = dir | (mRun && cells > kRunLeaves ? Bot::Btn::eRun : 0);
            return Bot::PilotStatus::eRunning;
        }
        const bool toward = (body.mVelXFp < 0) == left && body.mVelXFp != 0;
        const bool goesOn = doing == SligBody::Doing::eRunning ? cells > kRunLeaves : cells > kWalkLeaves;
        if ((doing == SligBody::Doing::eWalking || doing == SligBody::Doing::eRunning) && toward && goesOn)
        {
            bits = dir | (doing == SligBody::Doing::eRunning ? Bot::Btn::eRun : 0);
        }
        return Bot::PilotStatus::eRunning;
    }

private:
    s32 mX;
    bool mRun;
    std::vector<s32> mCells;
    bool mWhereItEnds; // (a run is over where it slides to a stand, short of the cell or past it)
    bool mRan = false;
    s32 mFrames = 0;
};

class FaceDrive final : public Bot::BodyStep
{
public:
    explicit FaceDrive(bool left) : mLeft(left) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > kPressFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        const SligBody::Doing doing = SligBody::DoingOf(body.mMotion);
        if (doing == SligBody::Doing::eStanding)
        {
            if (body.mFacingLeft == mLeft)
            {
                return Bot::PilotStatus::eDone;
            }
            bits = mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight;
        }
        return Bot::PilotStatus::eRunning;
    }

private:
    bool mLeft;
    s32 mFrames = 0;
};

class PressDrive final : public Bot::BodyStep
{
public:
    explicit PressDrive(u32 bits) : mBits(bits) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mStarted = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > kPressFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        const Bot::SligSays says = Bot::GameSide::Now().SligSaysOf(body.mMotion);
        // the game answers a press it can not do with a word (no lever here, a key it has no use for)
        if (says == Bot::SligSays::eRefuses)
        {
            return Bot::PilotStatus::eFailed;
        }
        // a word: the game reads the keys when this motion ends, so they are held until it has said it (Slig::Motion_18_GameSpeak)
        if (says == Bot::SligSays::eSpeaks)
        {
            mStarted = true;
            bits = mBits;
            return Bot::PilotStatus::eRunning;
        }
        if (SligBody::DoingOf(body.mMotion) == SligBody::Doing::eStanding)
        {
            if (mStarted)
            {
                return Bot::PilotStatus::eDone;
            }
            bits = mBits;
            return Bot::PilotStatus::eRunning;
        }
        mStarted = true;
        return Bot::PilotStatus::eRunning;
    }

private:
    u32 mBits;
    s32 mFrames = 0;
    bool mStarted = false;
};

// Off the end of its floor (left or right held until it is in the air, then nothing until it stands), or on a lift's platform to the stop at y: up or
// down takes the rope and moves it (Slig::OperateLift, MoveLift), and with no key at a stop it lets go by itself (Motion_51_LiftGripping)
class OffOrLiftDrive final : public Bot::BodyStep
{
public:
    OffOrLiftDrive(u32 bits, s32 y, bool lift) : mBits(bits), mY(y), mLift(lift) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mWent = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        const SligBody::Doing doing = SligBody::DoingOf(body.mMotion);
        if (++mFrames > kMoveFrames || !body.mValid || body.mMove == Bot::Move::eDead || doing == SligBody::Doing::eHurt || (mLift && doing == SligBody::Doing::eAir))
        {
            return Bot::PilotStatus::eFailed;
        }
        const bool there = mLift ? std::abs(mY - body.mY) <= kLiftLetGo : mWent;
        mWent = mWent || doing == SligBody::Doing::eAir;
        if (there && doing == SligBody::Doing::eStanding)
        {
            return Bot::PilotStatus::eDone;
        }
        bits = there || mWent ? 0 : mLift ? (mY < body.mY ? Bot::Btn::eUp : Bot::Btn::eDown) : mBits;
        return Bot::PilotStatus::eRunning;
    }

private:
    u32 mBits;
    s32 mY;
    bool mLift;
    s32 mFrames = 0;
    bool mWent = false;
};

std::shared_ptr<Bot::BodyStep> SligPilot::OffOrLift(const Bot::NavEdge& edge, s32 toY)
{
    return std::make_shared<OffOrLiftDrive>(edge.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight, toY, edge.mKind == Bot::EdgeKind::eLift);
}

std::shared_ptr<Bot::BodyStep> SligPilot::MoveTo(s32 x, bool run)
{
    return std::make_shared<MoveToDrive>(x, run, std::vector<s32>(), false);
}

std::shared_ptr<Bot::BodyStep> SligPilot::RunIn(s32 x, const std::vector<s32>& cells)
{
    return std::make_shared<MoveToDrive>(x, true, cells, true);
}

std::shared_ptr<Bot::BodyStep> SligPilot::Face(bool left)
{
    return std::make_shared<FaceDrive>(left);
}

std::shared_ptr<Bot::BodyStep> SligPilot::Press(u32 bits)
{
    return std::make_shared<PressDrive>(bits);
}

std::shared_ptr<Bot::BodyStep> SligPilot::DriveOf(const Step& step, s32 x)
{
    switch (step.mKind)
    {
        case Step::Kind::eMoveTo:
            return MoveTo(x, step.mGait == Bot::Gait::eRun);
        case Step::Kind::eFace:
            return Face(step.mLeft);
        case Step::Kind::ePress:
            return Press(step.mBits);
        default:
            return nullptr;
    }
}

} // namespace BotCore

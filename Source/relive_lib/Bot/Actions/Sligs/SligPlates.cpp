#include "../../Moves/SligPilot.hpp"
#include "../../World/GameSide.hpp"
#include <cstdlib>

// What only Exoddus' Sligs do: they are teleported by a plate, and their gun kicks them back when the trigger is held on.
namespace BotCore {

static const s32 kGone = 40; // search: that far from where it is put it has not been put there yet: more than the walk it comes out of carries it on

// It runs until just before the plate and slides on to it (a run let go of later goes on past it, into whatever lies there); where it comes to a stand short of it it walks the rest
class ByAPlateDrive final : public Bot::BodyStep
{
public:
    ByAPlateDrive(s32 x, s32 toX, s32 toY) : mX(x), mToX(toX), mToY(toY), mWalk(SligPilot::MoveTo(x, false)) {}
    void Start(const Bot::AbeState& body) override
    {
        mWalk->Start(body);
        mLeft = mX < body.mX;
        mRuns = mX != body.mX;
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        const bool stands = SligBody::DoingOf(body.mMotion) == SligBody::Doing::eStanding;
        if (body.mValid && std::abs(body.mX - mToX) < kGone && std::abs(body.mY - mToY) < kGone / 2)
        {
            return stands ? Bot::PilotStatus::eDone : Bot::PilotStatus::eRunning;
        }
        mRuns = mRuns && body.mValid && (mLeft ? body.mX - mX : mX - body.mX) > (body.mHalfScale ? kSlides / 2 : kSlides);
        if (mRuns)
        {
            bits = Bot::Btn::eRun | (mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight);
            return ++mFrames > kToThePlate ? Bot::PilotStatus::eFailed : Bot::PilotStatus::eRunning;
        }
        const Bot::PilotStatus walked = mWalk->Step(body, bits);
        mStands = walked == Bot::PilotStatus::eDone ? mStands + 1 : 0;
        return walked == Bot::PilotStatus::eFailed || mStands > kOnThePlate ? Bot::PilotStatus::eFailed : Bot::PilotStatus::eRunning;
    }

private:
    static const s32 kSlides = 75;      // search: three cells: the run goes on to the next frame it may stop at, and slides then
    static const s32 kToThePlate = 900; // search: a run that takes longer fails
    static const s32 kOnThePlate = 60;  // search: turns it stands on the plate and is not gone
    s32 mX;
    s32 mToX;
    s32 mToY;
    std::shared_ptr<Bot::BodyStep> mWalk;
    bool mLeft = false;
    bool mRuns = false;
    s32 mFrames = 0;
    s32 mStands = 0;
};

// (Slig::Motion_6_Shoot: held on, the trigger fires round after round, and a while after the first one the gun kicks the Slig back at the end of a round. The game's own timer says when:
// it is let go in the round before, and pulled again once the Slig stands)
class ShotsDrive final : public Bot::BodyStep
{
public:
    ShotsDrive(const std::function<bool()>& fact, s32 maxFrames) : mFact(fact), mMaxFrames(maxFrames) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mLetsGo = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        const SligBody::Doing doing = SligBody::DoingOf(body.mMotion);
        const bool stands = doing == SligBody::Doing::eStanding;
        const bool done = mFact();
        mLetsGo = !stands && (mLetsGo || done || doing != SligBody::Doing::eShooting || Bot::GameSide::Now().GunKicksBackIn() <= kRound);
        bits = mLetsGo || done ? 0 : Bot::Btn::eThrow;
        if (++mFrames > mMaxFrames || !body.mValid || body.mMove == Bot::Move::eDead)
        {
            return Bot::PilotStatus::eFailed;
        }
        return stands && done ? Bot::PilotStatus::eDone : Bot::PilotStatus::eRunning;
    }

private:
    static const s32 kRound = 10; // search: turns: longer than one round of the shot takes
    std::function<bool()> mFact;
    s32 mMaxFrames;
    s32 mFrames = 0;
    bool mLetsGo = false;
};

std::shared_ptr<Bot::BodyStep> SligPilot::ByAPlate(s32 x, s32 toX, s32 toY)
{
    return std::make_shared<ByAPlateDrive>(x, toX, toY);
}

std::shared_ptr<Bot::BodyStep> SligPilot::ShotsUntil(const std::function<bool()>& fact, s32 maxFrames)
{
    return std::make_shared<ShotsDrive>(fact, maxFrames);
}

} // namespace BotCore

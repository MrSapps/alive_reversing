#include "NakedPilot.hpp"
#include "../World/GameSide.hpp"
#include "../../SwitchStates.hpp"
#include <cstdlib>

namespace BotCore {

static const s32 kTakes = 300;  // search: turns the chant is held for it at most
static const s32 kCrawls = 900; // search: turns to the button
static const s32 kNear = 9;     // search: this near is before it (it slides on a little)
static const s32 kEnds = 300;   // search: turns until the pad is his again

class PressesIt final : public Bot::BodyStep
{
public:
    PressesIt(s32 x, s32 switchId, s32 value) : mX(x), mSwitch(switchId), mValue(value) {}
    void Start(const Bot::AbeState&) override
    {
        mPhase = Phase::eTakes;
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState&, u32& bits) override
    {
        bits = 0;
        mFrames++;
        const Bot::HeldBody held = Bot::GameSide::Now().Held();
        const bool its = held.mBody == Who::Kind::eNaked;
        if (mPhase == Phase::eTakes)
        {
            const bool taken = its && held.mDoing == Bot::BodyDoing::eStands;
            bits = its ? 0 : Bot::Btn::eChant;
            return taken ? On(Phase::eCrawls) : mFrames > kTakes ? Bot::PilotStatus::eFailed : Bot::PilotStatus::eRunning;
        }
        const bool pressed = SwitchStates_Get(static_cast<u16>(mSwitch)) == mValue;
        if (mPhase == Phase::eEnds)
        {
            bits = its ? Bot::Btn::eChant : 0; // (or those it has let out have shot it)
            return !its ? Bot::PilotStatus::eDone : mFrames > kEnds ? Bot::PilotStatus::eFailed : Bot::PilotStatus::eRunning;
        }
        if (pressed)
        {
            return On(Phase::eEnds);
        }
        if (!its || mFrames > kCrawls)
        {
            return Bot::PilotStatus::eFailed;
        }
        const bool there = std::abs(held.mX - mX) <= kNear;
        // (up is a key that is pressed, not held)
        bits = there ? (held.mDoing == Bot::BodyDoing::eStands && mFrames % 2 == 0 ? Bot::Btn::eUp : 0) : held.mX > mX ? Bot::Btn::eLeft : Bot::Btn::eRight;
        return Bot::PilotStatus::eRunning;
    }

private:
    enum class Phase : u8
    {
        eTakes,
        eCrawls,
        eEnds,
    };
    Bot::PilotStatus On(Phase phase)
    {
        mPhase = phase;
        mFrames = 0;
        return Bot::PilotStatus::eRunning;
    }
    s32 mX;
    s32 mSwitch;
    s32 mValue;
    Phase mPhase = Phase::eTakes;
    s32 mFrames = 0;
};

std::shared_ptr<Bot::BodyStep> NakedPilot::PressIt(s32 x, s32 switchId, s32 value)
{
    return std::make_shared<PressesIt>(x, switchId, value);
}

} // namespace BotCore

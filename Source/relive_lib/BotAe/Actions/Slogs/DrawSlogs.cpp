#include "Table.hpp"

namespace BotAe {

// Get the Slogs of a stretch of floor to come after him: stand on a cell over their screen that they can't get at him in, and call
// from there until they are all on their way.
class DrawSlogs final : public RepeatUntilItWorks
{
public:
    DrawSlogs(u32 slog, Cell stand)
        : mSlog(slog)
        , mStand(stand)
    {
    }

    std::string Name() const override
    {
        return "Draw out Slog#" + std::to_string(mSlog);
    }
    u32 Subject() const override
    {
        return mSlog;
    }
    Facts Preconditions(const WorldView&) const override
    {
        return {AbeIsAt(mStand)};
    }
    Facts ExpectedResult(const WorldView&) const override
    {
        return {SlogsOut(mSlog)};
    }
    AbeInput InputToRepeat(const WorldView& world) const override
    {
        // What sets a Slog on him from where it waits: him within a few steps on its floor, a noise, or his voice on its screen. The voice
        // is the one that reaches it from up here.
        const AbeState& abe = world.Abe();
        return abe.Settled() && abe.mMove == Move::eIdle ? AbeInput::Wait(3, Btn::eSpeak1) : AbeInput::Wait(1);
    }
    s32 InputsBeforeGivingUp() const override
    {
        return 901;
    }
    std::string WhatToSayWhenItDoesNotWork() const override
    {
        return "the Slogs did not come after him";
    }
    std::string WhatToSayWhenItBegins(const WorldView& world) const override
    {
        const std::pair<s32, s32> stretch = world.StretchOfFloorSlogsWaitOn(mSlog);
        return "over the Slogs at " + std::to_string(stretch.first) + ".." + std::to_string(stretch.second) + ": here until they are after him";
    }

private:
    u32 mSlog;
    Cell mStand;
};

std::unique_ptr<Action> MakeDrawSlogs(u32 slog, Cell stand)
{
    return std::make_unique<DrawSlogs>(slog, stand);
}

} // namespace BotAe

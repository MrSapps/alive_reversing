#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

// AE: past a Slig of the map whose screen is not loaded, by a roll (Domain's SligRollPasts). From the top of the fall mEdge
// (he is there): at full health, off the ledge onto its floor in front of it, crouched, turned and rolled past it without
// a stop to the cell mTo off its screen. Or (out) from the cell mFrom off its screen behind it: rolled in to the cell mWait,
// stopped there a few frames, rolled on past it without a stop to the foot of the hoist mEdge, and up it.
class SligRollPastTask final : public Task
{
public:
    SligRollPastTask(std::string name, bool out, u32 slig, s32 edge, s32 from, s32 wait, s32 to)
        : mName(std::move(name))
        , mOut(out)
        , mSlig(slig)
        , mEdge(edge)
        , mFrom(from)
        , mWait(wait)
        , mTo(to)
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::string mName;
    bool mOut;
    u32 mSlig;
    s32 mEdge;
    s32 mFrom;
    s32 mWait;
    s32 mTo;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mRest = 0;
};

} // namespace BotAe

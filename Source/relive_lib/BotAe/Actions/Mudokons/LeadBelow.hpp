#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class LeadBelowTask final : public Task
{
public:
    LeadBelowTask(u32 plate, s32 value)
        : mPlate(plate)
        , mValue(value)
    {
    }
    std::string Name() const override
    {
        return "The Mudokons under him over FootSwitch#" + std::to_string(mPlate) + " until its switch is " + std::to_string(mValue);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether he may stop leading them at abeX: not short of a plate whose switch works an electric wall of his further
    // on (x up), as they would go over it again after him, on his way through that wall
    static bool SideDone(const NavInput& in, s32 sw, s32 plateX, s32 abeX);

private:
    u32 mPlate;
    s32 mValue;
    // The cells stood at so far, and whether he is waiting at the last
    s32 mTries = 0;
    bool mThere = false;
    s32 mWaited = 0;
    s32 mStill = 0;
    std::vector<s32> mLastX;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoX = 0;
    // Cells there was no way to
    std::set<s32> mNoWay;
};

} // namespace BotAe

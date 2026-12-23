#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"

namespace Bot {

// A lever pulled to set its drills on the Slogs the map has put to sleep under them, and pulled again once those
// are dead (Domain: eDrillSlogs)
class DrillSlogsTask final : public Task
{
public:
    explicit DrillSlogsTask(u32 lever)
        : mLever(lever)
    {
    }
    ~DrillSlogsTask() override;
    std::string Name() const override
    {
        return "Drill the Slogs with #" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    // 0: the lever on, 1: until the Slogs are dead, 2: the lever off
    s32 mPhase = 0;
    s32 mWaited = 0;
    std::unique_ptr<UseTask> mUse;
};

} // namespace Bot

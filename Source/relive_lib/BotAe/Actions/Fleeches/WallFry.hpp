#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them: the Fleeches under a lever's electric wall that only flashes (Domain::WallFleeches, eWallFry): the
// gate beyond them opened, back over the top to the lever with them after him, and the lever pulled as each comes
// through the wall; again for the stragglers, shown where he is from beyond the wall. Done once they are all dead and
// the gates the foot switch's clocks open are open.
class WallFryTask final : public Task
{
public:
    explicit WallFryTask(u32 lever)
        : mLever(lever)
    {
    }
    ~WallFryTask() override;
    std::string Name() const override
    {
        return "Fry the Fleeches with Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The frames from the press to the wall's flash (measured: the lever's switch is set on the 12th or 13th)
    static constexpr s32 kFlashLead = 13;

private:
    u32 mLever;
    // 0 the gate beyond them, 1 back to the lever, 2 there, pulled as they come through the wall, 3 out beyond the
    // wall to be seen by stragglers, 4 there until one comes, 5 until the clocks' gates are open
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mIdle = 0;
    s32 mPulls = 0;
    s32 mLures = 0;
    bool mFound = false;
    Domain::WallFry mFry;
    // Where the Fleeches were the frame before (how fast each comes)
    std::vector<RockAt> mLast;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

} // namespace BotAe

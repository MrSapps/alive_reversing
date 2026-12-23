#pragma once
#include "../TaskBase.hpp"
#include "../Mudokons/Recruit.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them, the Brewery: Domain::FleechDrops (eFleechDrop): the Mudokons of the portal's floor brought by its gate,
// the lever pulled from off the trap door and chanted for at once, until they are all in; then the lever pulled as each
// Fleech comes onto the trap door after him, and once more with them all down by the portal, until the gate is shut on them
class FleechDropTask final : public Task
{
public:
    explicit FleechDropTask(u32 lever)
        : mLever(lever)
    {
    }
    ~FleechDropTask() override;
    std::string Name() const override
    {
        return "Drop the Fleeches of Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    // 0 the Mudokons fetched, 1 led to the gate, 2 the lever, 3 the chant, 4 the Fleeches dropped
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mLeads = 0;
    s32 mFetches = 0;
    s32 mChants = 0;
    s32 mPulls = 0;
    s32 mLastPull = -1000;
    s32 mShut = 0;
    bool mAtMud = false;
    bool mFound = false;
    Domain::FleechDrop mDrop;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<RecruitTask> mRecruit;
};

} // namespace BotAe

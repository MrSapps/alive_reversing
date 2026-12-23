#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving Mudokons: Mudokons under a drill at work, which will come down on them before he can get them out the
// usual way, told from a side with nothing in the way to step out from under it, and to wait there. Necrum's path 2,
// Secret 11: "as soon as you enter the screen, the bone drill starts dropping ... Say 'All o' ya' and 'Follow me' to
// make the Mudokons take one step to the right, then 'Wait'" (from the ledge right of the well at 2137..2237,1700).
class DrillOffTask final : public Task
{
public:
    explicit DrillOffTask(u32 drill)
        : mDrill(drill)
    {
    }
    ~DrillOffTask() override;
    std::string Name() const override
    {
        return "Mudokons out from under Drill#" + std::to_string(mDrill);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The drill on Abe's screen that has Mudokons under it it is about to come down on (within `frames`), or 0
    static u32 Wanted(const Bot& bot, s32 frames);

private:
    u32 mDrill;
    // -1 left, 1 right, 0 not chosen yet
    s32 mSide = 0;
    s32 mRounds = 0;
    s32 mGoes = 0;
    // How far past the drill's edge on that side the way is clear for them
    s32 mReach = 0;
    s32 mSaid = 0;
    bool mFollowed = false;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe

#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO, saving them: floors swapped with a Slig that comes after him (Domain::SwapSpotOf). To a run's length short of the
// take-off of the running jump mEdge, the jump, which catches the hoist under the end of the Slig's ledge, and hung there for
// as long as the Slig is seen on its ledge. Seen lower than the ledge (falling off its end, or down), up at once: it turns to
// him where it lands and shoots him hung over its floor some 44 frames on (measured). Done stood on the ledge with the Slig
// down. What it is told by is where the Slig is, each frame; nothing is counted but the wait it gives up after.
class SwapFloorsTask final : public Task
{
public:
    // way: the task that takes him to StartOf first, if not the plain way there
    SwapFloorsTask(u32 slig, s32 edge, std::unique_ptr<Task> way = nullptr)
        : mSlig(slig)
        , mEdge(edge)
        , mWay(std::move(way))
    {
    }
    u32 Slig() const
    {
        return mSlig;
    }
    // The cell the run at the hoist starts from: a full run short of the jump's take-off, or as far back as its floor goes
    static s32 StartOf(const NavGraph& nav, s32 edge);
    ~SwapFloorsTask() override;
    std::string Name() const override
    {
        return "Swap floors with Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The longest he hangs with the Slig still up on its ledge
    static constexpr s32 kHangFrames = 1200;

private:
    u32 mSlig;
    s32 mEdge;
    std::unique_ptr<Task> mWay;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
    s32 mJumps = 0;
    s32 mUps = 0;
    bool mHung = false;
};

} // namespace BotAe

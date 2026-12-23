#pragma once
#include "../TaskBase.hpp"
#include "FeedSlogs.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Bones thrown away from a stretch of floor whose Slogs are out after him (Domain, StepKind::eFeedAway): two, if
// he has them, from a cell they can't get at him in; then down to the cell by the way onto the stretch, while they
// are at the first; and there until the first is gone and they turn to the second. A Slog finds a bone on the screen
// shown only (Slog::FindBone), and the way on leaves this screen: what he has for it is the bone they are at as he
// goes, so he goes as they start on the last one.
class FeedAwayTask final : public Task
{
public:
    FeedAwayTask(s32 x1, s32 x2, s32 floorY, s32 stand, u32 aim, s32 waitAt)
        : mX1(x1)
        , mX2(x2)
        , mFloorY(floorY)
        , mStand(stand)
        , mAim(aim)
        , mWaitAt(waitAt)
    {
    }
    ~FeedAwayTask() override;
    std::string Name() const override
    {
        return "Throw bones away from the Slogs";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 Lying(const Bot& bot) const;
    s32 mX1;
    s32 mX2;
    s32 mFloorY;
    s32 mStand;
    u32 mAim;
    s32 mWaitAt;
    std::unique_ptr<FeedSlogsTask> mThrow;
    std::unique_ptr<GoToTask> mGo;
    s32 mThrown = 0;
    s32 mWanted = 0;
    s32 mWaits = 0;
};

} // namespace BotAe

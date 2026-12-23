#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Something Fleeches guard, used while they are away: he shows himself, has them follow him to the foot of a hoist
// and goes back to the thing by another way (Domain::LureFleeches). From the last place to turn back at, where
// they are by then decides whether he goes on.
class FleechLureTask final : public Task
{
public:
    FleechLureTask(u32 entity, s32 value)
        : mEntity(entity)
        , mValue(value)
    {
    }
    ~FleechLureTask() override;
    std::string Name() const override
    {
        return "Lead the Fleeches off";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    void Keep(Bot& bot, const std::set<s32>& edges);

    u32 mEntity;
    s32 mValue;
    // 0 the way is worked out, 1 to where they are led to, 2 towards them until they come, 3 back there, 4 to the
    // last place to turn back at, 5 the thing is used, 6 out of their reach
    s32 mPhase = 0;
    Domain::FleechLure mLure;
    s32 mTarget = -1;
    // The side of the thing it is used from (-1 its left)
    s32 mSide = -1;
    std::size_t mOutAt = 0;
    s32 mWaits = 0;
    s32 mTries = 0;
    u32 mLedAt = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    Bot* mKept = nullptr;
};

} // namespace BotAe

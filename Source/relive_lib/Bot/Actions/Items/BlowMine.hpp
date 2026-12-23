#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// Throw rocks at a mine until it goes off: from one place after another, keeping what missed and what killed
class BlowMineTask final : public Task
{
public:
    // from: a cell of the stretch of floor the plan throws from (its region), or -1 for where Abe is
    // kind: AO, the throw from that very cell (from) that sets off others of its group with it (Domain's MineGroupThrows),
    // or -1
    // also: with kind, the switches of the other mines of the group the plan has it take (DomainStep::mAlso)
    explicit BlowMineTask(u32 mine, s32 from = -1, s32 kind = -1, std::vector<s32> also = {})
        : mMine(mine)
        , mFrom(from)
        , mKind(kind)
        , mAlso(std::move(also))
    {
    }
    ~BlowMineTask() override;
    std::string Name() const override
    {
        return "Blow up mine #" + std::to_string(mMine);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // What to hold with the throw button for a kind of throw, facing left or right
    static u32 AimBits(ThrowSpot::Kind kind, bool facingLeft);

    // Mines still there
    static s32 LiveMines(const World& world);

private:
    s32 mLost = 0;
    s32 mLiveBefore = 0;
    u32 mMine;
    s32 mFrom = -1;
    s32 mKind = -1;
    std::vector<s32> mAlso;
    // AO, the throw at a group: taken back for taking only some of it, and his rocks as it left his hand (to tell whether
    // it was taken back)
    bool mGroupTakenBack = false;
    s32 mRocksAtThrow = 0;
    // (and the switches of the mines there as it left his hand)
    std::vector<s32> mLiveAtThrow;
    // AO: the Slogs about as it left his hand
    s32 mSlogsAtThrow = 0;
    std::unique_ptr<GoToTask> mGo;
    // Cells that couldn't be got to
    std::vector<s32> mNoWay;
    s32 mGoNode = -1;
    // 0 getting set, 1 the rock is in his hand, 2 thrown
    s32 mPhase = 0;
    s32 mWait = 0;
    s32 mSettle = 0;
    s32 mThrows = 0;
    // AO: chants at a bird portal by the mine, opened before the blast scares its doves off
    s32 mPortalChants = 0;
};

} // namespace Bot

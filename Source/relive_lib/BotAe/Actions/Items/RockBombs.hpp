#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class RockBombsTask final : public Task
{
public:
    RockBombsTask(s32 node, std::vector<u32> bombs)
        : mNode(node)
        , mBombs(std::move(bombs))
    {
    }
    ~RockBombsTask() override;
    std::string Name() const override
    {
        return "Rocks at the flying mines from cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The throw (a ThrowSpot::Kind) from where he stands, facing that way, whose rock meets a mine: -1 for none now
    static s32 ThrowNow(const Bot& bot, bool faceLeft, s32* hitX = nullptr, s32* hitY = nullptr);
    // The frames from the second press to the rock out of the hand
    static const s32 kRelease = 6;
    // How far off him (along and up, added) where the rock meets a mine has to be: its air blast and those it sets off.
    // (The Stock Yards' way back, path 4: met 146 off at 4559,148 from 4461,221 he died every time; 200 off at 4598,259
    // it was fine.)
    static const s32 kBlastClear = World::kBombClear + 60;

private:
    s32 GoneCount(const World& world) const;
    s32 mNode = -1;
    std::vector<u32> mBombs;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting set, 1 the rock in his hand and waiting for the moment, 2 thrown
    s32 mPhase = 0;
    s32 mKind = 0;
    s32 mWait = 0;
    s32 mGoes = 0;
    s32 mMisses = 0;
    // (AO: holds of the rock with no throw that meets one)
    s32 mNoChance = 0;
    s32 mGoneBefore = 0;
    s32 mSettle = 0;
};

} // namespace BotAe

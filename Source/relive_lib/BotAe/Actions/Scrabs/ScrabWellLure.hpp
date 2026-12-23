#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO: a Scrab on the way that sees him as he comes onto its floor, led away from it to a well behind him that throws
// him back past it, and from where that puts him down at a run to the first place past its floor it can't get at him.
// The Scrabanian Temple's path 4: "Run all the way back to the first room and jump into the well. When you land,
// start running back to the right". It follows him off its screen and over the gap it jumps, to the well at 415 that
// puts him down at 615, ahead of it.
class ScrabWellLureTask final : public Task
{
public:
    struct Lure final
    {
        u32 mScrab = 0;
        // Where on its floor it sees him, the well (its edge) and the place past it
        s32 mEntry = -1;
        s32 mWell = -1;
        s32 mRefuge = -1;
        // Where the way was to, gone on to from there
        s32 mTo = -1;
        // A dash from a Scrab seen to jump gaps after him (Bot::ScrabJumps), on his way's floor
        bool mJumper = false;
        // ... from one that strikes at once (no waiting before it does)
        bool mFast = false;
        // ... whose refuge is up a hoist just over the screen's edge that he turns for: onto that screen standing
        bool mLetGo = false;
        // The ways back to the well and on from where it puts him, edge by edge
        std::set<s32> mBack;
        std::set<s32> mOn;
    };
    explicit ScrabWellLureTask(Lure lure)
        : mLure(std::move(lure))
    {
    }
    ~ScrabWellLureTask() override;
    std::string Name() const override
    {
        return "Lead the Scrab away to the well and back past it";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Out to where it sees him: stopped as soon as he is on its screen
    bool CutsIn(Bot& bot) override;
    // One for the way to `to`, if the way passes a Scrab that sees him and there is such a well
    static bool Find(const Bot& bot, s32 to, Lure& lure);
    // AO: no well, a dash: a Scrab on a ledge over the way that comes down after him as he goes by, and a place on the
    // way past it that it can't get at, run to without a stop (mWell -1)
    static bool FindDash(const Bot& bot, s32 to, Lure& lure);

private:
    Lure mLure;
    // 0 out to where it sees him, 1 till it comes, 2 back to the well, 3 into it, 4 on past it, 5 on to where the way was to
    s32 mPhase = 0;
    s32 mWaits = 0;
    // Frames stood at a dash's refuge
    s32 mRested = 0;
    Bot* mKept = nullptr;
    // Told to let go while the camera changes (Lure::mLetGo), till the refuge
    Bot* mLetGoBot = nullptr;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe

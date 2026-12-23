#pragma once
#include "../TaskBase.hpp"
#include "Recruit.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Wheels that only count turned together: Mudokons are brought along, stop at the wheels on the way to Abe's, are
// told to work, and Abe turns the last one
class WorkTogetherTask final : public Task
{
public:
    explicit WorkTogetherTask(u32 logicId)
        : mLogic(logicId)
    {
    }
    std::string Name() const override
    {
        return "Work together for SwitchLogic#" + std::to_string(mLogic);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLogic;
    Team mTeam;
    bool mPlanned = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<RecruitTask> mRecruit;
    u32 mRecruiting = 0;
    s32 mRecruits = 0;
    s32 mStage = 0;
    s32 mWaits = 0;
    s32 mStill = 0;
    s32 mLastSum = 0;
    s32 mRounds = 0;
    s32 mTurns = 0;
    u32 mMine = 0;
    bool mSaidWork = false;
    // Levers: a Mudokon is led to the cell its lever is pulled from and told to wait there; then Abe's own, with
    // "Work" said as he pulls
    TaskStep Levers(Bot& bot, const std::string& lastFailed);
    std::unique_ptr<Task> mUse;
    s32 mLeverStage = 0;
    s32 mPlaceWaits = 0;
    s32 mLastMudX = 0;
public:
    // Planned from below (Team::mBelow): it keeps him out of the flying Sligs' sight itself
    bool MindsFliers() const
    {
        return mPlanned && mTeam.mBelow;
    }

private:
    // From below (Team::mBelow): the Mudokons dropped onto the wheels' floor one at a time, and each sent to a wheel
    // from the floor under it. What is done is read from where they are each time (the plan may start it over).
    TaskStep FromBelow(Bot& bot, const std::string& lastFailed);
    // Hello until it listens, then word (a word at most every so often)
    TaskStep BelowTalk(Bot& bot, const Entity& mud, u32 word, const char* what);
    // All o' ya, then word (to all of them on his screen)
    TaskStep GroupSay(Bot& bot, u32 word, const char* what);
    bool mBelowAllYa = false;
    s32 mBelowSaidAt = -1000;
    // From the flying Sligs' rounds (Bot::Fliers), the frames from now to the first in [from, to] in which one would see
    // him at x, y (to + 1: none would; from: one is on that screen whose round isn't known)
    s32 BelowSeen(const Bot& bot, s32 x, s32 y, s32 from, s32 to) const;
    std::string BelowFliersNote(const Bot& bot) const;
    // Where he was when he went to hide, and what is to be clear of them from there to go back
    s32 mBelowBack = -1;
    bool mBelowBanned = false;
    u32 mBelowMud = 0;
    s32 mBelowLastX = 0;
    s32 mBelowStill = 0;
    s32 mBelowSince = 1000;
    s32 mBelowPulled = 1000;
    s32 mBelowTalks = 0;
    s32 mBelowWaits = 0;
    s32 mBelowFrames = 0;
    s32 mBelowGoes = 0;
    s32 mBelowLeads = 0;
    bool mBelowHiding = false;
    s32 mBelowAway = 0;
    s32 mBelowHides = 0;
    s32 mBelowWaitsHidden = 0;
    // (the frame until which the way he is going was seen to be clear of them)
    s32 mBelowGoUntil = -1;
    // (each Mudokon's x as last seen, and for how many calls it has been there)
    std::map<u32, std::pair<s32, s32>> mBelowStillAt;
};

} // namespace BotAe

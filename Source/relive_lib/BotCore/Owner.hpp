#pragma once

#include "../Bot/Profile.hpp"
#include "Runner.hpp"
#include <memory>
#include <set>

// The handover with the old bot. One owner per path, chosen at the path change from the profile's list (core=<level>/<path>[>dest]); the two
// share only the game and the checkpoint (each reads the world afresh on entry). The old bot names the exit until a level is moved: the core
// takes "everyone here, then that exit" as its goals. Nothing of one is seen by the other.
// May know: Bot::Profile (the list), Runner.
namespace BotCore {

class Owner final
{
public:
    explicit Owner(AskPort& port, Runner::Finder find = FindAll) : mPort(port), mFind(find) {}
    // Whether the core plays this path, and the path its exit leads to (-1: not named): from the profile's list
    // An entry is <level>/<path>[>dest][+<mudokon id>]: with an id the goal is that one Mudokon alone (for measuring one action), no exit
    // An entry <level>/<path>~<id>:<n> measures one held Slig: take it over and walk it n cells along its floor (n 0: take it over and leave it)
    static bool Takes(const Bot::Profile& profile, const std::string& levelName, s32 path, s32& destPath, u32& onlyMud, u32& sligId, s32& sligCells);
    // At the path change: the goals are everyone of the path, then the exit to destPath
    void Enter(const View& view, s32 destPath, bool savesMudokons, u32 onlyMud, u32 sligId = 0, s32 sligCells = 0);
    // One turn while the core owns the path
    Turn Step(const View& view);
    const Runner& TheRunner() const
    {
        return *mRunner;
    }
    // The run of the goals ended with some parked: the core's own report ends the run (the old bot does not go on from there)
    bool EndedWithParked() const
    {
        return mOneAtATime && !mParked.empty();
    }
    bool Active() const
    {
        return mRunner != nullptr;
    }
    std::string Report(const View& view) const;

private:
    // One goal at a time (OwnerGoals.cpp): each open Mudokon has its own plan; the cheapest that has one is kept until it is done or proven impossible from
    // here. A goal that is stuck is parked with its reason and tried again once after another goal was reached (the world changed). The run ends
    // when only parked goals are left; the exit is a goal of its own, taken only when everyone is rescued.
    struct Parked final
    {
        u32 mMud = 0;
        std::string mReason;
        bool mCalmBroke = false; // a Slig that noticed him was in the way of it: it may go better in a hurry
        Facts mWorld; // the world's facts (not where Abe stands) when it was parked: it is tried again when they are other
    };
    Turn StepGoals(const View& view);
    bool NextGoal(const View& view);
    bool ChooseGoal(const View& view);
    bool HurryWithTheParked();
    std::set<u32> mHurried; // the goals tried in a hurry (Runner::SetHurry): each once
    s32 mOpen = 0;          // Mudokons not rescued yet, as last seen on this path
    bool Eligible(u32 mud, const View& view) const;
    static Facts WorldOf(const View& view);
    std::vector<u32> OpenMudokons(const View& view) const;
    void Park(u32 mud, const std::string& reason, const View& view);
    AskPort& mPort;
    Runner::Finder mFind;
    std::unique_ptr<Runner> mRunner;
    Offers mOffers;
    bool mOneAtATime = false;
    s32 mExit = -1;          // the exit's index (-1: none named)
    u32 mCurrent = 0;        // the Mudokon of the goal in hand (0: none, or the exit)
    bool mExitGoal = false;  // the goal in hand is the exit
    s32 mReached = 0;        // goals reached so far (the world's epoch)
    s32 mKilledAtStart = 0;  // the kills when the path began: more is the end of the run, not a parked goal
    s32 mTotal = 0;          // Mudokons of the path when it began
    std::vector<Parked> mParked;
    // While a Slig is held its use is not left to the goal in hand: what stopped tries (a Slig alive) is worth killing with it before it is let go
    // (OwnerWorth.cpp). The goals so found are taken, cheapest first, whenever a plan holds the Slig throughout; one that fails is not tried again in the same world.
    struct Failed final
    {
        Fact mFact;
        Facts mWorld;
    };
    void NoteWorth(const View& view);
public:
    // A goal to do with a held Slig before it is let go (found from the nevers' stoppers; a test may name it)
    void AddWorth(const Fact& fact);
private:
    void LookAtHeld(const View& view);
    bool PauseForWorth(const View& view) const;
    bool TakeWorth(const View& view);
    Facts mWorth;
    std::vector<Failed> mWorthFailed;
    u32 mHeld = 0;          // the Slig held at the last look
    bool mCheckWorth = false;
    bool mSubGoal = false;  // the goal in hand is one of mWorth
    Fact mSubFact;
};

} // namespace BotCore

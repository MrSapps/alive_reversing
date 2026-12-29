#pragma once

#include "Runner.hpp"
#include "Rounds.hpp"
#include "Script.hpp"
#include <memory>
#include <optional>
#include <set>

// The handover with the old bot. One owner per path, chosen at the path change from the profile's list (core=<level>/<path>[>dest]); the two
// share only the game and the checkpoint (each reads the world afresh on entry). The old bot names the exit until a level is moved: the core
// takes "everyone here, then that exit" as its goals. Nothing of one is seen by the other.
// May know: Runner.
namespace BotCore {

class Owner final
{
public:
    explicit Owner(AskPort& port, Runner::Finder find = FindAll) : mPort(port), mFind(find) {}
    // At the path change: the goals are everyone of the path, then the exit to that path of that level (-1: this one)
    // (order: which of several exits to it is tried first, none: as the map has them)
    using ExitOrder = std::function<std::vector<s32>(std::vector<s32>)>;
    void Enter(const WorldView& view, s32 destLevel, s32 destPath, bool savesMudokons, u32 onlyMud, const ExitOrder& order = nullptr);
    // The goals favoured on this path, the first first (Order.hpp); before Enter
    void SetOrder(const std::vector<Order::Wish>& order);
    // One turn while the core owns the path
    Turn Step(const WorldView& view);
    void ForgetNoLines() { mRunner ? mRunner->ForgetNoLines() : void(); }
    const Runner& TheRunner() const
    {
        return *mRunner;
    }
    // The ways out that lead into a path only who rides can cross (LeadsOn::OnlyRiddenBeyond); after Enter
    void SetOnlyRiddenBeyond(std::vector<s32> exits);
    // What a way back left owed (WayBack): every Runner of the path has it as a never; before Enter
    void Owe(const std::vector<Never>& owed) { mOwed = owed; }
    // The living creatures that ended tries of the Runners that were stuck since a goal was last reached, the one in hand too. With things: whatever did, a bomb or a mine too
    std::vector<Never::Stopper> StoppedBy(const WorldView& view, bool things = false);
    // What became of the path: everything it cost, every line of the script, what is left
    std::string Report(s32 rescued, s32 killed) const;

private:
    // One goal at a time (OwnerGoals.cpp): each open Mudokon has its own plan; the cheapest that has one is kept until it is done or proven impossible from
    // here. A goal that is stuck is parked with its reason and tried again once after another goal was reached (the world changed). The run ends
    // when only parked goals are left; the exit is a goal of its own, taken only when everyone is rescued. What the path's order names is taken first.
    struct Parked final
    {
        Goal mGoal;
        std::string mReason;
        Facts mWorld; // the world's facts (not where Abe stands) when it was parked: it is tried again when they are other
    };
    Turn StepGoals(const WorldView& view);
    bool NextGoal(const WorldView& view);
    bool ChooseGoal(const WorldView& view);
    s32 mOpen = 0;          // Mudokons not rescued yet, as last seen on this path
    bool Eligible(const Goal& goal, const WorldView& view) const;
    static Facts WorldOf(const WorldView& view);
    static Facts OpenMudokons(const WorldView& view);
    Facts Wanted(const WorldView& view) const;
    bool OnTheWayOut() const { return mExitGoal && mSaves && mOpen == 0; } // everyone is saved: a Slig he holds is worth nothing more
    bool NextExit(const WorldView& view);
    static bool IsRidden(const WorldView& view, s32 exit); // the way out of who rides
    bool mCameOnFoot = true; // he was in no well when the path began (a well throws him to where no way out need be)
    bool mAskedHowHeCame = false;
    bool LeavesTheBeast(const WorldView& view) const;
    // That way out is walked through into a path only who rides can cross and that gives no beast, a beast lives here and another way out is ridden: on foot it leads nowhere
    bool LeadsNowhereOnFoot(const WorldView& view, s32 exit) const;
    std::vector<s32> mOnlyRiddenBeyond; // the ways out into such a path (LeadsOn::OnlyRiddenBeyond)
    bool mRidesOnceMore = false; // the ridden way out that was given up has been asked again: once, while he is in the path
    s32 mCameInBy = -1; // the way out he walked in by: beyond it is where he has just been, so it is the last one asked
    bool GoOnFromStuck(const WorldView& view);
    void Park(const Goal& goal, const std::string& reason, const WorldView& view);
    void Unpark(const std::function<bool(const Goal&)>& done);
    static s32 FramesTo(const WorldView& view, const Fact& goal);
    static s32 FarOff(const WorldView& view, const Goal& goal); // the same as a price
    void TryEverythingAgain(const WorldView& view, bool elsewhere);
    void Begin(const WorldView& view, const Fact& goal, const Runner::Finder& find, bool learned);
    Script mScript;
    Runner::Finder FindFor(const Goal& goal) const;
    AskPort& mPort;
    Runner::Finder mFind;
    std::unique_ptr<Runner> mRunner;
    u32 mBegunIn = 0; // the frame it began in
    PossibleActions mOffers;
    bool mOneAtATime = false;
    std::vector<s32> mExits; // the exits that lead on, by their index: those not tried yet
    std::vector<s32> mWaysOut; // all of them: from another place each is another matter
    std::optional<Goal> mCurrent; // the goal in hand (none: or it is the exit, or one with a held Slig)
    bool mExitGoal = false;  // the goal in hand is the exit
    // Where he has stood on this path, the last one last, and where no plan was left (OwnerElsewhere.cpp)
    void NoteWhereHeStands(const WorldView& view);
    bool StandElsewhere(const WorldView& view);
    std::vector<Never> mOwed;
    std::vector<Never::Stopper> mStoppedBy;
    std::vector<Cell> mStood;
    std::vector<Cell> mUsedUp; // no plan was left there, or he has been sent back to it already
    bool mElsewhere = false; // he is on his way back to one of them
    Cell mGivenUpIn = -1;    // from there
    std::vector<Cell> mWaysOutFailedIn; // where a way out was given up since all of them were last tried
    bool mLookedBack = false; // at the way out he has gone for those left behind once more
    bool WantsToLookBack(const WorldView& view) const;
    std::set<u32> mTakenToArm; // the Sligs he has gone for to clear the way to those left behind, since one was last saved
    bool ArmsHimself(const WorldView& view);
    bool mSaves = true;      // the Mudokons are wanted too, not only the way out
    s32 mKilledAtStart = 0;  // the kills when the path began: more is the end of the run, not a parked goal
    s32 mTotal = 0;          // Mudokons of the path when it began
    std::vector<Parked> mParked;
    std::map<Goal, s32> mTimesParked; // how often a goal was put off since the last one was reached
    std::map<Goal, s32> mNearestGivenUp; // the frames of the map's way to the Mudokon where it was put off from nearest by (none: there was no way yet)
    Counts mSpent;           // by the Runners of the goals before this one
    s32 mByItself = 0;       // Mudokons that came through with another's chant: reached, by no goal of their own
    s32 mPutOff = 0;         // how often a goal was parked
    // While a Slig is held its use is not left to the goal in hand: what stopped tries (a Slig alive) is worth killing with it before it is let go
    // (OwnerWorth.cpp). The goals so found are taken, cheapest first, whenever a plan holds the Slig throughout; one that fails is not tried again in the same world.
    struct Failed final
    {
        Fact mFact;
        Facts mWorld;
    };
    void NoteWorth(const WorldView& view);
public:
    // A goal to do with a held Slig before it is let go (found from the nevers' stoppers; a test may name it)
    void AddWorth(const Fact& fact);
    static Facts OnTheWayTo(const WorldView& view, Place place, Cell from = -1);
    // The place in that list of the way out that comes first (public for the unit tests)
    // cameInBy: the one he walked in by (-1: none)
    static std::size_t FirstOf(const WorldView& view, const std::vector<s32>& exits, s32 cameInBy = -1);
    // He is on his way to that one on foot, the beast is here, and one of those that are left he takes on it
    static bool RidesInstead(const WorldView& view, s32 exit, const std::vector<s32>& left);
    // Of those ways out the one he walked in by: a walked-through one on the screen he stands on, on a floor he can walk to it on (-1: none).
    // Asked once, in the first cell he stands in on the path (public for the unit tests; OwnerElsewhere.cpp)
    static s32 CameInBy(const WorldView& view, const std::vector<s32>& exits);
private:
    void LookAtHeld(const WorldView& view);
    void NoteWorthOnTheWay(const WorldView& view);
    bool PauseForWorth(const WorldView& view) const;
    // On the way out: a Mudokon that was given up from further off and is much nearer now (null: none)
    const Parked* NearerNow(const WorldView& view) const;
    void TurnBackFor(const Parked& parked);
    // Before he leaves he takes what the path gives to throw, when he has nothing (OwnerFillUp.cpp)
    bool FillsUpFirst(const WorldView& view) const;
    void PutOffTheWayOut(const WorldView& view);
    std::size_t mTargetsWhenFilled = static_cast<std::size_t>(-1); // so many things to throw at were there when he last did (none yet: more than any)
    bool TakeWorth(const WorldView& view);
    bool AfterTheSubGoal(const WorldView& view, Turn turn);
    Facts mWorth;
    std::vector<Failed> mWorthFailed;
    u32 mHeld = 0;          // the Slig held at the last look
    std::optional<Goal> mTakenFor; // the goal it was taken over for, while a kennel is dealt with first
    bool mCheckWorth = false;
    s32 mExit = -1;         // the way out in hand
    bool mLookedAside = false; // a goal of a held Slig came before the one in hand
    bool mSubGoal = false;  // the goal in hand is one of mWorth
    Fact mSubFact;
    Rounds mRounds; // (the path's: a new goal does not forget them)
};

} // namespace BotCore

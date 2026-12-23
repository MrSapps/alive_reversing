#pragma once

#include "../../Types.hpp"
#include "../Action.hpp" // (the planner's StepKind and FailWhy)
#include "../Pilot.hpp"
#include "../World/WorldView.hpp"
#include "Facts.hpp"
#include "../Ask/AskDoor.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

// One action = one small file. An action says what it needs, what it changes and which button does it; walking there, standing him
// up, turning him, asking whether it is safe, playing the button, seeing that the change happened and giving up are written once,
// in SimpleAction.
namespace Bot {

class Bot;
class GoToTask;
class Task;

// One thing Abe does: press a button, walk to a place, jump (today's Prim)
using AbeInput = Prim;

// What an action gives back for one step of the game
struct Step final
{
    enum class Kind : u8
    {
        ePlay,
        eDone,
        eFailed,
    };
    Kind mKind = Kind::eDone;
    AbeInput mMove;
    FailWhy mWhy = FailWhy::eOther;
    std::string mText; // for the log
    u32 mFlags = 0;    // FailFlag bits

    static Step Play(const AbeInput& move);
    static Step Done();
    static Step Failed(FailWhy why, const std::string& text, u32 flags = 0);
    bool IsPlay() const;
    bool IsDone() const;
};

// Whether the game lets the move be played now
enum class Window : u8
{
    eNow,
    eAsking, // the question is out: wait
    eNever,  // no way: the planner looks for another
};

// A timing rule carried over from an old task, unchanged, in the action's own <Name>When.cpp: it says whether the input may be played now.
// The Oracle will answer for the action in its place, and the file goes.
using WhenRule = Window (*)(const WorldView&);

// A walk to a cell that is under way. It is the action's own, so that a step can be asked again from anywhere. Copied, it starts anew.
class Walk final
{
public:
    Walk();
    Walk(const Walk&);
    Walk& operator=(const Walk&) = delete;
    ~Walk();
    // A walk was begun and has not ended
    bool UnderWay() const;
    // Leave off a walk that is under way
    void Forget();
    // He is on the cell and the walk to it is over, with what it does there once he has come (a hoist's end, a stand). Ask this, never
    // just whether he is on the cell: he is on it before the walk is over.
    bool HasArrivedAt(const WorldView& world, Cell cell) const;

private:
    friend class ActionContext;
    std::unique_ptr<GoToTask> mGo;
};

// Using a thing (today's UseTask) that is under way: the action's own, so that a step can be asked again from anywhere. Copied, it starts anew.
class UseInProgress final
{
public:
    UseInProgress();
    UseInProgress(const UseInProgress&);
    UseInProgress& operator=(const UseInProgress&) = delete;
    ~UseInProgress();
    // Leave off a use that is under way
    void Forget();

private:
    friend class ActionContext;
    std::unique_ptr<Task> mUse;
};

// What an action may use in one step: the world, the walk, and the one door for "is it safe now"
class ActionContext final
{
public:
    ActionContext(Bot& bot, const std::string& lastFailed);
    const WorldView& World() const;
    // One step of the walk to the cell of `needs`. Done: he is there. standFrames: how long he stands there once (0: not known).
    // beginsClean: the first step of a walk just begun is asked without the failure of the move before
    Step WalkTo(Walk& walk, const Facts& needs, s32 standFrames, bool beginsClean = false);
    // May this move be played now? The action's carried rule says, where it has one. Else the game itself, where the action asks it
    // (door: its question, answered by the Oracle). Else yes: what could get at him was the planner's question.
    Window WhenSafe(const AbeInput& move, const Facts& changes, WhenRule carried, AskDoor* door = nullptr);
    // One step of a walk to the first cell that `isGoal` takes. Done: he has got to one; a failure carries the walk's own.
    // name: what the walk is called in the log
    Step WalkToAnyCell(Walk& walk, const std::function<bool(Cell)>& isGoal, const std::string& name = "GoTo node");
    // The same, at a run where the way allows it. (A name of its own: as an overload with a bool it caught every call that gave a
    // text for the name, as a text turns into a bool before it turns into a std::string.)
    Step HurryToAnyCell(Walk& walk, const std::function<bool(Cell)>& isGoal);
    // For an action that reacts to what it sees once there: walks to the cell, doing nothing where he stands on it already.
    // Done: he is on the cell; a walk that ends elsewhere fails with notThere.
    Step WalkToCell(Walk& walk, Cell cell, const std::string& notThere);
    // The frames he stands where he goes for, that the floor's Sligs are to leave him unseen for (0: none)
    void SetGoalStandFrames(s32 frames);
    // One step of using the thing until its switch has the value `want` (the value is used the first time it is asked).
    Step Use(UseInProgress& use, u32 thing, s32 want);
    // A line in the bot's log
    void Log(const std::string& text);
    // For the next `frames` frames the Slog's flight reflex is held off (0: not any longer): a run past a Slog must not turn back
    void HoldOffSlogFlight(u32 frames);

private:
    Bot& mBot;
    WorldView mWorld;
    const std::string& mLastFailed;
};

class Action
{
public:
    virtual ~Action() = default;
    virtual std::string Name() const = 0; // for the log
    virtual Step Next(ActionContext& context) = 0;
    // True while the action is using up a power he has by chanting from the cell `abeCell` where he stands (the zap reflex then does not
    // start another chant). An action that does not chant leaves it.
    virtual bool IsUsingUpAPower(Cell /*abeCell*/) const
    {
        return false;
    }
    // True when what the action waits for has come, so that the move he is in the middle of is stopped there and then and Next is asked
    // again at once (a bomb coming at him that is to be chanted at). Not for a wait: that is what the action does about it.
    virtual bool WantsTheMoveInProgressStopped(const WorldView& /*world*/)
    {
        return false;
    }
};

// An action that is: be there, do one thing, see the change. Each says its preconditions, expected result and the input to perform.
class SimpleAction : public Action
{
public:
    static constexpr s32 kMaxTries = 6;

    // What must be true before he can start. Walking there, standing up and turning are done for the action. (default: nothing)
    virtual Facts Preconditions(const WorldView& world) const;
    // What must be true afterwards. The planner picks the action for this, and it only counts as done when the game shows it.
    // (default: nothing, for an action the planner never picks and that is made where the planner knows what it wants)
    virtual Facts ExpectedResult(const WorldView& world) const;
    // What goes to the controls to make it happen.
    virtual AbeInput InputToPerform(const WorldView& world) const = 0;
    // The timing rule carried over from the old task, if the action has one (none: the default of ActionContext::WhenSafe)
    virtual WhenRule CarriedRule() const;
    // True where the action wants the game asked when it has no carried rule (default: no, the default of ActionContext::WhenSafe)
    virtual bool AsksTheGame() const;

    std::string Name() const final;
    Step Next(ActionContext& context) override;
    // What it is done to: the id of the thing (or the cell of the rock)
    u32 Subject() const;

protected:
    // name: what it is called; standFrames: how long he stands where he does it (0: not known)
    SimpleAction(const std::string& name, u32 subject, s32 standFrames = 0);
    s32 Tries() const;

private:
    // Walks him there, stands him up, turns him: the first of `needs` that is not so yet. Done: all are.
    Step Meet(ActionContext& context, const Facts& needs, const Facts& changes);

    std::string mName;
    u32 mSubject;
    s32 mStandFrames;
    s32 mTries = 0;
    AskDoor mDoor;
    bool mWalked = false;
    Walk mWalk;
};

// An action that is: be where it is done, then do the same input again and again until the result shows, and give up after so many.
// (waiting for something to come, calling until it answers, standing in a zone until it takes). Each says its preconditions, its
// expected result and the input to repeat.
class RepeatUntilItWorks : public Action
{
public:
    // What it is done to (the planner tells offers apart by it): the id of the thing, or its cell
    virtual u32 Subject() const = 0;
    // Where he must be (AbeIsAt): he walks there, and stands settled there, before the first input and whenever he is moved off.
    virtual Facts Preconditions(const WorldView& world) const = 0;
    // What must be true when it has worked. It is looked at before every step: it counts when the game shows it.
    virtual Facts ExpectedResult(const WorldView& world) const = 0;
    // What goes to the controls, each time.
    virtual AbeInput InputToRepeat(const WorldView& world) const = 0;
    // How many inputs he gives before giving up.
    virtual s32 InputsBeforeGivingUp() const = 0;
    // What the log says when it did not work, and when there is no way to where it is done from.
    virtual std::string WhatToSayWhenItDoesNotWork() const = 0;
    virtual std::string WhatToSayWhenThereIsNoWay() const;
    // A line for the log when the first input is about to be given (empty: none)
    virtual std::string WhatToSayWhenItBegins(const WorldView& world) const;

    Step Next(ActionContext& context) final;

private:
    Walk mWalk;
    s32 mInputsGiven = 0;
};

// One way to do an action, for the planner: what it needs, what it changes, and how to make it
struct PossibleAction final
{
    u32 mSubject = 0;
    Facts mNeeds;
    Facts mChanges;
    std::function<std::unique_ptr<Action>()> mMake;
};

// The list the planner chooses from
class PossibleActions final
{
public:
    explicit PossibleActions(const WorldView& world);
    // The arguments are the action class's constructor's
    template <class ActionClass, class... Arguments>
    void Add(Arguments&&... arguments)
    {
        const ActionClass action(std::forward<Arguments>(arguments)...);
        Add(action.Subject(), action.Preconditions(mWorld), action.ExpectedResult(mWorld), [action]()
            { return std::make_unique<ActionClass>(action); });
    }
    const std::vector<PossibleAction>& All() const;

private:
    void Add(u32 subject, const Facts& needs, const Facts& changes, std::function<std::unique_ptr<Action>()> make);

    const WorldView& mWorld;
    std::vector<PossibleAction> mList;
};

} // namespace Bot

#pragma once

#include "../Moves/Line.hpp"
#include "../World/WorldView.hpp"
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

// An action says what it needs, what it changes, which buttons, and where the level offers it. Nothing else: no frames, no pixels of
// safety, no "wait until", no retry. The Runner (Runner.hpp) plays any action the same way.
// May know: WorldView, Facts, Line. About 120 lines (Action.cpp: PossibleActions, the table, Cost, Text).
namespace BotCore {

static const s32 kTurnedAwayInVain = 3; // search: times one creature is fed or drawn off on a path for any need; after them only for an action that ends something
static const s32 kTurnedAwayMost = 6; // search: times one creature is fed or drawn off on a path; then only what ends it is planned
static const s32 kRoughCost = 100; // search: orders the plans only, until the frames of an action are taken from the map or its last try

class Action
{
public:
    virtual ~Action() = default;
    virtual Who WhoDoes() const = 0;                  // which body: Abe or a Slig he holds
    virtual Facts Preconditions() const = 0;
    virtual Facts ExpectedResult() const = 0;
    // Those of its changes that come by themselves after it, whatever he does then: not looked for at the line's end (the plan reckons with them)
    virtual Facts ComesLater() const { return {}; }
    // What it changes lasts only a while (he is unseen for some frames): in a plan it stands directly before the first step that does not hold without it (Plan::Make)
    virtual bool Lapses() const { return false; }
    virtual Lines InputToPerform(const WorldView& view) const = 0;     // the variants, cheapest first, from where he stands now; the game's answer picks one and a start
    // Its lines come from the view and the map alone and making them changes nothing: the Runner makes them once a view (LinesOnce.hpp)
    virtual bool LinesAreOfTheViewAlone() const { return false; }
    virtual s32 Cost(const Bot::NavGraph& map) const = 0; // frames from the map: it orders the search; no creature in reach of it
    virtual std::string Text() const = 0;             // for the log and the plan's name
    // What a try keeps true that is the action's own (Following, Holds). "No Mudokon dies" is not here: the Runner watches them in EVERY ask, tail included
    // How many variants of one way there are (a gait each): the variants of a way are next to each other
    virtual std::size_t GaitsPerWay() const
    {
        return 1;
    }
    // Facts that end what it keeps: once one is true the line has done what the keeps were for (the Mudokon the portal took is no longer with him,
    // and the portal that took him is gone)
    virtual Facts Ends(const WorldView& /*view*/) const
    {
        return {};
    }
    // What the action knows about its cells and ways from here (for the log: the first ask of each step, and when there is no line)
    virtual std::string WhyNoLine(const WorldView& /*view*/) const
    {
        return {};
    }
    // What it leaves when it is done, besides what it changes: the places he is no more in after a Go. They are false in the search's state after it.
    virtual Facts Leaves(const WorldView& /*view*/) const
    {
        return {};
    }
    // (from the view as it is when the ask is made: the birds of every portal that has them are the Go's to keep, whichever way it goes)
    virtual Facts Keeps(const WorldView& /*view*/) const
    {
        return {};
    }
    // The line itself ends the possession of the Slig it drives (Leave): that Slig dying in it is no failure of the try
    virtual bool EndsPossession() const
    {
        return false;
    }
    // What it starts may be the end of the Slig that does it (a lever that sets a bomb going where it stands): that Slig dying in it is no failure, the change is the proof
    virtual bool MayBeItsEnd() const { return EndsPossession(); }
    // The way of doing it an order may ask for (How::eAny: none of them, it goes with each)
    virtual How DoneBy() const
    {
        return How::eAny;
    }
    // Whether it works is a matter of the moment it begins (a lever pulled while a Slig is on the door): that every start misses alike is no fault of it
    virtual bool IsAMatterOfWhen() const
    {
        return false;
    }
    // Its line waits in itself for the moment it is about, each variant for another: it is asked from one start only
    virtual bool FindsItsMoment() const { return false; }
    // How far a no of all its variants goes: from elsewhere it may do
    enum class Tried : u8
    {
        eAll,   // where he stood does not matter, or what stopped it says so (Runner::StopsAreOfThisCell)
        eCell,  // it is the cell he stood in
        eFloor, // its variants tried the floor he is on from end to end
    };
    virtual Tried WhatItTries() const
    {
        return Tried::eAll;
    }
    // The Slig (its id) this action takes over: taking it ends its own calm (the game's Brain_Possessed), so it is not in the wish that the calm Sligs stay so
    virtual u32 TakesSlig() const
    {
        return 0;
    }
    // Every Slig about hears it (a blast), or it does him nothing to be seen (a ride in the car): that they do not know of him is no wish while it is done
    virtual bool IsHeard() const
    {
        return false;
    }
    // The cell of WhoDoes() when the line of this variant is done, for asking the next step of the plan from there before the line is played:
    // where he stands now unless the line moves him (a Go: its cell), or -1 when it is not known (a Lead: the Mudokon's way, an Exit: the level is left)
    virtual Cell EndCell(const WorldView& view, std::size_t /*variant*/) const
    {
        return view.CellOf(WhoDoes());
    }
    // The plan holds from the end of this line, so that its next action can be asked from there (not where the line leaves open what has come of it)
    virtual bool LeadsToTheNext(const WorldView&, std::size_t /*variant*/) const { return true; }
    // It ends where he waits for what comes: he has to be able to stay there (Widen::Stay)
    virtual bool WaitsThere() const
    {
        return false;
    }
    // It takes the last he has of something this path gives no more of: it is planned only where nothing else gets there
    virtual bool SpendsTheLast() const { return false; }
    // It makes room for what comes after it, and he stands where he stood: alone it is no way on from there
    virtual bool OnlyMakesRoom() const { return false; }
    // It is about what is where he is now (what lies there): a no to it holds on the screen it was said on, as a no to a way does
    virtual bool IsOfHisScreen() const
    {
        return false;
    }
    // Another action whose work it does as well (its text): done with this one, to do that one is to turn it back (WayOn)
    virtual std::string DoesAlso() const { return std::string(); }
    bool TakesHisFloorAway(const WorldView& view) const;
    // The creature (the number its nevers name it by) it only turns away, alive and at large (fed, drawn off): each time on a path makes that dearer (0: none)
    virtual u32 TurnsAway() const
    {
        return 0;
    }
    // The place the line ends in, for what moves Abe: where he is when it is done
    virtual bool Destination(Place& /*place*/) const
    {
        return false;
    }
};

// What the level offers right now: every action Find makes, filled by the actions' static Find functions (one table, in Action.cpp)
class PossibleActions final
{
public:
    template <class T, class... Args>
    void Add(Args&&... args)
    {
        mActions.push_back(std::make_unique<T>(std::forward<Args>(args)...));
    }
    template <class If>
    void DropIf(If what)
    {
        mActions.erase(std::remove_if(mActions.begin(), mActions.end(), [&what](const std::unique_ptr<Action>& a) { return what(*a); }), mActions.end());
    }
    // Without the actions of that text (what has no line from where he stands)
    void Drop(const std::string& text) { DropIf([&text](const Action& a) { return a.Text() == text; }); }
    // What takes the last he has of something is not offered, and that there was such is remembered
    void DropWhatSpendsTheLast()
    {
        const std::size_t before = mActions.size();
        DropIf([](const Action& a) { return a.SpendsTheLast(); });
        mDropped = mActions.size() < before;
    }
    bool HasDropped() const { return mDropped; }
    // Only the actions of that way, and those that go with each
    void KeepOnly(How how) { DropIf([how](const Action& a) { return a.DoneBy() != How::eAny && a.DoneBy() != how; }); }
    // Without the actions that let the held Slig go: what is planned to be done with it
    void DropEndsOfPossession() { DropIf([](const Action& a) { return a.EndsPossession(); }); }
    void DropWhatOnlyMakesRoom() { DropIf([](const Action& a) { return a.OnlyMakesRoom(); }); }
    // How often each creature has been turned away on this path: the price of doing it again doubles each time, and after kTurnedAwayMost it is no offer
    void SetTurnedAway(const std::map<u32, s32>& times) { mTurnedAway = times; }
    // The gates the map has said lie on an action's way (its text and their switch), and the value each is open at: with one open, no plan shuts it before that action
    using Gates = std::map<std::pair<std::string, s32>, s32>;
    void SetGates(const Gates& gates) { mGates = gates; }
    const std::vector<std::unique_ptr<Action>>& All() const
    {
        return mActions;
    }
    // the search's view of them
    // A never of an action (its text) is a need of it: Changed(stopper), which only an action that does something to the stopper makes true
    std::vector<Bot::Goap::Action> ForSearch(const WorldView& view, const std::vector<struct Never>& nevers, bool allOnTheWay = false) const; // (allOnTheWay: with Never::mBeyond)

private:
    std::vector<std::unique_ptr<Action>> mActions;
    std::map<u32, s32> mTurnedAway;
    Gates mGates;
    bool mDropped = false;
};

// Every action kind's Find, in the table: Go, Rescue, PullLever, Exit, TakeOver, Shoot, DropOn and the others
void FindAll(const WorldView& view, PossibleActions& offers);

} // namespace BotCore

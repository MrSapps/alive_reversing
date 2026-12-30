#pragma once

#include "../Actions/Action.hpp"
#include <map>
#include <utility>
#include "../../ObjectTypes.hpp"
#include "../../data_conversion/guid.hpp"

// The search: facts in, an order of actions out. Goals are facts (everyone of this path rescued, then the exit). A never the game has
// said is kept under the key of what stopped it and becomes a need of the action: Changed(id); who changes it is found by the search.
// May know: Bot::Goap::Planner, WorldView, PossibleActions. About 200 lines (Plan.cpp).
namespace BotCore {

struct Never final
{
    std::string mAction; // Action::Text()
    // What stopped the tries, the one that stopped most first, with how often. The never is over when ANY of them has changed (its key).
    struct Stopper final
    {
        ReliveTypes mType = ReliveTypes::eNone;
        Guid mGuid;   // the live object's id (the game's key of it)
        Guid mTlv;    // the TLV's id: what the map and its switches know it by (Changed(id) is about this one)
        s32 mSwitch = -1; // the switch it hangs on, whose value is part of its key
        u64 mObject = 0; // the object's part of the key: 0 while the game has no object of it (its screen is not loaded: not there is not gone)
        u64 mKey = 0; // its state when it was said (Bot::Ask): a changed key asks again
        s32 mCount = 0;
        s32 mHurts = 0; // of them, the stops that took his health (the others: it noticed him, and a kept fact broke)
        s32 mScreen = -1; // owed from beyond a passage (WayBack): the screen it was on then. Only another screen ends that, or its death: a state of the moment is long over there
        u32 mSaid = 0; // the frame its never was said in: what was said before he went through a passage did not stop him beyond it (WayBack)
        std::vector<std::pair<s32, bool>> mGates; // (owed) the switches of all the gates on its floor that levers turn, and how each stood when it was owed: one of them turned ends it too
        bool IsNobody() const { return mType == ReliveTypes::eNone && mSwitch < 0 && mGuid == Guid{} && mTlv == Guid{}; } // (no answer named one)
    };
    std::vector<Stopper> mStoppers;
    bool mLookedBeyond = false;
    std::vector<Guid> mBeyond; // the mines on that same way after the one that was the end of him: with one gone he comes as far as the next
    std::vector<Stopper> mJumped; // what can be got rid of and its ways, and the ways on from their end, jump over: stoppers too once nothing else leaves a plan
    static Stopper OfThing(const Bot::NavFeature& thing); // a thing of the map that bars a way (a lift that is away, a shut door, a mine): no key yet
    u32 mStopperId = 0;  // the number of the set of the stoppers' Guids (27 bits): what Changed(id) is about; 0 when the answers named none
    s32 mFirstTried = -1; // the starts that were tried (the answer's): a never from a coarse grid is not proven for the starts between
    s32 mLastTried = -1;
    s32 mTries = 0;
    s32 mAtStage = 0;    // the width it was said at
    Cell mSaidIn = -1;   // where he stood then: the width was reached there
    std::vector<Bot::Answer::Stop> mHits; // (said early) where the tries that had begun ended: a stop on the way is short of that
    s32 mSetOut = 0;     // (a need) when the try that got farthest began: the stop on that way is tried around then
    s32 mCellsLeft = -1; // (a need) how many cells of the way were left where the farthest try ended (-1: not known)
    std::vector<Guid> mComesAndGoes; // (a need) what ended some starts of one way much sooner than others: whoever is past it is rid of it
    s32 mNearer = -1; // not a never at all but a need: to stand in the place eNearer of this number first (Runner::ComeNearer)
    Cell mWayFrom = -1; // a never of a way of his: where he stood when it was said. From another screen it is another way (-1: it holds from everywhere)
    Fact mWaited; // nothing stopped the tries but a wait that ran out: the fact it waited for. The never is over once that holds (key 0: none)
    std::vector<Fact> mOpensTheKill; // the kill of a stopper waits for this very action and for these too, not so when it was said: the never is over once one of them is
    bool mFailedBothWays = false; // over when a switch was turned, failed that way too, and turned back: to turn it once more is no help. What else changes a stopper is
    bool mEarly = false; // said before every width was tried, because an action can change a stopper (the lever of a saw): widening is for when that fails
};

class Plan final
{
public:

    // The cheapest order that makes the goal true from the game as it is. mFound false: mMiss names the facts nothing can make.
    Bot::Goap::Plan Make(const WorldView& view, const Facts& goal, const PossibleActions& offers, const std::vector<Never>& nevers) const;
};

} // namespace BotCore

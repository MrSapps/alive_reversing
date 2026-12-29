#pragma once

#include "AskPort.hpp"
#include "../World/WorldView.hpp"
#include <memory>
#include <utility>

// Which rings a Paramite or a Scrab he takes over can pull, and by which keys: asked of the game, never reckoned. He stands on its screen: in the look-ahead he
// takes it over, and from each place it comes to stand in each leg is tried (a walk to under a ring, to a web, to the end of its floor; up, down, a hop, a step to
// either side), until the rings he has no way to are pulled or no new place is found. The world is put back each time; what turned a switch is kept with the map.
// May know: the look-ahead (AskPort), the keys, where the held beast stands (GameSide::MountStands), the path's rings and lines. About 190 lines (BeastSurvey.cpp).
namespace BotCore {

class BeastSurvey final
{
public:
    // What one leg came to
    struct Spot final
    {
        bool mCame = false; // it stands and is alive, and so is he
        bool mRanOut = false; // it had time enough and did not come there
        s32 mX = 0;
        s32 mY = 0;
        std::vector<s32> mPulled; // the rings' switches that are as a pull makes them
    };
    // One turn: true while it asks the game. mayBegin: nothing else is asked or played now
    bool Step(const WorldView& view, AskPort& port, bool mayBegin);
    // Something was found since it was last asked for: what had no line then has one now
    bool TakeNews() { return std::exchange(mNews, false); }
    // (public for the unit tests) the legs worth a try from a place, and the taking of an answer: false when there is nothing left to ask
    static std::vector<Bot::NavErrand::Leg> LegsFrom(const Bot::NavInput& map, const std::vector<Lever>& rings, s32 x, s32 y);
    static bool IsUnder(const Bot::NavLine& floor, s32 x, s32 y); // it is a floor, and that place stands on it
    static bool IsOverhead(const Lever& ring, s32 x, s32 y);
    static std::string TextOf(const Bot::NavErrand::Leg& leg);
    void Begin(const Bot::NavInput& map, u32 beast, const std::vector<Lever>& rings);
    bool Took(const Bot::NavInput& map, const Spot& spot);
    const std::vector<Bot::NavErrand>& Found() const { return mFound; }

private:
    struct Reach final
    {
        std::vector<Bot::NavErrand::Leg> mLegs; // that bring it here
        std::vector<Bot::NavErrand::Leg> mNext; // to be tried from here
        Spot mSpot;
    };
    // A walk that ended short of there: the floor's end, a wall or a shut gate
    struct End final
    {
        s32 mY = 0;
        s32 mShortOf = 0;
        bool mLeft = false;
        std::vector<s32> mPulled;
    };
    bool IsBeyondAnEnd(const Spot& from, const Bot::NavErrand::Leg& leg) const;
    void GoOn();
    Bot::Ask AskOf(const WorldView& view, AskPort& port) const;
    std::vector<Bot::NavErrand::Leg> InHand() const;
    void LogLeg(const Bot::Answer& answer, AskPort& port) const;
    u32 mBeast = 0;
    u64 mSwitches = 0;
    std::vector<Lever> mRings;
    std::vector<Reach> mReached;
    std::vector<End> mEnds;
    std::size_t mAt = 0;
    std::size_t mLeg = 0;
    s32 mAsked = 0;
    std::vector<Bot::NavErrand> mFound;
    bool mNews = false;
    std::map<u32, s32> mNotTaken; // how often the chant did not take it
    std::shared_ptr<Spot> mSpot;
    u32 mTicket = 0;
};

} // namespace BotCore

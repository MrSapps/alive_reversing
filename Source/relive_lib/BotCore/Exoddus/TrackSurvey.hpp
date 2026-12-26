#pragma once

#include "../AskPort.hpp"
#include "../View.hpp"
#include <memory>

// Where the rails take what goes on them (the mine car): asked of the game, never reckoned. When he stands where it stands and nothing is known of that
// spot, each of the four keys is held in the look-ahead until it stands and the key held on moves it no more (at a corner it stands a turn and goes on), from
// that spot and from each spot found, and the world is put back. What the game answered is kept with the map (NavGraph::Rides) for RideTo.
// May know: the look-ahead (AskPort), the keys, the game's own word that it stands (GameSide::MountStands). About 110 lines (TrackSurvey.cpp).
namespace BotCore {

class TrackSurvey final
{
public:
    // What one key held came to
    struct Spot final
    {
        bool mCame = false; // it stands (with him in it)
        s32 mX = 0;
        s32 mY = 0;
    };
    // One turn: true while it asks the game (nothing else is to be done). mayBegin: nothing else is asked or played now
    bool Step(const View& view, AskPort& port, bool mayBegin);
    // The answer to the key that was out is taken and the next one is chosen: false when every spot found has had its four keys (public for the unit tests)
    bool Took(const Spot& spot);
    void Begin(s32 x, s32 y);
    const std::vector<Bot::NavRide>& Found() const { return mFound; }

private:
    // A spot found, with the rides that bring it there from where it stands
    struct Reach final
    {
        std::vector<Bot::NavRide> mRides;
        s32 mX = 0;
        s32 mY = 0;
    };
    Bot::Ask AskOf(AskPort& port) const;
    std::vector<Reach> mOpen;
    std::size_t mAt = 0;
    std::size_t mKey = 0;
    std::vector<Bot::NavRide> mFound;
    std::shared_ptr<Spot> mSpot;
    u32 mTicket = 0;
};

} // namespace BotCore

#pragma once

#include "../Action.hpp"

// In what goes on rails (the mine car) to a place his feet do not bring him to: in where it stands (the up key), each ride of the way a key held
// until it stands on the spot the game said that key takes it to (the map's rides, measured by TrackSurvey: no speed, no track is reckoned), out
// (the action key) and on by the map's way on foot from the cell he gets out in. One line: the look-ahead plays none of it unless the whole passes.
// May know: the map's rides and its way on foot (WorldView), the keys (Line). About 90 lines (RideTo.cpp).
namespace BotCore {

class RideTo final : public Action
{
public:
    explicit RideTo(Place place, const Facts& gates = {}) : mPlace(place), mGates(gates) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override; // (he stands where it stands, and a gate it can not get through is open)
    Facts ExpectedResult() const override { return {In(Who::Abe(), mPlace)}; }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    bool IsHeard() const override { return true; } // (and seen: in the car nothing hurts him)
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the cell of the place the game lets him reach)
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; } // (dearer than a Go: his feet first)
    std::string Text() const override { return "Ride to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }

    // One way by the rails: the rides in their order, the cell he gets out in and the cell of the place he walks on to
    struct Way final
    {
        std::vector<Bot::NavRide> mRides;
        Cell mOut = -1;
        Cell mTo = -1;
        s32 mFrames = 0; // of the walk
    };
    // The ways from the spot it stands on to a place, the fewest rides first (public for the unit tests)
    static std::vector<Way> Ways(const WorldView& view, Place place);
    static std::vector<Way> Ways(const WorldView& view, const std::vector<Cell>& cells, class OnFoot& onFeet); // the same, the map's ways on foot shared by many places
    // Each place his feet do not reach from where he stands, while what goes on rails stands in this path: by the rides the game has shown, or, where they do
    // not bring him there or are not known yet, with a shut gate across the rails opened first (one after another, each plan the next)
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Place mPlace;
    Facts mGates;
};

} // namespace BotCore

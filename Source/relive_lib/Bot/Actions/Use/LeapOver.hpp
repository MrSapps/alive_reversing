#pragma once

#include "../Action.hpp"

// Into a place on foot, over the back of who runs at him on the way: he waits on that floor until it comes, jumps from a stand or runs at it and jumps, and goes on at a run from where he
// comes down; it has to turn round before it is after him again. How near it has to be and how far he runs up is the game's to say: there is a line for each.
// Dearer than all else that gets him there: for when nothing keeps it off that floor.
// May know: the map's way (WorldView), who is on which floor. About 90 lines (LeapOver.cpp).
namespace BotCore {

class LeapOver final : public Action
{
public:
    explicit LeapOver(Place place) : mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {}; }
    Facts ExpectedResult() const override { return {In(Who::Abe(), mPlace)}; }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    bool FindsItsMoment() const override { return true; }
    bool IsAMatterOfWhen() const override { return true; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Leap over who comes on the way to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }
    static bool IsWanted(const WorldView& view, const Place& place); // a way out, or the stand of what is not set yet; and he is not there
    static void Find(const WorldView& view, PossibleActions& offers); // each lever's stand and way out he has a way to, while there is somebody to leap over

private:
    Place mPlace;
};

} // namespace BotCore

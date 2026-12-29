#pragma once

#include "../Action.hpp"

// Draw a hunter (a Scrab, a Slog) to where it is no trouble: he goes to its screen until it is after him, runs back to a floor it does not follow him on to, and
// waits there until it has lost him or is dead, or just stands there where it can not reach him. What it does then is another state of it, so a never that names
// it is over (Changed): a line that ran into it is tried again from there. Which floor is safe, and when to go, the game says.
// A Slig that comes after whom it has seen (its data says so) is drawn the same way, off its screen: he goes on to its screen, runs back and rests until it
// stands on the screen he is on. There his chant takes it (what stops a chant on its own screen is not there), so it is another thing too.
// Where its own floor has a well, the rest may be where the well throws him: it loses him while he is in it. He calls it from the first cell of its screen by a
// chant (one that hears comes, and he has the whole screen's start of it), runs to the well and is out of it where the game puts him.
// A Paramite that is after him and on another screen is fetched: he goes as near as it takes, and rests on such a floor until it has lost him (then it eats again).
// May know: the hunter and the floors (WorldView). About 70 lines (Lure.cpp).
namespace BotCore {

class Lure final : public Action
{
public:
    // rest: the cell he runs back to and waits in; place: how near that floor is among the others (0: the nearest)
    // through: the map's edge of a well on its own floor that the way back ends with (-1: none)
    Lure(const Hunter& hunter, Cell rest, s32 place, s32 through = -1) : mHunter(hunter), mRest(rest), mPlace(place), mThrough(through) {}
    Lure(const Sligger& slig, Cell rest, s32 place) : mHunter{slig.mId, slig.mGuid, slig.mFloorCell, false}, mRest(rest), mPlace(place), mSlig(true) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {}; }
    Facts ExpectedResult() const override { return {Changed(NumberOfGuid(mHunter.mGuid))}; }
    u32 TakesSlig() const override { return mSlig ? mHunter.mId : 0; }
    u32 TurnsAway() const override { return NumberOfGuid(mHunter.mGuid); } // (a Slig too: it goes back to its beat, and every never that names it is let go each time)
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return mRest; }
    bool LeadsToTheNext(const WorldView& view, std::size_t variant) const override { return !mSlig || variant < InputToPerform(view).size() / 2; } // (the second half does not wait for it to come)
    bool WaitsThere() const override { return mThrough < 0; }
    bool IsOfHisScreen() const override { return true; } // (its way in begins where he stands: from another screen it is another one)
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return (mSlig ? "Lure Slig#" : "Lure hunter#") + std::to_string(mHunter.mId) + " from cell " + std::to_string(mRest) + (mThrough < 0 ? "" : " by edge " + std::to_string(mThrough)); }
    // As far as the last cell before its screen (way: his cells to it, WayIn), and on by the key until it is after him
    static Line UntilItHunts(const WorldView& view, const Hunter& hunter, const std::vector<Cell>& way, Bot::Gait gait);
    static std::vector<Cell> WayIn(const WorldView& view, const Hunter& hunter, Bot::Gait gait);
    static void Find(const WorldView& view, PossibleActions& offers); // each hunter there is, with each of the nearest floors to rest on
private:
    Line AwaitedAtTheFoot(const WorldView& view, Bot::Gait gait) const;
    Line InAndBack(const WorldView& view, const std::vector<Cell>& way, Bot::Gait gait) const;
    Line DownAndOn(const WorldView& view, Cell down, Bot::Gait gait) const;
    Line CalledThroughAWell(const WorldView& view) const;
    Lines Fetched(const WorldView& view) const;
    static std::vector<s32> WellsBack(const WorldView& view, const Hunter& hunter, Cell in);
    // It is where the line was to have it (it has lost him, or the Slig is on his screen)
    Fact Over() const { return mSlig ? In(Who::Abe(), {PlaceKind::eSligScreen, mHunter.mId}) : Hunts(mHunter.mId, false); }
    Hunter mHunter;
    Cell mRest;
    s32 mPlace;
    bool mSlig = false; // it is a Slig
    s32 mThrough = -1;
};

} // namespace BotCore

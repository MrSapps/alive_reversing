#pragma once

#include "../Action.hpp"

// Draw a hunter (a Scrab, a Slog) to where it is no trouble: he goes to its screen until it is after him, runs back to a floor it does not follow him on to, and
// waits there until it has lost him or is dead. What it does then is another state of it, so a never that names it is over (Changed): a line that ran into it is
// tried again from there. Which floor is safe, and when to go, the game says.
// May know: the hunter and the floors (View). About 70 lines (Lure.cpp).
namespace BotCore {

class Lure final : public Action
{
public:
    // rest: the cell he runs back to and waits in; place: how near that floor is among the others (0: the nearest)
    Lure(const Hunter& hunter, Cell rest, s32 place) : mHunter(hunter), mRest(rest), mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {}; }
    Facts Changes() const override { return {Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines Do(const View& view) const override;
    Cell EndCell(const View&, std::size_t) const override { return mRest; }
    bool WaitsThere() const override { return true; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Lure hunter#" + std::to_string(mHunter.mId) + " from cell " + std::to_string(mRest); }
    static void Find(const View& view, Offers& offers); // each hunter there is, with each of the nearest floors to rest on

private:
    static std::vector<Cell> WayIn(const View& view, const Hunter& hunter, Bot::Gait gait);
    Line InAndBack(const View& view, const std::vector<Cell>& way, Bot::Gait gait) const;
    Line DownAndOn(const View& view, Cell down, Bot::Gait gait) const;
    static std::vector<Cell> Rests(const View& view, const Hunter& hunter, Cell in);
    Hunter mHunter;
    Cell mRest;
    s32 mPlace;
};

} // namespace BotCore

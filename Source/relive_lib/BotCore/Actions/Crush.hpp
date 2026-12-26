#pragma once

#include "../Action.hpp"

// Have a hunter crushed by the rocks of a foot switch. He goes on to its screen and runs back over the switch with it behind him: the rocks come down where
// it is then. How far he goes in, and whether he stands near the edge of its screen until it is after him first, are variants: the game says which of them
// has it (Dead(id)). One that is after him already while he stands beyond the switch gets the step on to it alone, and the ask's start is the wait.
// May know: the hunter and the switch (View), the map's ways.
namespace BotCore {

class Crush final : public Action
{
public:
    Crush(const Hunter& hunter, const Plate& plate, s32 place) : mHunter(hunter), mPlate(plate), mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {}; }
    Facts Changes() const override { return {Dead(mHunter.mId), Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines Do(const View& view) const override;
    Cell EndCell(const View&, std::size_t) const override { return -1; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Crush hunter#" + std::to_string(mHunter.mId) + " by foot switch#" + std::to_string(mPlate.mSwitch); }
    static void Find(const View& view, Offers& offers); // each hunter with each switch whose rocks are on its side, the nearest first

private:
    Line Drawn(const View& view, Cell in, bool chased) const;
    Hunter mHunter;
    Plate mPlate;
    s32 mPlace;
};

} // namespace BotCore

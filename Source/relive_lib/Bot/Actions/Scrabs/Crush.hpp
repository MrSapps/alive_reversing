#pragma once

#include "../Action.hpp"

// Have a hunter crushed by the rocks of a foot switch. He goes on to its screen and runs back over the switch with it behind him: the rocks come down where
// it is then. How far he goes in, and whether he stands near the edge of its screen until it is after him first, are variants: the game says which of them
// has it (Dead(id)). One that is after him already while he stands beyond the switch gets the step on to it alone, and the ask's start is the wait.
// One alone that eats is after nobody: it follows who walks away from it, at a distance. He walks back over the switch and on; or a step on to it from beyond does it.
// A switch that lets a ball go is not stepped on by him: one that eats is drawn over it by meat. From a floor of another level (a place he goes to first) he runs to a cell of its screen beyond the switch, throws
// it towards the ball and runs back; the line ends when the game says the hunter is dead and the ball lies still. Then the bee hole it ends in is stopped up.
// May know: the hunter and the switch (WorldView), the map's ways.
namespace BotCore {

class Crush final : public Action
{
public:
    // last: (a ball's) the meat is the only piece he has
    Crush(const Hunter& hunter, const Plate& plate, s32 place, bool last = false) : mHunter(hunter), mPlate(plate), mPlace(place), mLast(last) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return mPlate.mBall ? Facts{In(Who::Abe(), {PlaceKind::eThrowFrom, mPlate.mBall}), Thrown(Throwing::eCarries)} : Facts{}; }
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Crush hunter#" + std::to_string(mHunter.mId) + " by foot switch#" + std::to_string(mPlate.mSwitch); }
    static void Find(const WorldView& view, PossibleActions& offers); // each hunter with each switch whose rocks are on its side, the nearest first

private:
    // How he comes back: at once; from near the edge of its screen, when it is after him; at a walk, and on beyond the switch
    enum class Back : u8 { eAtOnce, eChased, eWalked };
    Line Drawn(const WorldView& view, Cell in, Back how) const;
    bool OnlyFollows(const WorldView& view) const;
    Lines Fed(const WorldView& view) const;
    Hunter mHunter;
    Plate mPlate;
    s32 mPlace;
    bool mLast;
};

} // namespace BotCore

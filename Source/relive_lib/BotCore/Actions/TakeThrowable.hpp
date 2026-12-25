#pragma once

#include "../Action.hpp"

// Take what a boom machine or a sack gives: its button pressed, or a jump up at the sack, what drops out picked up from the floor. One line, because the game can't be asked while a grenade is
// about (Checkpoint::CantSaveReason). The machine gives only while nothing is out and he has none (Thrown(eGiven), the game's ThrowableArray).
// Which cell of the floor it comes to lie in is not reckoned: each near one is a variant.
// May know: the machine's stand cells (View).
namespace BotCore {

class TakeThrowable final : public Action
{
public:
    explicit TakeThrowable(const Giver& giver) : mGiver(giver) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eGiver, mGiver.mId}), Thrown(Throwing::eGiven, false)}; }
    Facts Changes() const override { return {Thrown(Throwing::eCarries), Thrown(Throwing::eGiven)}; }
    Lines Do(const View& view) const override; // {Press(action), Until(one lies there), MoveTo(cell), crouch, Until(carries), stand up}
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const View& view, Offers& offers);

private:
    Giver mGiver;
};

// Pick up what is out already: a sack gives as soon as he runs into it, on his way or not. The cell it lies in, or -1 while it is in the air (then each near one)
class PickUp final : public Action
{
public:
    explicit PickUp(Cell cell) : mCell(cell) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {Thrown(Throwing::eGiven), Thrown(Throwing::eCarries, false)}; }
    Facts Changes() const override { return {Thrown(Throwing::eCarries), Thrown(Throwing::eLies, false)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return mCell < 0 ? "Pick up what falls" : "Pick up what lies in cell " + std::to_string(mCell); }

private:
    Cell mCell;
};

} // namespace BotCore

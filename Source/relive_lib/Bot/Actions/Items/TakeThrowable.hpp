#pragma once

#include "../Action.hpp"

// Take what a boom machine or a sack gives: its button pressed, or a jump up at the sack, or nothing where it lies already; what drops out picked up from the floor. One line, because the game can't be asked while a grenade is
// about (Checkpoint::CantSaveReason). The machine gives only while nothing is out and he has none (Thrown(eGiven), the game's ThrowableArray): with none on
// him the line waits first for what is out to be gone (blown up, eaten).
// Which cell of the floor it comes to lie in is not reckoned: each near one is a variant.
// May know: the machine's stand cells (WorldView).
namespace BotCore {

class TakeThrowable final : public Action
{
public:
    explicit TakeThrowable(const Giver& giver) : mGiver(giver) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eGiver, mGiver.mId}), mGiver.mLies ? Thrown(Throwing::eGiven) : Thrown(Throwing::eCarries, false)}; }
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override; // {Press(action), Until(one lies there), MoveTo(cell), crouch, Until(carries), stand up}
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    bool IsOfHisScreen() const override { return mGiver.mLies; }
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Lines InTwoGoes(const WorldView& view) const;
    Giver mGiver;
};

} // namespace BotCore

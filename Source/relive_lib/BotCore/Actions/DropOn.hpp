#pragma once

#include "../Action.hpp"

// Pull the lever of a dropper for a creature: Changes is Dead(id) and the line ends in Until(Dead(id)), which is the proof; no strip or fall
// is known here. Offered for each creature and each lever of a dropper's switch; the game says whether and at which start.
// May know: the dropper's lever (View). About 70 lines (DropOn.cpp).
namespace BotCore {

class DropOn final : public Action
{
public:
    DropOn(Who who, const Lever& lever, Cell stand, u32 creatureId) : mWho(who), mLever(lever), mStand(stand), mCreature(creatureId) {}
    Who WhoDoes() const override { return mWho; }
    Facts Needs() const override { return {At(mWho, mStand)}; }
    Facts Changes() const override { return {Dead(mCreature), Changed(mCreature)}; }
    Lines Do(const View&) const override; // {Face(lever), Press(action key), Until(Dead(id))}
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const View& view, Offers& offers); // a Sligger whose beat crosses a dropper's strip, with the dropper's lever

private:
    Who mWho;
    Lever mLever;
    Cell mStand;
    u32 mCreature;
};

} // namespace BotCore

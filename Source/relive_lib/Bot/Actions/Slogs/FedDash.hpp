#pragma once

#include "../Action.hpp"

// Past Slogs that eat, as one line: from where he stands he throws them a bone, or a few, and as one of them eats he runs down among them, pulls the lever that
// is there and is back up, or runs in through the trap door it opens, or runs over their floor to the place beyond it. That it eats is a matter of a second or
// two, so none of these is a step of its own. How many bones, from which cell, with which aim, and one more thrown at the lever or not: each a variant, and
// the game says which of them gets him through.
// May know: the Slogs that eat and the levers (WorldView), the ways of the map, the throw's keys. About 180 lines (FedDash.cpp).
namespace BotCore {

class FedDash final : public Action
{
public:
    enum class End : u8
    {
        eBack,    // where he threw from
        eThrough, // under the trap door the lever opens
        eThere,   // in the place he runs to
    };
    // eater: one of the Slogs (its place is where he throws from); lever: what he pulls on the way (none with eThere); to: the place of eThere
    FedDash(const Target& eater, End end, const Lever& lever, Place to) : mEater(eater), mEnd(end), mLever(lever), mTo(to) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eThrowFrom, mEater.mId}), CarriesSoMany(1)}; }
    Facts ExpectedResult() const override;
    Facts ComesLater() const override;
    Facts Leaves(const WorldView& view) const override;
    bool Destination(Place& place) const override;
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    bool IsAMatterOfWhen() const override { return true; } // (where they are as the bone comes down)
    bool IsHeard() const override { return true; }
    Tried WhatItTries() const override { return Tried::eCell; } // (where a bone comes down hangs on the cell he throws from)
    std::string Text() const override;
    // Each lever on a floor of Slogs that eat, and each way out, giver and lever beyond such a floor: from another floor, or from theirs where a shut gate keeps them from him
    static void Find(const WorldView& view, PossibleActions& offers);

    // The keys of so many throws to one side, the next as the last has come down, and the wait until a Slog eats
    static Line Feeds(s32 bones, bool left, u32 aim);

private:
    struct Way final
    {
        s32 mBones = 1;
        u32 mAim = 0;
        Cell mBy = -1;      // the lever's stand, or the cell of the place
        bool mOneMore = false; // a bone thrown at the lever, for the way back
    };
    std::vector<Way> Ways(const WorldView& view) const;
    Line AtTheLever(const WorldView& view, const Way& way) const;
    Target mEater;
    End mEnd;
    Lever mLever;
    Place mTo;
};

} // namespace BotCore

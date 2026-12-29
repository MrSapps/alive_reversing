#pragma once

#include "../Action.hpp"

// Have a Slog set a switch: a bone thrown so that it runs over a plate that anyone sets, from where it can not get at him (a wall the plate itself takes away).
// Where the bone comes down is not reckoned: each cell of his floor and each aim is a variant, and the plate's switch is the proof.
// May know: the plates and the Slogs that eat (WorldView), the throw's keys. About 60 lines (DrawOnPlate.cpp).
namespace BotCore {

class DrawOnPlate final : public Action
{
public:
    DrawOnPlate(const Target& eater, const Lever& plate) : mEater(eater), mPlate(plate) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eThrowFrom, mEater.mId}), CarriesSoMany(1)}; }
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the cell of his floor he threw from)
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; }
    Tried WhatItTries() const override { return Tried::eFloor; }
    bool IsHeard() const override { return true; }
    bool IsAMatterOfWhen() const override { return true; }
    std::string Text() const override { return "Draw Slog#" + std::to_string(mEater.mId) + " over plate#" + std::to_string(mPlate.mId); }
    static void Find(const WorldView& view, PossibleActions& offers); // each plate anyone sets on the floor of a Slog that eats

private:
    Target mEater;
    Lever mPlate;
};

} // namespace BotCore

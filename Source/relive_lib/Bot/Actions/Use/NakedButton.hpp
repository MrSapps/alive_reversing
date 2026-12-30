#pragma once

#include "../Action.hpp"
#include "../../World/WorldViewNaked.hpp"

// A Slig without its trousers is taken over from its screen, crawls to the button only such a one can press, presses it and is let go (Barracks, path 7: "possess a naked Slig,
// move him in front of the green button controlling the slam doors"). One line from the chant to being himself again, as with what he flies.
// May know: the naked Sligs and their buttons (WorldView), the pilot (NakedPilot).
namespace BotCore {

class NakedButton final : public Action
{
public:
    NakedButton(const NakedHere::One& naked, const Lever& button) : mNaked(naked), mButton(button) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; }
    bool IsAMatterOfWhen() const override { return true; }
    bool IsHeard() const override { return true; }
    std::string Text() const override { return "Naked Slig#" + std::to_string(mNaked.mId) + " presses button#" + std::to_string(mButton.mId); }
    static void Find(const WorldView& view, PossibleActions& offers); // each button, by the nearest of its screen

private:
    NakedHere::One mNaked;
    Lever mButton;
};

} // namespace BotCore

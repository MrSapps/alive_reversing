#pragma once

#include "../Action.hpp"
#include "../../World/Things.hpp"

// A Scrab or a Paramite stands under the ledge he is on for as long as it sees him there, and drawing it off leaves it as near as before. He takes it over from where he is, runs it one
// way along its floor until it gets no further, some screens off, and is himself again: from there it has to come back before it has him. Which way, and whether what he wants done
// is done by then, is not said here: there is a line for each way, and the next action of the plan is asked from the end of it before anything is played (Runner::NextOfThePlan).
// May know: the hunters and the floor each is on (WorldView), the chant and the legs of an errand (BeastErrand).
namespace BotCore {

class WalkOff final : public Action
{
public:
    WalkOff(const Hunter& beast, bool spends) : mBeast(beast), mSpends(spends) {} // (spends: he has the power to be unseen now)
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override; // (it is on his screen)
    Facts ExpectedResult() const override; // it is elsewhere; and the chant spends the power to be unseen, if he has it
    Facts ComesLater() const override { return {}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    bool OnlyMakesRoom() const override { return true; }
    bool IsAMatterOfWhen() const override { return true; } // (it goes about, and may be off his screen before he has it)
    Tried WhatItTries() const override { return Tried::eCell; }
    std::string Text() const override { return "Walk hunter#" + std::to_string(mBeast.mId) + " off"; }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Hunter mBeast;
    bool mSpends;
};

} // namespace BotCore

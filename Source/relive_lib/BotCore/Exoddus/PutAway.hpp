#pragma once

#include "../Actions/PullLever.hpp"

// A lever shuts a gate on the floor a Scrab or a Paramite is on. He takes the beast over from where he can pull it, walks it one way until it gets no further, is himself
// again and pulls at once: one line, so the turns between the two are part of every try. Which way shuts it out of his is not said here: there is a line for each, and the
// next action of the plan, the one it stood in the way of, is asked from the end of it before anything is played (Runner::NextOfThePlan).
// May know: the lever and who is on its gate's floor (View), the chant and the legs of an errand (BeastErrand).
namespace BotCore {

class PutAway final : public Action
{
public:
    PutAway(u32 beast, const Lever& lever) : mBeast(beast), mLever(lever), mPull(Who::Abe(), lever) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override; // (he stands at the lever, and it is on his screen)
    // What the pull changes; and the chant that takes it over spends the power to be unseen, if he has it
    Facts Changes() const override;
    Facts ComesLater() const override { return mPull.ComesLater(); }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph& map) const override;
    bool MovesItOff() const override { return true; }
    bool IsAMatterOfWhen() const override { return true; } // (it goes about, and may be off his screen before he has it)
    Tried WhatItTries() const override { return Tried::eCell; }
    std::string Text() const override { return "Put hunter#" + std::to_string(mBeast) + " away by lever#" + std::to_string(mLever.mId); }
    std::string DoesAlso() const override { return mPull.Text(); } // (pulled once more the gate is open again)
    static void Find(const View& view, Offers& offers);

private:
    bool LeftIsShorter(const View& view) const;
    u32 mBeast;
    Lever mLever;
    PullLever mPull;
};

} // namespace BotCore

#pragma once

#include "../Actions/DashPull.hpp"
#include "../Actions/PullLever.hpp"
#include "../Things.hpp"

// A lever shuts a gate on the floor a Scrab or a Paramite is on, by its own switch or by one a timer turns after it. He takes the beast over, walks it one way until it gets no
// further, is himself again and pulls: one line, so the turns between the two are part of every try. He does it from where he can pull the lever; or, when the lever is on another
// screen than the beast, from the beast's screen, and runs to the lever then (a beast that is let go stands still while he is on another screen). Which way shuts it out of his is
// not said here: there is a line for each, and the next action of the plan, the one it stood in the way of, is asked from the end of it before anything is played
// (Runner::NextOfThePlan).
// May know: the levers, the gates and who is on their floor (View), the chant and the legs of an errand (BeastErrand), the run to a lever (DashPull).
namespace BotCore {

class PutAway final : public Action
{
public:
    // left: the shorter side of the gate for the beast; afar: the lever is on another screen than the beast
    PutAway(const Hunter& beast, const Lever& lever, bool left, bool afar) : mBeast(beast.mId), mGuid(NumberOfGuid(beast.mGuid)), mLever(lever), mPull(Who::Abe(), lever), mRun(lever), mLeft(left), mAfar(afar) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override; // (it is on his screen; and he stands at the lever, or runs there later)
    // What the pull changes, and the beast; and the chant that takes it over spends the power to be unseen, if he has it
    Facts Changes() const override;
    Facts ComesLater() const override { return mPull.ComesLater(); }
    Lines Do(const View& view) const override;
    Cell EndCell(const View& view, std::size_t variant) const override { return mAfar ? mRun.EndCell(view, variant / 2) : Action::EndCell(view, variant); }
    s32 Cost(const Bot::NavGraph& map) const override;
    bool IsAMatterOfWhen() const override { return true; } // (it goes about, and may be off his screen before he has it)
    Tried WhatItTries() const override { return Tried::eCell; }
    std::string Text() const override { return "Put hunter#" + std::to_string(mBeast) + (mAfar ? " aside, then run to lever#" : " away by lever#") + std::to_string(mLever.mId); }
    std::string DoesAlso() const override { return mPull.Text(); } // (pulled once more the gate is open again)
    static void Find(const View& view, Offers& offers);

private:
    u32 mBeast;
    u32 mGuid;
    Lever mLever;
    PullLever mPull;
    DashPull mRun;
    bool mLeft;
    bool mAfar;
};

} // namespace BotCore

#pragma once

#include "../Action.hpp"
#include "../../World/Things.hpp"
#include "../Use/PullLever.hpp"
#include <optional>

// He takes over a Scrab or a Paramite, sends it along its floor to the creatures that stand there on one screen, has it kill each of them, and is himself again. A Scrab howls
// first, where he took it over (those on another screen do not hear that), and goes through them in a spin, which kills in every turn of it; or, as any of the two, it stamps until
// they are dead, which kills once a stamp. Whether it lives through that, how fast it has to come and where it has to begin is not said here: there is a line for each of them,
// and the game says which does it. A gate between it and them has to be open first: that is a need, so who opens it is found by the search.
// May know: the hunters and the floor each is on (WorldView), the map's gates, the chant of an errand (BeastErrand).
namespace BotCore {

// Those of another screen it goes on to when the ones before are dead
struct MorePrey final
{
    std::vector<Hunter> mPrey;
    s32 mTo = 0;        // where the nearest of them is
    bool mLeft = false; // that is to the left of where it was before
};

class SetItOn final : public Action
{
public:
    // prey: those of one screen on the beast's floor, the farthest from it first; gates: what has to be so for it to come to them;
    // moved: its number when it is let go beside the other of its kind (where it stood in his way it is gone too)
    SetItOn(const Hunter& beast, const std::vector<Hunter>& prey, const std::vector<s32>& at, const Facts& gates, bool left, s32 home = -1, u32 moved = 0, const std::vector<MorePrey>& then = {}) : mBeast(beast.mId), mHowls(!beast.mEatsMeat), mComesDownBy(beast.mComesDownBy), mPrey(prey), mAt(at), mGates(gates), mLeft(left), mHome(home), mBeastsNumber(moved), mThen(then) {}
    // The same, begun at the lever of its own gate, as that one stands once the gate is open: it is walked back in to the end of its pen, and he shuts it in as soon as he is himself
    void ShutItInBy(const Lever& lever, u32 beast) { mShuts = lever; mBeastsNumber = beast; }
    // It can be shut in by a lever, and this is the one that leaves it loose
    void LeavesItLoose() { mLoose = true; }
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override; // (it is on his screen, and nothing is shut between it and them)
    Facts ExpectedResult() const override; // they are dead; and the chant spends the power to be unseen, if he has it
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    bool IsAMatterOfWhen() const override { return true; } // (it goes about, and may be off his screen before he has it)
    Tried WhatItTries() const override { return mShuts ? Tried::eAll : Tried::eCell; } // (shut in from its lever alone: no other cell is tried for that)
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    void Spins(Lines& lines, bool home) const;
    void Stamps(Lines& lines, bool home) const;
    std::vector<Hunter> AllOfThem() const;
    Line ThenItIsLetGo(Line line, u32 keys, bool home) const; // they are dead one after the other while the keys are held; home: it is brought back first
    u32 mBeast;
    bool mHowls; // a Scrab
    s32 mComesDownBy; // the switch that brings it down its web first (0: it is on its floor)
    Line TakesIt() const; // the chant, once the game shows it on a floor
    std::vector<Hunter> mPrey;
    std::vector<s32> mAt; // where each of them is
    Facts mGates;
    bool mLeft; // they are to the left of it
    s32 mHome; // where it is brought to when they are dead: beside the other of its kind, else where it stood (none: it is let go where the last of them died)
    Line WalkedBackAndShutIn(Line line, const Line& pull) const;
    Lines Kills(const WorldView& view, bool home) const;
    std::optional<Lever> mShuts;
    u32 mBeastsNumber; // (of its guid; 0: it is where it was afterwards, and as much in his way)
    bool mLoose = false;
    std::vector<MorePrey> mThen; // all it can come to in one go: those of the other screens, the nearest first
};

} // namespace BotCore

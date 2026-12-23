#pragma once

#include "../SligBeat.hpp"

namespace Bot {

struct SligStepper final
{
    FP mX = {};
    bool mLeft = false;
    SligStage mStage = SligStage::Standing;
    s32 mFrame = 0;
    SligIntent mIntent = SligIntent::WalkOn;
    FP mVel = {};
    // What the brain told its motion: walk, turn, or (as the game's mNextMotion is not -1) stop at the next frame it may
    bool mToldToWalk = false;
    bool mToldToTurn = false;
    bool mToldToStop = false;
    // When the pause is out, in frames from the first row
    s32 mPauseOut = 0;
    // A pause was just drawn: the side it was drawn for
    bool mNeedsPause = false;
    bool mPauseSideLeft = false;
};

// The Slig in the order of the game's own frame: its brain, then its motion, then its animation moves on. A "row" is the state after a frame.
SligStepper SligStepperFrom(const SligNow& now, const SligBeatPlace& place);
// One game frame at row `row`: the state after it is the next row
void SligStepperStep(SligStepper& s, const SligBeatPlace& place, s32 row);
// What the pause can be, at the end it has reached: each value its draw can give, once
std::vector<s32> SligStepperPausesFor(const SligBeatPlace& place, bool facingLeft);

} // namespace Bot

#pragma once

#include "../../../relive_lib/DrillMotion.hpp"
#include "../../../relive_lib/data_conversion/relive_tlvs.hpp"
#include <vector>

// The motion preview of a drill: the SAME DrillMotion the game's Drill owns, stepped from the TLV's fields and a switch state, once per game frame (30 a second). A drill's motion is a pure function
// of its own fields and its switch (no Abe, no other object), so this is what it does in the game, apart from the length of the pause between strokes, which the game rolls at random: the preview
// takes the minimum or the maximum of the TLV's range.
class DrillPreview final
{
public:
    enum class Pause
    {
        eMinimum,
        eMaximum,
    };

    struct Sample final
    {
        // Where the drill is (scene units, as its x and y), and whether it is on a stroke (its moving picture) or parked
        double mX = 0.0;
        double mY = 0.0;
        bool mMoving = false;
    };

    struct Result final
    {
        // One sample a frame from the first frame
        std::vector<Sample> mSamples;
        // The frames between one stroke starting and the next, once it has settled; 0 when it never starts (it waits for its switch)
        int mPeriodFrames = 0;
        // The frames of a stroke out and back, and of the pause between strokes (the first full cycle)
        int mStrokeFrames = 0;
        int mPauseFrames = 0;
        // The first stroke starts on this frame (-1: never)
        int mFirstStart = -1;
        // The two ends of its travel
        double mX0 = 0.0, mY0 = 0.0, mX1 = 0.0, mY1 = 0.0;
        // The switch the drill ends the run with (a drill that uses its switch as a toggle writes it)
        bool mUsesSwitch = false;
        bool mWritesSwitch = false;
        // The pause range of the TLV, the one used is mPauseUsed
        int mPauseMin = 0;
        int mPauseMax = 0;
        int mPauseUsed = 0;
    };

    // frames: how many to run (the preview shows the first cycles); switchOn: the switch's state at the start
    static Result Compute(const relive::Path_Drill& tlv, bool switchOn, Pause pause, int frames = 900);

    static DrillMotion::Params ParamsOf(const relive::Path_Drill& tlv);
};

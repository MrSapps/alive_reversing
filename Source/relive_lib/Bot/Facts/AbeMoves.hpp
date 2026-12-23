#pragma once

#include "../../Types.hpp"
#include <vector>

namespace Bot {

// The question: Abe's own moves, the speeds, the arcs and the fall. No game is named here. The answer is Facts/Oddysee/AbeMoves.cpp, from the numbers AO's Abe.cpp
// runs on (AliveLibAO/Abe.hpp: kAbe..., AbeWalkSpeed) and the game's own fall step (GameObjects/FallStep.hpp), not typed in again. Exodus has its own numbers
// (its running jump does not scale the speed along, for one) and gets its own answer when its paths move over. Everything is in pixels and pixels a frame; half is the background's scale (0.5).
// What is not a number in the game's code (how many frames a hoist or a stand takes: the animation's frame counts) is not here yet: it is read from a
// recording of the real game (record_frames) and goes in as a table of this class.
class AbeMoves final
{
public:
    // The grid cell: 25 at full scale and 13 at half (ScaleToGridSize)
    static double Grid(bool half);
    // A frame's way along at a walk, a run, a roll (it starts at a run's speed) and a sneak
    static double Walk(bool half);
    static double Run(bool half);
    static double Roll(bool half);
    static double Sneak(bool half);

    // The way along and down of one frame of a flight, from where it began (frame 0 is where it went off): what he is carried on each frame
    struct Point
    {
        double mX = 0;
        double mY = 0;
    };

    // A standing hop's flight after it goes off (Motion_29_HopBegin's last frame): `frames` offsets, the first being the go-off itself (going right; a left one is the mirror)
    static std::vector<Point> HopArc(bool half, s32 frames);
    // A running jump's flight after it goes off (Motion_32_RunJumpBegin's last frame)
    static std::vector<Point> RunJumpArc(bool half, s32 frames);
    // A fall from rest, from where he is let go of (Motion_3_Fall; hung and let go of, walked off): the way down each frame, none along
    static std::vector<Point> FallArc(bool half, s32 frames);
    // The frames a fall from rest takes to come down this far (the first frame it is that far down or more; at most `limit`)
    static s32 FallFrames(bool half, double height, s32 limit);

    // A step of the standing hop at its frame 9 (the way along it is put on at once) and a hoist's first rise
    static double HopStepOnFrame9(bool half);
    static double HoistBeginRise(bool half);
    // AO only: a long hoist (Motion_99_HoistBeginLong) goes up this at its last frame, then falls a frame faster each frame as any flight
    static double HoistLongRise(bool half);
    // The speeds a flight goes off at, along and up (up is negative).
    static double HopVelX(bool half);
    static double HopVelY(bool half);
    static double RunJumpVelX(bool half);
    static double RunJumpVelY(bool half);
    // The most a fall goes down a frame, and the fall a frame faster each frame
    static double FallMax(bool half);
    static double Gravity(bool half);
};

} // namespace Bot

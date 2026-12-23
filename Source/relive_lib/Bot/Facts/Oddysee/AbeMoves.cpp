#include "../AbeMoves.hpp"
#include "../../../../AliveLibAO/Abe.hpp"
#include "../../../GameObjects/FallStep.hpp"

namespace Bot {

static FP ScaleOf(bool half)
{
    return half ? FP_FromDouble(0.5) : FP_FromInteger(1);
}

static double ToDouble(FP value)
{
    return FP_GetDouble(value);
}

double AbeMoves::Grid(bool half)
{
    return ToDouble(ScaleToGridSize(ScaleOf(half)));
}

double AbeMoves::Walk(bool half)
{
    return ToDouble(AO::AbeWalkSpeed(ScaleOf(half)));
}

double AbeMoves::Run(bool half)
{
    return ToDouble(AO::AbeRunSpeed(ScaleOf(half)));
}

double AbeMoves::Roll(bool half)
{
    // (Motion_24_RollBegin: the roll goes off at a run's speed)
    return ToDouble(AO::AbeRunSpeed(ScaleOf(half)));
}

double AbeMoves::Sneak(bool half)
{
    return ToDouble(AO::AbeSneakSpeed(ScaleOf(half)));
}

double AbeMoves::HopStepOnFrame9(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromInteger(AO::kAbeHopStepOnFrame9));
}

double AbeMoves::HoistBeginRise(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromInteger(AO::kAbeHoistBeginVelY));
}

double AbeMoves::HoistLongRise(bool half)
{
    return ToDouble((ScaleOf(half) * FP_FromInteger(AO::kAbeHoistBeginVelY)) * FP_FromDouble(AO::kAbeHoistLongFactor));
}

double AbeMoves::HopVelX(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromDouble(AO::kAbeHopVelX));
}

double AbeMoves::HopVelY(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromDouble(AO::kAbeHopVelY));
}

double AbeMoves::RunJumpVelX(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromDouble(AO::kAbeRunJumpVelX));
}

double AbeMoves::RunJumpVelY(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromDouble(AO::kAbeRunJumpVelY));
}

double AbeMoves::FallMax(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromInteger(kFallVelYMax));
}

double AbeMoves::Gravity(bool half)
{
    return ToDouble(ScaleOf(half) * FP_FromDouble(AO::kAbeGravity));
}

// A flight: where it is each frame, from where it went off (InAirCollision: the fall a frame faster, then along and down by the speeds)
static std::vector<AbeMoves::Point> Flight(bool half, FP goOffX, FP goOffY, FP velX, FP velY, s32 frames)
{
    const FP scale = ScaleOf(half);
    FP x = goOffX;
    FP y = goOffY;
    std::vector<AbeMoves::Point> points;
    for (s32 k = 0; k < frames; k++)
    {
        if (k > 0)
        {
            velY = FallVelY(velY, scale, FP_FromDouble(AO::kAbeGravity));
            x += velX;
            y += velY;
        }
        points.push_back({ToDouble(x), ToDouble(y)});
    }
    return points;
}

std::vector<AbeMoves::Point> AbeMoves::HopArc(bool half, s32 frames)
{
    // (Motion_29_HopBegin's last frame: along and up by the speeds at once, then Motion_30_HopMid)
    const FP scale = ScaleOf(half);
    const FP velX = scale * FP_FromDouble(AO::kAbeHopVelX);
    const FP velY = scale * FP_FromDouble(AO::kAbeHopVelY);
    return Flight(half, velX, velY, velX, velY, frames);
}

std::vector<AbeMoves::Point> AbeMoves::RunJumpArc(bool half, s32 frames)
{
    // (Motion_32_RunJumpBegin's last frame: up by the speed at once, along from the next frame, then Motion_33_RunJumpMid)
    const FP scale = ScaleOf(half);
    const FP velX = scale * FP_FromDouble(AO::kAbeRunJumpVelX);
    const FP velY = scale * FP_FromDouble(AO::kAbeRunJumpVelY);
    return Flight(half, FP_FromInteger(0), velY, velX, velY, frames);
}

std::vector<AbeMoves::Point> AbeMoves::FallArc(bool half, s32 frames)
{
    return Flight(half, FP_FromInteger(0), FP_FromInteger(0), FP_FromInteger(0), FP_FromInteger(0), frames);
}

s32 AbeMoves::FallFrames(bool half, double height, s32 limit)
{
    const std::vector<Point> arc = FallArc(half, limit + 1);
    for (s32 k = 0; k < static_cast<s32>(arc.size()); k++)
    {
        if (arc[k].mY >= height)
        {
            return k;
        }
    }
    return limit;
}

} // namespace Bot

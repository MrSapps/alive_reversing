#include "SligWalk.hpp"

FP SligWalk::StepPerFrame(FP gridCell)
{
    return gridCell / FP_FromInteger(9);
}

bool SligWalk::IsAtTheEndOfItsBeat(FP x, FP gridCell, bool goingLeft, s32 zoneLeft, s32 zoneRight)
{
    const FP twoCells = gridCell * FP_FromInteger(2);
    if (goingLeft)
    {
        return (x - twoCells) <= FP_FromInteger(zoneLeft);
    }
    return (twoCells + x) >= FP_FromInteger(zoneRight);
}

bool SligWalk::PauseHasARange(s32 least, s32 most)
{
    return most > least;
}

s32 SligWalk::FramesOfPause(s32 least, s32 most, s32 draw)
{
    return PauseHasARange(least, most) ? least + draw % (most - least) : least;
}

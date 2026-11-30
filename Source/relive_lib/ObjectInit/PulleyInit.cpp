#include "PulleyInit.hpp"
#include "../FixedPoint.hpp"
#include "../Grid.hpp"

PulleyInit::Found PulleyInit::Find(Placement::Game game, s32 liftXRaw, bool half, s32 platformLeft, s32 platformRight, s32 liftRow, const std::vector<Candidate>& candidates)
{
    Found result;
    const FP scale = half ? FP_FromDouble(0.5) : FP_FromInteger(1);
    // AE: half a grid cell in from each end of the platform's line (kept doubled so the half cell is a whole number)
    const s32 grid = FP_GetExponent(ScaleToGridSize(scale));
    const s32 inset = game == Placement::Game::eAe ? grid : 0;
    const s32 lowest = game == Placement::Game::eAe ? 0 : liftRow;
    for (s32 row = liftRow; row >= lowest; --row)
    {
        for (size_t i = 0; i < candidates.size(); ++i)
        {
            const Candidate& c = candidates[i];
            if (c.mRow != row)
            {
                continue;
            }
            if (2 * platformLeft + inset <= 2 * c.mLeft && 2 * c.mLeft <= 2 * platformRight - inset)
            {
                result.mFound = true;
                result.mIndex = static_cast<s32>(i);
                const FP k13 = FP_FromInteger(13) * scale;
                const FP km10 = FP_FromInteger(-10) * scale;
                result.mWheelX = FP_GetExponent(((km10 + k13) / FP_FromInteger(2)) + FP_NoFractional(FP_FromRaw(liftXRaw)));
                result.mWheelY = c.mTop;
                return result;
            }
        }
    }
    return result;
}

PulleyInit::Ropes PulleyInit::RopesAtRest(s32 liftXRaw, bool half, s32 platformLineY, bool hasPulley, s32 pulleyTop)
{
    const FP scale = half ? FP_FromDouble(0.5) : FP_FromInteger(1);
    const FP x = FP_FromRaw(liftXRaw);
    Ropes r;
    r.mX1 = FP_GetExponent(FP_FromInteger(13) * scale + x);
    r.mX2 = FP_GetExponent(FP_FromInteger(-10) * scale + x);
    r.mBottom = FP_GetExponent(FP_FromInteger(25) * scale + FP_FromInteger(platformLineY));
    r.mTop = hasPulley ? FP_GetExponent(FP_FromInteger(pulleyTop) + (FP_FromInteger(-19) * scale)) : 0;
    return r;
}

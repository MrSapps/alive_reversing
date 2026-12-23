#include "SligSenses.hpp"
#include "../../../AliveLibAO/SligSenses.hpp"
#include "../../Nearness.hpp"
#include <cstdlib>

namespace Bot {

bool SligSenses::IsFacing(const SligBody& slig, s32 targetX)
{
    return AO::SligSenses::IsFacing(slig.mFacingLeft, slig.mTurningAroundStanding, slig.mTurnFrame, FP_FromInteger(slig.mX), FP_FromInteger(targetX));
}

bool SligSenses::IsOnTheSameFloor(const SligBody& slig, const SligTarget& target)
{
    return AO::SligSenses::IsOnTheSameFloor(slig.mTop, slig.mBottom, target.mTop, target.mBottom);
}

bool SligSenses::Sees(const SligBody& slig, const SligTarget& target, const SligSightLimits& limits)
{
    return AO::SligSenses::Sees(IsOnTheSameFloor(slig, target), IsFacing(slig, target.mX), limits.mHeIsInAnInvisibleZone, limits.mAWallIsBetween, limits.mItIsOnTheScreenShown);
}

bool SligSenses::Hears(bool isSuspiciousNoiseOrSpeaking, bool atItsScale, bool onTheScreenShown)
{
    return AO::SligSenses::Hears(isSuspiciousNoiseOrSpeaking, atItsScale, false, onTheScreenShown, false);
}

bool SligSenses::WakesFromAFootstep(const SligBody& slig, s32 distanceAcross, s32 wakeCells, bool noiseAtItsScale, bool itsTimerIsOut, bool onTheScreenShown)
{
    const FP cell = FP_FromInteger(slig.mGridCell);
    const bool near = Nearness::IsWithin(true, FP_FromInteger(std::abs(distanceAcross)), cell * FP_FromInteger(wakeCells), cell);
    return AO::SligSenses::WakesFromAFootstep(noiseAtItsScale, near, itsTimerIsOut, onTheScreenShown, false);
}

bool SligSenses::WakesFromALoudThing(bool itsTimerIsOut, bool onTheScreenShown)
{
    return AO::SligSenses::WakesFromALoudThing(true, true, itsTimerIsOut, onTheScreenShown, false);
}

bool SligSenses::ShootsAtOnceWhenSpotted(const SligBody& slig, const SligTarget& target)
{
    const FP cell = FP_FromInteger(slig.mGridCell);
    return AO::SligSenses::ShootsAtOnceWhenSpotted(IsOnTheSameFloor(slig, target),
                                                   Nearness::IsGettingNearOnX(FP_FromInteger(slig.mX), FP_FromInteger(slig.mSpeedX), FP_FromInteger(target.mX), FP_FromInteger(target.mSpeedX)),
                                                   Nearness::IsWithin(true, FP_FromInteger(std::abs(target.mX - slig.mX)), cell * FP_FromInteger(3), cell));
}

} // namespace Bot

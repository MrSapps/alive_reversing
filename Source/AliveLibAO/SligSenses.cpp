#include "SligSenses.hpp"

namespace AO {

bool SligSenses::IsFacing(bool flippedLeft, bool turningAroundStanding, s32 turnFrame, FP sligX, FP otherX)
{
    const bool looksLeft = turningAroundStanding && turnFrame >= kTurnFrameItFacesTheOtherWay ? !flippedLeft : flippedLeft;
    return looksLeft ? otherX <= sligX : otherX >= sligX;
}

bool SligSenses::IsOnTheSameFloor(s32 sligTop, s32 sligBottom, s32 otherTop, s32 otherBottom)
{
    return ((otherTop + otherBottom) / 2) <= sligBottom && otherBottom >= sligTop;
}

bool SligSenses::Sees(bool onTheSameFloor, bool facingHim, bool heIsInAnInvisibleZone, bool aWallIsBetween, bool onTheScreenShown)
{
    return onTheSameFloor && facingHim && !heIsInAnInvisibleZone && !aWallIsBetween && onTheScreenShown;
}

bool SligSenses::Hears(bool thereIsAnEvent, bool atItsScale, bool itsOwn, bool onTheScreenShown, bool theGameResets)
{
    return thereIsAnEvent && atItsScale && !itsOwn && onTheScreenShown && !theGameResets;
}

bool SligSenses::WakesFromAFootstep(bool noiseAtItsScale, bool noiseIsNear, bool itsTimerIsOut, bool onTheScreenShown, bool theGameResets)
{
    return noiseAtItsScale && noiseIsNear && itsTimerIsOut && onTheScreenShown && !theGameResets;
}

bool SligSenses::WakesFromALoudThing(bool thereIsSpeakingOrALoudNoiseOrTheAlarm, bool footstepEventIsNotItself, bool itsTimerIsOut, bool onTheScreenShown, bool theGameResets)
{
    return thereIsSpeakingOrALoudNoiseOrTheAlarm && footstepEventIsNotItself && itsTimerIsOut && onTheScreenShown && !theGameResets;
}

bool SligSenses::ShootsAtOnceWhenSpotted(bool onTheSameFloor, bool gettingNearer, bool withinThreeCells)
{
    return onTheSameFloor && gettingNearer && withinThreeCells;
}

} // namespace AO

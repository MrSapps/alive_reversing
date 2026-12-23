#include "Nearness.hpp"

bool Nearness::IsWithin(bool oddysee, FP distance, FP radius, FP gridCell)
{
    if (oddysee && distance > FP_FromInteger(kOddyseeFarDistance))
    {
        distance += gridCell - FP_FromInteger(kOddyseeFarOffset);
    }
    return distance <= radius;
}

bool Nearness::IsGettingNearOnX(FP selfX, FP selfSpeedX, FP otherX, FP otherSpeedX)
{
    // (before it and moving towards it, or after it and moving towards it)
    return (otherX < selfX && otherSpeedX > selfSpeedX) || (otherX > selfX && otherSpeedX < selfSpeedX);
}

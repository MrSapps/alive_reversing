#include "SligInit.hpp"

Placement::FloorRule SligInit::Rule()
{
    Placement::FloorRule rule;
    rule.mRayLength = 24;
    rule.mFloorByScale = true;
    rule.mSnapsToGrid = true;
    return rule;
}

SligInit::Result SligInit::Run(const Input& input, const PathLine* pLines, s32 lineCount)
{
    Result result;
    result.mScale = input.mScale;
    // AE: a Slig with "any" scale keeps the object's start (full scale: its floor is the foreground one); AO: anything that is not full is half (AliveLibAE/Slig.cpp:369-383, AliveLibAO/Slig.cpp:259-265)
    if (input.mGame == Placement::Game::eAo && input.mScale == Scale::eAny)
    {
        result.mScale = Scale::eHalf;
    }
    const bool half = result.mScale == Scale::eHalf;
    result.mStanding = Placement::StandingOfLines(input.mGame, Rule(), half, input.mRect, input.mCameraLeft, pLines, lineCount);
    result.mFacingLeft = input.mFacingLeft;
    result.mAsleep = input.mStartsSleeping && !input.mWokenAndStaysAwake;
    return result;
}

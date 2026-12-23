#pragma once

#include "../../Types.hpp"

// What a Slig sees and how long it pauses, asked of the bot's own picture of the world. The answers are the game's: each is a call of the pure
// function in AliveLibAO/SligSenses that the Slig's brains call too. Nothing is decided here.
namespace Bot {

// Where a Slig stands and how it is turned
struct SligBody final
{
    s32 mX = 0;
    s32 mTop = 0; // its box: the top and the bottom of it
    s32 mBottom = 0;
    bool mFacingLeft = false;
    bool mTurningAroundStanding = false; // in the standing turn
    s32 mTurnFrame = 0;                  // the frame of that turn it is at
    s32 mGridCell = 25;                  // a cell at its scale: 25 whole, 13 half
    s32 mSpeedX = 0;                     // across, per frame, signed
};

// The one it watches (Abe, or the Mudokon or Slig he is in)
struct SligTarget final
{
    s32 mX = 0;
    s32 mTop = 0;
    s32 mBottom = 0;
    s32 mSpeedX = 0;
};

// What else must hold for it to see him, all things the caller knows of the place
struct SligSightLimits final
{
    bool mItIsOnTheScreenShown = false;
    bool mHeIsInAnInvisibleZone = false;
    bool mAWallIsBetween = false;
};

class SligSenses final
{
public:
    // It looks his way (in the first frames of the standing turn it still looks as it did)
    static bool IsFacing(const SligBody& slig, s32 targetX);
    // He is on its floor
    static bool IsOnTheSameFloor(const SligBody& slig, const SligTarget& target);
    // It sees him: there is no distance in it, it sees him across the whole screen
    static bool Sees(const SligBody& slig, const SligTarget& target, const SligSightLimits& limits);
    // It listens to a noise or to speaking at its scale, on the screen shown
    static bool Hears(bool isSuspiciousNoiseOrSpeaking, bool atItsScale, bool onTheScreenShown);
    // A footstep wakes a sleeping Slig: from `distanceAcross` away, within `wakeCells` of its cells (the path's own value), at its scale, with its timer
    // out and on the screen shown. Oddysee's way of measuring nearness is the one used (Nearness).
    static bool WakesFromAFootstep(const SligBody& slig, s32 distanceAcross, s32 wakeCells, bool noiseAtItsScale, bool itsTimerIsOut, bool onTheScreenShown);
    // Speaking, a loud noise or the alarm wakes it from any distance on the same terms
    static bool WakesFromALoudThing(bool itsTimerIsOut, bool onTheScreenShown);
    // Before its delay to shoot is out it shoots at once when he is on its floor, getting nearer and within three of its cells
    static bool ShootsAtOnceWhenSpotted(const SligBody& slig, const SligTarget& target);
};

} // namespace Bot

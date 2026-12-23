#pragma once

#include "../relive_lib/FixedPoint.hpp"
#include "../relive_lib/Types.hpp"

namespace AO {

// What a Slig sees and how long it pauses: the game's own decisions as pure functions on the values handed in. The Slig's brains call them, and
// so does the bot on its own picture of the world, so that there is one copy of each.
class SligSenses final
{
public:
    // The frame of the standing turn at which the way it looks flips to the other
    static constexpr s32 kTurnFrameItFacesTheOtherWay = 6;

    // Whether it looks the way the one at otherX is. In the first frames of the standing turn it still looks as it did; from the sixth, the other way.
    static bool IsFacing(bool flippedLeft, bool turningAroundStanding, s32 turnFrame, FP sligX, FP otherX);
    // Whether the one with that box is on its floor: the middle of his box, in height, is not below its bottom, and his bottom is not above its top.
    static bool IsOnTheSameFloor(s32 sligTop, s32 sligBottom, s32 otherTop, s32 otherBottom);
    // What it sees of him: on its floor, looking his way, he is not in an invisible zone, no wall is between, and it stands on the screen shown.
    static bool Sees(bool onTheSameFloor, bool facingHim, bool heIsInAnInvisibleZone, bool aWallIsBetween, bool onTheScreenShown);
    // Whether it listens to a noise or to speaking: from the kind it would turn to (a suspicious noise or speaking), at its scale, not its own,
    // on the screen shown and not while the game resets.
    static bool Hears(bool thereIsAnEvent, bool atItsScale, bool itsOwn, bool onTheScreenShown, bool theGameResets);
    // Brain_Sleeping: a footstep (a noise at its scale) within the Slig's wake-up distance wakes it, once its own timer is out, on the screen
    // shown, and not while the game resets.
    static bool WakesFromAFootstep(bool noiseAtItsScale, bool noiseIsNear, bool itsTimerIsOut, bool onTheScreenShown, bool theGameResets);
    // Speaking, a loud noise or the alarm wakes it from any distance on the same terms. (The game tests `not itself` of the footstep's event, not
    // of the loud one's, and so does this.)
    static bool WakesFromALoudThing(bool thereIsSpeakingOrALoudNoiseOrTheAlarm, bool footstepEventIsNotItself, bool itsTimerIsOut, bool onTheScreenShown, bool theGameResets);
    // Brain_SpottedEnemy: it shoots at once, before its delay is out, when he is on its floor, getting nearer and within three of its cells.
    static bool ShootsAtOnceWhenSpotted(bool onTheSameFloor, bool gettingNearer, bool withinThreeCells);
};

} // namespace AO
